#include "Presentation/BeachEnemySpawnPresenter.h"
#include "BeachDefense.h"
#include "Logic/BeachLogicCluster.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

ABeachEnemy* FBeachEnemySpawnPresenter::HandleSpawnRequest(FGuid RequestId,uint8 KindValue)
{
    ABeachGameMode* GM=Owner.Get();
    if (!GM) return nullptr;
    UBeachLogicCluster* LogicCluster=GM->GetLogicCluster();
    if (!LogicCluster || !LogicCluster->IsInitialized()) return nullptr;
    const EBeachEnemyKind Kind=static_cast<EBeachEnemyKind>(KindValue);
    const FBeachSpawnPresentationConfig& Rules=GM->SpawnPresentationConfig;
    const float RetryDelay=Rules.SpawnRetryDelay;
    if (!GM->IsCombatActive()) { LogicCluster->RejectEnemySpawnRequest(RequestId,RetryDelay); return nullptr; }
    APawn* Pawn=UGameplayStatics::GetPlayerPawn(GM,0);
    const TBeachCampaignData* Campaign=LogicCluster->GetCampaignData();
    const FBeachWaveConfig* WaveConfig=Campaign?Campaign->GetWaveConfig():nullptr;
    const FBeachWavePresentationConfig* WaveLayout=(Campaign && Rules.GetStage(Campaign->GetStage()))
        ? Rules.GetWaveLayout(Campaign->GetStage(),Campaign->IsAirCombat(),Campaign->GetWave()) : nullptr;
    if (!Pawn || !Campaign || !Campaign->config || !WaveConfig || !WaveLayout)
    {
        LogicCluster->RejectEnemySpawnRequest(RequestId,RetryDelay);
        return nullptr;
    }
    const bool bAirCombat=Campaign->IsAirCombat();
    const bool Mounted=Kind==EBeachEnemyKind::Ant || Kind==EBeachEnemyKind::Spider || Kind==EBeachEnemyKind::Dragonfly;
    const float HalfHeight=Mounted?Rules.MountedSpawnHalfHeight:Rules.InfantrySpawnHalfHeight;
    const float Radius=Mounted?Rules.MountedSpawnRadius:Rules.InfantrySpawnRadius;
    if (Rules.LaneOffsets.IsEmpty()) { LogicCluster->RejectEnemySpawnRequest(RequestId,RetryDelay); return nullptr; }
    const float LaneOffset=Rules.LaneOffsets[PresentationSpawnIndex%Rules.LaneOffsets.Num()];
    const float GroundLaneScale=Mounted?Rules.MountedLaneScale:1.f;
    const float LaneScale=WaveLayout->LaneScale*(bAirCombat?1.f:GroundLaneScale);
    const float Lateral=LaneOffset*LaneScale;
    FVector Spawn=Pawn->GetActorLocation()+Pawn->GetActorForwardVector()*WaveLayout->SpawnDistance+Pawn->GetActorRightVector()*Lateral;
    if (bAirCombat)
    {
        Spawn.Z+=WaveLayout->HeightOffset+((PresentationSpawnIndex%FMath::Max(1,Rules.AirHeightPatternSize))-1)*WaveLayout->HeightSpread;
    }
    else if (!FindGroundSpawn(Pawn,WaveLayout->SpawnDistance,Lateral,Radius,HalfHeight,nullptr,Spawn))
    {
        if (!FindGroundSpawn(Pawn,Rules.FallbackGroundDistance,Lateral,Radius,HalfHeight,nullptr,Spawn))
        {
            LogicCluster->RejectEnemySpawnRequest(RequestId,RetryDelay);
            return nullptr;
        }
    }
    TSubclassOf<ABeachEnemy> Class=GM->EnemyClass;
    if (const auto* Variant=GM->EnemyVariants.Find(Kind); Variant && *Variant) Class=*Variant;
    const FTransform Transform((-Pawn->GetActorForwardVector()).Rotation(),Spawn);
    ABeachEnemy* Enemy=GM->GetWorld()->SpawnActorDeferred<ABeachEnemy>(Class,Transform,nullptr,nullptr,ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (!Enemy) { LogicCluster->RejectEnemySpawnRequest(RequestId,RetryDelay); return nullptr; }
    Enemy->ConfigureKind(Kind);
    const TBeachDataHandle<const TBeachEnemyData> EnemyData=LogicCluster->CreateEnemyDataForRequest(RequestId);
    if (!EnemyData.IsValid()) { Enemy->Destroy(); LogicCluster->RejectEnemySpawnRequest(RequestId,RetryDelay); return nullptr; }
    Enemy->BindData(EnemyData);
    ++PresentationSpawnIndex;
    UGameplayStatics::FinishSpawningActor(Enemy,Transform);
    if (!IsValid(Enemy) || Enemy->IsActorBeingDestroyed()) { LogicCluster->ReportLostEnemy(EnemyData); return nullptr; }
    UE_LOG(LogTemp,Display,TEXT("DEFENCE_SPAWN kind=%d station=%d air=%d pos=%s"),static_cast<int32>(Kind),Campaign->GetStage(),bAirCombat,*Enemy->GetActorLocation().ToString());
    return Enemy;
}

bool FBeachEnemySpawnPresenter::FindGroundSpawn(const APawn* Pawn,float ForwardDistance,float Lateral,float Radius,float HalfHeight,const AActor* Ignore,FVector& Result) const
{
    ABeachGameMode* GM=Owner.Get();
    if (!GM) return false;
    const TBeachCampaignData* Campaign=GM->GetCampaignData();
    if (!Pawn || !Campaign || !Campaign->config) return false;
    UWorld* World=GM->GetWorld();
    if (!World) return false;
    const FVector Origin=Pawn->GetActorLocation(), Forward=Pawn->GetActorForwardVector(), Right=Pawn->GetActorRightVector();
    const FBeachSpawnPresentationConfig& Rules=GM->SpawnPresentationConfig;
    FCollisionQueryParams GroundQuery(SCENE_QUERY_STAT(SafeGroundSpawn),true,Pawn);
    FCollisionQueryParams ClearanceQuery(SCENE_QUERY_STAT(SafeGroundClearance),false,Pawn);
    if (Ignore) { GroundQuery.AddIgnoredActor(Ignore); ClearanceQuery.AddIgnoredActor(Ignore); }
    const FCollisionObjectQueryParams GroundObjects(ECC_WorldStatic);
    const FCollisionShape Capsule=FCollisionShape::MakeCapsule(Radius,HalfHeight);
    for (const float DistanceOffset:Rules.SearchDistanceOffsets)
    {
        const float Distance=ForwardDistance+DistanceOffset;
        if (Distance<Rules.SearchMinDistance || Distance>Rules.SearchMaxDistance) continue;
        for (const float LaneOffset:Rules.SearchLateralOffsets)
        {
            FVector Candidate=Origin+Forward*Distance+Right*(Lateral+LaneOffset);
            FHitResult Ground;
            if (!World->LineTraceSingleByObjectType(Ground,Candidate+FVector(0,0,Rules.ProbeUp),Candidate-FVector(0,0,Rules.ProbeDown),GroundObjects,GroundQuery)) continue;
            if (Ground.ImpactNormal.Z<Rules.MinGroundNormalZ || FMath::Abs(Ground.ImpactPoint.Z-Origin.Z)>Rules.MaxHeightFromOrigin) continue;
            Candidate.Z=Ground.ImpactPoint.Z+HalfHeight+Rules.GroundClearance;
            if (World->OverlapBlockingTestByChannel(Candidate,FQuat::Identity,ECC_Pawn,Capsule,ClearanceQuery)) continue;
            Result=Candidate;
            return true;
        }
    }
    return false;
}

bool FBeachEnemySpawnPresenter::RecoverGroundEnemy(ABeachEnemy* Enemy,int32 Attempt)
{
    ABeachGameMode* GM=Owner.Get();
    if (!GM) return false;
    UBeachLogicCluster* LogicCluster=GM->GetLogicCluster();
    if (!LogicCluster || !Enemy || !LogicCluster->IsEnemyLive(Enemy) || Enemy->IsResolved()) return false;
    const TBeachCampaignData* Campaign=LogicCluster->GetCampaignData();
    APawn* Pawn=UGameplayStatics::GetPlayerPawn(GM,0);
    if (!Campaign || !Campaign->config || !Pawn) return false;
    const FBeachSpawnPresentationConfig& Rules=GM->SpawnPresentationConfig;
    const FVector Before=Enemy->GetActorLocation();
    const float DesiredDistance=FMath::Max(Rules.RecoverMinDistance,Rules.RecoverBaseDistance-Rules.RecoverDistanceStep*Attempt);
    const float Lane=FMath::Clamp(FVector::DotProduct(Before-Pawn->GetActorLocation(),Pawn->GetActorRightVector()),-Rules.RecoverLateralClamp,Rules.RecoverLateralClamp);
    const auto* Capsule=Enemy->GetCapsuleComponent();
    FVector Destination;
    if (!FindGroundSpawn(Pawn,DesiredDistance,Lane,Capsule->GetScaledCapsuleRadius(),Capsule->GetScaledCapsuleHalfHeight(),Enemy,Destination)) return false;
    auto* Movement=Enemy->GetCharacterMovement();
    Movement->StopMovementImmediately(); Enemy->ConsumeMovementInputVector();
    const FRotator Facing((Pawn->GetActorLocation()-Destination).Rotation());
    Enemy->SetActorLocationAndRotation(Destination,FRotator(0,Facing.Yaw,0),false,nullptr,ETeleportType::TeleportPhysics);
    Movement->SetMovementMode(MOVE_Walking);
    UE_LOG(LogTemp,Display,TEXT("WAVE_ENEMY_RECOVERED kind=%d attempt=%d from=%s to=%s"),static_cast<int32>(Enemy->Kind),Attempt,*Before.ToString(),*Destination.ToString());
    return true;
}
