#include "Presentation/BeachAreaSkillPresenter.h"
#include "BeachDefense.h"
#include "Logic/BeachLogicCluster.h"
#include "NiagaraFunctionLibrary.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "Kismet/GameplayStatics.h"

namespace
{
    template<class T> T* LoadAreaAsset(const TCHAR* Path)
    {
        return LoadObject<T>(nullptr,Path);
    }
}

void FBeachAreaSkillPresenter::HandleAreaSkill(EBeachSupply Supply)
{
    ABeachGameMode* GM=Owner.Get();
    if (!GM || !GM->GetLogicCluster()) return;
    UBeachLogicCluster* LogicCluster=GM->GetLogicCluster();
    const FBeachSupplyPresentationConfig& SupplyConfig=GM->SupplyPresentationConfig;
    auto* Turret=Cast<ABeachTurret>(UGameplayStatics::GetPlayerPawn(GM,0));
    if (!Turret) return;
    TArray<FGuid> Targets;
    if (Supply==EBeachSupply::Firestorm)
    {
        FVector Center=Turret->CalculateAimPoint();
        const FVector Offset=Center-Turret->GetActorLocation();
        if (Offset.Size2D()>SupplyConfig.FirestormAimMaxDistance || Offset.Size2D()<SupplyConfig.FirestormAimMinDistance)
            Center=Turret->GetActorLocation()+Turret->YawPivot->GetForwardVector()*SupplyConfig.FirestormFallbackAimDistance;
        FHitResult Ground;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(FirestormGround),true,Turret);
        if (GM->GetWorld()->LineTraceSingleByChannel(Ground,Center+FVector(0,0,SupplyConfig.FirestormGroundProbeUp),Center-FVector(0,0,SupplyConfig.FirestormGroundProbeDown),ECC_Visibility,Query))
            Center=Ground.ImpactPoint;
        if (auto* System=LoadAreaAsset<UNiagaraSystem>(TEXT("/Game/Vefects/Free_Fire/Shared/Particles/NS_Fire_Floor_02.NS_Fire_Floor_02")))
        {
            for (int32 Index=0;Index<5;++Index)
            {
                const float Angle=Index*2*PI/5;
                const FVector Position=Center+FVector(FMath::Cos(Angle)*260,FMath::Sin(Angle)*260,0);
                if (auto* FX=UNiagaraFunctionLibrary::SpawnSystemAtLocation(GM,System,Position,FRotator::ZeroRotator,FVector(2.5),true,true))
                {
                    FTimerHandle Timer;
                    GM->GetWorldTimerManager().SetTimer(Timer,FTimerDelegate::CreateWeakLambda(FX,[FX]{ FX->Deactivate(); FX->DestroyComponent(); }),3.f,false);
                }
            }
        }
        for (TActorIterator<ABeachEnemy> It(GM->GetWorld());It;++It)
            if (It->data.IsValid() && It->data->GetHp()>0 && !It->IsAirborne() && FVector::Dist2D(It->GetActorLocation(),Center)<SupplyConfig.FirestormTargetRadius)
                Targets.Add(It->GetDataGuid());
    }
    else if (Supply==EBeachSupply::Birds)
    {
        TArray<ABeachEnemy*> TargetActors;
        for (TActorIterator<ABeachEnemy> It(GM->GetWorld());It;++It)
            if (It->data.IsValid() && It->data->GetHp()>0 && It->IsAirborne() && FVector::Dist(It->GetActorLocation(),Turret->GetActorLocation())<SupplyConfig.BirdStrikeSearchRadius)
                TargetActors.Add(*It);
        for (ABeachEnemy* Target:TargetActors)
        {
            const FVector Destination=Target->GetActorLocation();
            for (int32 Index=0;Index<3;++Index)
            {
                const FVector Start=Turret->GetActorLocation()+Turret->GetActorRightVector()*(Index-1)*140+FVector(0,0,300+Index*100);
                if (auto* Bird=GM->GetWorld()->SpawnActor<ABeachBirdEffect>(Start,(Destination-Start).Rotation())) Bird->Initialize(Destination);
            }
            Targets.Add(Target->GetDataGuid());
        }
        if (TargetActors.IsEmpty())
            for (int32 Index=0;Index<4;++Index)
            {
                const FVector Start=Turret->GetActorLocation()+Turret->GetActorRightVector()*(Index-1.5f)*120+FVector(0,0,320);
                if (auto* Bird=GM->GetWorld()->SpawnActor<ABeachBirdEffect>(Start,Turret->GetActorRotation())) Bird->Initialize(Start+Turret->GetActorForwardVector()*2200+FVector(0,0,200));
            }
    }
    if (!Targets.IsEmpty()) LogicCluster->ApplyAreaSkillTargets(Supply,Targets);
}
