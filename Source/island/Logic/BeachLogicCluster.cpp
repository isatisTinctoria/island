#include "Logic/BeachLogicCluster.h"

#include "BeachDefense.h"
#include "BeachIntro.h"
#include "Config/BeachConfigIds.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "System/BeachDataSubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogBeachLogicCluster, Log, All);

namespace
{
    struct FAirWaveDifficulty
    {
        int32 Count;
        float Health;
        float Speed;
        float Damage;
        float Interval;
        float Distance;
        float LaneScale;
        float HeightSpread;
    };

    const FAirWaveDifficulty& AirWaveDifficulty(int32 Stage, int32 Wave)
    {
        static const FAirWaveDifficulty Levels[] = {
            {6, 100, 300, 15, 2.15f, 3200, 1.35f, 130},
            {6, 115, 340, 17, 1.85f, 3200, 1.55f, 175},
            {8, 135, 385, 19, 1.45f, 3100, 1.9f, 220}
        };
        return Levels[Stage <= 1 ? 0 : FMath::Clamp(Wave, 1, 2)];
    }
}

void UBeachLogicCluster::Initialize(UBeachDataSubsystem* InDataSubsystem)
{
    if (bInitialized)
    {
        return;
    }

    if (InDataSubsystem == nullptr || !InDataSubsystem->IsReady() || InDataSubsystem->GetEventHub() == nullptr)
    {
        UE_LOG(LogBeachLogicCluster, Warning, TEXT("BEACH_LOGIC_NOT_READY data subsystem unavailable"));
        return;
    }

    OwnerGameMode = Cast<ABeachGameMode>(GetOuter());
    if (!OwnerGameMode.IsValid() || InDataSubsystem->GetCampaignDataHandler() == nullptr)
    {
        UE_LOG(LogBeachLogicCluster, Error, TEXT("BEACH_LOGIC_NOT_READY game mode or campaign handler unavailable"));
        return;
    }

    DataSubsystem = InDataSubsystem;
    EventHub = InDataSubsystem->GetEventHub();
    StorageManager = MakeUnique<FBeachStorageManager>();
    if (!StorageManager->Initialize())
    {
        StorageManager.Reset();
        EventHub = nullptr;
        DataSubsystem.Reset();
        OwnerGameMode.Reset();
        UE_LOG(LogBeachLogicCluster, Error, TEXT("BEACH_LOGIC_STORAGE_INIT_FAILED"));
        return;
    }

    CampaignData = InDataSubsystem->GetCampaignDataHandler()->CreateData(BeachConfigIds::CampaignDefault);
    if (!CampaignData.IsValid())
    {
        StorageManager->Shutdown();
        StorageManager.Reset();
        EventHub = nullptr;
        DataSubsystem.Reset();
        OwnerGameMode.Reset();
        UE_LOG(LogBeachLogicCluster, Error, TEXT("BEACH_LOGIC_CAMPAIGN_DATA_FAILED"));
        return;
    }

#if !UE_BUILD_SHIPPING
    bWaveRecoveryTest = FParse::Param(FCommandLine::Get(), TEXT("BeachWaveRecoveryTest"));
#endif

    bInitialized = true;
    UE_LOG(LogBeachLogicCluster, Display, TEXT("BEACH_LOGIC_READY"));
}

void UBeachLogicCluster::Shutdown()
{
    if (!bInitialized)
    {
        return;
    }

    bInitialized = false;

    if (StorageManager.IsValid())
    {
        if (StorageManager->IsDirtyForDisk() && !StorageManager->FlushToDisk())
        {
            UE_LOG(LogBeachLogicCluster, Warning, TEXT("BEACH_LOGIC_FINAL_FLUSH_FAILED"));
        }
        StorageManager->Shutdown();
        StorageManager.Reset();
    }

    if (CampaignData.IsValid())
    {
        if (UBeachDataSubsystem* Subsystem = DataSubsystem.Get(); Subsystem && Subsystem->GetCampaignDataHandler())
        {
            Subsystem->GetCampaignDataHandler()->DestroyData(CampaignData);
        }
        else
        {
            CampaignData->OnDestroy();
            CampaignData.Reset();
        }
    }

    LiveEnemies.Reset();
    RequeuedKinds.Reset();
    OwnerGameMode.Reset();
    EventHub = nullptr;
    DataSubsystem.Reset();

    UE_LOG(LogBeachLogicCluster, Display, TEXT("BEACH_LOGIC_STOPPED"));
}

UBeachDataSubsystem* UBeachLogicCluster::GetDataSubsystem() const
{
    return DataSubsystem.Get();
}

void UBeachLogicCluster::BeginCombatPhase(float Now)
{
    if (bInitialized && CampaignData.IsValid() && !CampaignData->IsCombatActive())
    {
        CampaignData->StartCombat(Now);
    }
}

void UBeachLogicCluster::BeginAirCombatPhase(float Now)
{
    if (!bInitialized || !CampaignData.IsValid())
    {
        return;
    }

    LiveEnemies.Reset();
    RequeuedKinds.Reset();
    CampaignData->BeginAirPhase(Now);
}

void UBeachLogicCluster::EndCombatPhase()
{
    if (CampaignData.IsValid())
    {
        CampaignData->EndCombat();
    }
}

bool UBeachLogicCluster::ApplyEnemyDamage(TBeachEnemyData& EnemyData, float Damage)
{
    if (!bInitialized)
    {
        return EnemyData.IsDead();
    }

    return EnemyData.ApplyDamage(Damage);
}

bool UBeachLogicCluster::ApplyProjectileDamage(TBeachProjectileData& ProjectileData, TBeachEnemyData& EnemyData)
{
    if (!bInitialized || ProjectileData.GetDamage() <= 0.f || EnemyData.IsDead() || EnemyData.IsResolved())
    {
        return false;
    }

    const float Before = EnemyData.GetHp();
    ApplyEnemyDamage(EnemyData, ProjectileData.GetDamage());
    return EnemyData.GetHp() < Before;
}

void UBeachLogicCluster::EndMatchResult(bool bWon)
{
    if (!CampaignData.IsValid() || CampaignData->IsFinished())
    {
        return;
    }

    CampaignData->MarkFinished(bWon);
    UE_LOG(
        LogTemp,
        Display,
        TEXT("DEFENCE_RESULT victory=%d kills=%d health=%.0f"),
        bWon,
        CampaignData->GetKills(),
        CampaignData->GetHealth());

    if (bWon)
    {
        if (ABeachGameMode* GameMode = OwnerGameMode.Get())
        {
            if (UBeachTravelSession* Session = Cast<UBeachTravelSession>(GameMode->GetGameInstance()))
            {
                Session->AwardNoodles();
            }
            GameMode->PlayMatchEnding(true);
        }
    }
}

void UBeachLogicCluster::ResolveWaveEnemy(ABeachEnemy* Enemy, bool bKilled)
{
    if (!Enemy || !CampaignData.IsValid() || !LiveEnemies.Remove(TWeakObjectPtr<ABeachEnemy>(Enemy)))
    {
        return;
    }

    CampaignData->SetEnemyCounts(LiveEnemies.Num(), CampaignData->GetRemaining());
    if (CampaignData->IsFinished())
    {
        return;
    }

    if (bKilled)
    {
        if (ABeachGameMode* GameMode = OwnerGameMode.Get())
        {
            if (UBeachTravelSession* Session = Cast<UBeachTravelSession>(GameMode->GetGameInstance()))
            {
                Session->RecordKill(Enemy->Kind);
            }
        }
    }

    CampaignData->RecordResolvedEnemy(bKilled, Enemy->data.IsValid() ? Enemy->data->GetContactDamage() : 0.f);
    UE_LOG(
        LogTemp,
        Display,
        TEXT("DEFENCE_RESOLVED kind=%d killed=%d kills=%d health=%.0f active=%d"),
        static_cast<int32>(Enemy->Kind),
        bKilled,
        CampaignData->GetKills(),
        CampaignData->GetHealth(),
        CampaignData->GetActiveEnemies());

    if (CampaignData->GetHealth() <= 0.f)
    {
        EndMatchResult(false);
        return;
    }

    if (CampaignData->GetActiveEnemies() == 0 && CampaignData->GetRemaining() == 0)
    {
        if (ABeachGameMode* GameMode = OwnerGameMode.Get())
        {
            CampaignData->ScheduleNextWave(GameMode->GetWorld()->GetTimeSeconds());
        }
    }
}

void UBeachLogicCluster::ReportLostEnemy(ABeachEnemy* Enemy)
{
    if (!Enemy || !CampaignData.IsValid() || !LiveEnemies.Remove(TWeakObjectPtr<ABeachEnemy>(Enemy)))
    {
        return;
    }

    if (CampaignData->IsCombatActive() && !CampaignData->IsFinished())
    {
        CampaignData->SetEnemyCounts(LiveEnemies.Num(), CampaignData->GetRemaining() + 1);
        RequeuedKinds.Add(Enemy->Kind);
        UE_LOG(
            LogTemp,
            Display,
            TEXT("WAVE_LOST_REQUEUED kind=%d remaining=%d"),
            static_cast<int32>(Enemy->Kind),
            CampaignData->GetRemaining());
    }
    else
    {
        CampaignData->SetEnemyCounts(LiveEnemies.Num(), CampaignData->GetRemaining());
    }
}

bool UBeachLogicCluster::IsEnemyLive(const ABeachEnemy* Enemy) const
{
    return Enemy != nullptr && LiveEnemies.Contains(TWeakObjectPtr<ABeachEnemy>(const_cast<ABeachEnemy*>(Enemy)));
}

EBeachEnemyKind UBeachLogicCluster::ChooseEnemyKind() const
{
    if (!CampaignData.IsValid())
    {
        return EBeachEnemyKind::Soldier;
    }
    if (CampaignData->IsAirCombat())
    {
        return EBeachEnemyKind::Dragonfly;
    }

    const int32 Wave = CampaignData->GetWave();
    const int32 Stage = CampaignData->GetStage();
    const int32 Pattern = SpawnIndex % 6;
    if (Stage == 1)
    {
        return Wave > 1 && Pattern % 3 == 1 ? EBeachEnemyKind::Runner : EBeachEnemyKind::Soldier;
    }
    if (Stage == 2)
    {
        if (Pattern == 2 || Pattern == 5) return EBeachEnemyKind::Ant;
        if (Pattern == 4 && Wave >= 2) return EBeachEnemyKind::Spider;
        return Pattern == 1 ? EBeachEnemyKind::Runner : EBeachEnemyKind::Soldier;
    }
    if (Pattern == 1 || Pattern == 4) return EBeachEnemyKind::Spider;
    if (Pattern == 2 || Pattern == 5) return EBeachEnemyKind::Ant;
    return Pattern == 0 ? EBeachEnemyKind::Runner : EBeachEnemyKind::Soldier;
}

void UBeachLogicCluster::RefreshLiveEnemies()
{
    if (!CampaignData.IsValid())
    {
        return;
    }

    int32 RequeuedCount = 0;
    for (auto It = LiveEnemies.CreateIterator(); It; ++It)
    {
        const ABeachEnemy* Enemy = It.Key().Get();
        if (!IsValid(Enemy) || Enemy->IsActorBeingDestroyed())
        {
            RequeuedKinds.Add(It.Value());
            ++RequeuedCount;
            UE_LOG(LogTemp, Display, TEXT("WAVE_LOST_REQUEUED kind=%d"), static_cast<int32>(It.Value()));
            It.RemoveCurrent();
        }
    }

    CampaignData->SetEnemyCounts(LiveEnemies.Num(), CampaignData->GetRemaining() + RequeuedCount);
}

void UBeachLogicCluster::StartNextSegment()
{
    ABeachGameMode* GameMode = OwnerGameMode.Get();
    if (!CampaignData.IsValid() || !GameMode)
    {
        return;
    }
    if (!GameMode->HasIntroDirector())
    {
        EndMatchResult(true);
        return;
    }

    if (CampaignData->IsAirCombat())
    {
        GameMode->EndCombatForTravel();
        CampaignData->AdvanceAfterAirPhase();
        LiveEnemies.Reset();
        RequeuedKinds.Reset();
        GameMode->PlayStageLandingPresentation();
        UE_LOG(LogTemp, Display, TEXT("CAMPAIGN_LANDING station=%d"), CampaignData->GetStage());
    }
    else if (CampaignData->GetStage() < 3)
    {
        GameMode->EndCombatForTravel();
        GameMode->PlayStageFlightPresentation(CampaignData->GetStage() + 1);
        UE_LOG(LogTemp, Display, TEXT("CAMPAIGN_TAKEOFF station=%d"), CampaignData->GetStage());
    }
    else
    {
        EndMatchResult(true);
    }
}

void UBeachLogicCluster::UpdateWaves()
{
    ABeachGameMode* GameMode = OwnerGameMode.Get();
    if (!bInitialized || !CampaignData.IsValid() || !GameMode)
    {
        return;
    }

    RefreshLiveEnemies();
    const float Now = GameMode->GetWorld()->GetTimeSeconds();
    if (CampaignData->GetActiveEnemies() == 0
        && CampaignData->GetRemaining() == 0
        && Now >= CampaignData->GetNextWaveTime())
    {
        if (CampaignData->GetWave() >= CampaignData->GetTotalWaves())
        {
            StartNextSegment();
            return;
        }

        const int32 Stage = CampaignData->GetStage();
        const int32 NextWave = CampaignData->GetWave() + 1;
        const int32 Count = CampaignData->IsAirCombat()
            ? AirWaveDifficulty(Stage, NextWave).Count
            : 3 + Stage * 2 + NextWave;
        CampaignData->StartNextWave(Count);
        NextSpawnTime = Now;
        UE_LOG(
            LogTemp,
            Display,
            TEXT("DEFENCE_WAVE %d station=%d air=%d count=%d"),
            CampaignData->GetWave(),
            Stage,
            CampaignData->IsAirCombat(),
            CampaignData->GetRemaining());
        if (CampaignData->IsAirCombat())
        {
            const FAirWaveDifficulty& Air = AirWaveDifficulty(Stage, CampaignData->GetWave());
            UE_LOG(
                LogTemp,
                Display,
                TEXT("AIR_WAVE_TUNING station=%d wave=%d health=%.0f speed=%.0f damage=%.0f interval=%.2f"),
                Stage,
                CampaignData->GetWave(),
                Air.Health,
                Air.Speed,
                Air.Damage,
                Air.Interval);
        }
    }

    if (CampaignData->GetRemaining() <= 0 || Now < NextSpawnTime)
    {
        return;
    }

    APawn* Pawn = UGameplayStatics::GetPlayerPawn(GameMode, 0);
    if (!Pawn)
    {
        return;
    }

    const int32 Stage = CampaignData->GetStage();
    const int32 Wave = CampaignData->GetWave();
    const bool bAirCombat = CampaignData->IsAirCombat();
    const bool bReplacement = !RequeuedKinds.IsEmpty();
    const EBeachEnemyKind Kind = bReplacement ? RequeuedKinds[0] : ChooseEnemyKind();
    const bool Mounted = Kind == EBeachEnemyKind::Ant || Kind == EBeachEnemyKind::Spider || Kind == EBeachEnemyKind::Dragonfly;
    const float HalfHeight = Mounted ? 125.f : 88.f;
    const float Radius = Mounted ? 75.f : 35.f;
    static const float Lanes[] = {0, -220, 220, -420, 420};
    const FAirWaveDifficulty& Air = AirWaveDifficulty(Stage, Wave);
    const float Lateral = Lanes[SpawnIndex % UE_ARRAY_COUNT(Lanes)] * (bAirCombat ? Air.LaneScale : (Mounted ? 1.35f : 1.f));
    FVector Spawn = Pawn->GetActorLocation() + Pawn->GetActorForwardVector() * (bAirCombat ? Air.Distance : 2200) + Pawn->GetActorRightVector() * Lateral;
    if (bAirCombat)
    {
        Spawn.Z += 200 + ((SpawnIndex % 3) - 1) * Air.HeightSpread;
    }
    else if (!FindGroundSpawn(Pawn, 2200, Lateral, Radius, HalfHeight, nullptr, Spawn))
    {
        if (!FindGroundSpawn(Pawn, 1000, Lateral, Radius, HalfHeight, nullptr, Spawn))
        {
            // Existing living enemies may temporarily occupy every safe lane.
            NextSpawnTime = Now + .4f;
            return;
        }
    }

    TSubclassOf<ABeachEnemy> Class = GameMode->EnemyClass;
    if (const auto* Variant = GameMode->EnemyVariants.Find(Kind); Variant && *Variant)
    {
        Class = *Variant;
    }
    const FTransform Transform((-Pawn->GetActorForwardVector()).Rotation(), Spawn);
    if (ABeachEnemy* Enemy = GameMode->GetWorld()->SpawnActorDeferred<ABeachEnemy>(Class, Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
    {
        Enemy->ConfigureKind(Kind);
        if (bAirCombat)
        {
            Enemy->ConfigureAirDifficulty(Air.Health, Air.Speed, Air.Damage);
        }

        // Register before BeginPlay: even a pawn destroyed during spawning
        // must be accounted for exactly once and replaced if necessary.
        LiveEnemies.Add(TWeakObjectPtr<ABeachEnemy>(Enemy), Kind);
        CampaignData->SetEnemyCounts(LiveEnemies.Num(), CampaignData->GetRemaining() - 1);
        ++SpawnIndex;
        if (bReplacement)
        {
            RequeuedKinds.RemoveAt(0);
        }
        UGameplayStatics::FinishSpawningActor(Enemy, Transform);
        if (IsValid(Enemy) && !Enemy->IsActorBeingDestroyed())
        {
            UE_LOG(
                LogTemp,
                Display,
                TEXT("DEFENCE_SPAWN kind=%d station=%d air=%d pos=%s"),
                static_cast<int32>(Kind),
                Stage,
                bAirCombat,
                *Enemy->GetActorLocation().ToString());
            if (bReplacement)
            {
                UE_LOG(LogTemp, Display, TEXT("WAVE_REPLACEMENT_SPAWNED kind=%d"), static_cast<int32>(Kind));
            }
#if !UE_BUILD_SHIPPING
            if (bWaveRecoveryTest && Stage == 2 && !bAirCombat && Kind == EBeachEnemyKind::Ant)
            {
                if (!bDisplacedTestAnt)
                {
                    bDisplacedTestAnt = true;
                    RecoveryTestAnt = Enemy;
                    Enemy->GetCharacterMovement()->StopMovementImmediately();
                    Enemy->GetCharacterMovement()->DisableMovement();
                    Enemy->SetActorLocation(Spawn + Pawn->GetActorRightVector() * 6000, false, nullptr, ETeleportType::TeleportPhysics);
                    UE_LOG(LogTemp, Display, TEXT("WAVE_TEST_ANT_DISPLACED"));
                }
                else if (!bLostTestAnt && !bReplacement)
                {
                    bLostTestAnt = true;
                    UE_LOG(LogTemp, Display, TEXT("WAVE_TEST_ANT_DESTROYED_UNEXPECTEDLY"));
                    Enemy->Destroy();
                }
            }
#endif
        }
    }
    NextSpawnTime = Now + (bAirCombat ? Air.Interval : FMath::Max(.85f, 1.75f - Stage * .13f - Wave * .1f));
}

bool UBeachLogicCluster::FindGroundSpawn(
    const APawn* Pawn,
    float ForwardDistance,
    float Lateral,
    float Radius,
    float HalfHeight,
    const AActor* Ignore,
    FVector& Result) const
{
    if (!Pawn || !OwnerGameMode.IsValid())
    {
        return false;
    }
    UWorld* World = OwnerGameMode->GetWorld();
    if (!World)
    {
        return false;
    }

    const FVector Origin = Pawn->GetActorLocation();
    const FVector Forward = Pawn->GetActorForwardVector();
    const FVector Right = Pawn->GetActorRightVector();
    const float DistanceOffsets[] = {0, -280, 280, -560, 560, -840, 840};
    const float LaneOffsets[] = {0, -220, 220, -440, 440, -660, 660};
    FCollisionQueryParams GroundQuery(SCENE_QUERY_STAT(SafeGroundSpawn), true, Pawn);
    FCollisionQueryParams ClearanceQuery(SCENE_QUERY_STAT(SafeGroundClearance), false, Pawn);
    if (Ignore)
    {
        GroundQuery.AddIgnoredActor(Ignore);
        ClearanceQuery.AddIgnoredActor(Ignore);
    }
    const FCollisionObjectQueryParams GroundObjects(ECC_WorldStatic);
    const FCollisionShape Capsule = FCollisionShape::MakeCapsule(Radius, HalfHeight);
    for (const float DistanceOffset : DistanceOffsets)
    {
        const float Distance = ForwardDistance + DistanceOffset;
        if (Distance < 550 || Distance > 3000)
        {
            continue;
        }
        for (const float LaneOffset : LaneOffsets)
        {
            FVector Candidate = Origin + Forward * Distance + Right * (Lateral + LaneOffset);
            FHitResult Ground;
            if (!World->LineTraceSingleByObjectType(Ground, Candidate + FVector(0, 0, 1200), Candidate - FVector(0, 0, 1800), GroundObjects, GroundQuery))
            {
                continue;
            }
            if (Ground.ImpactNormal.Z < .60f || FMath::Abs(Ground.ImpactPoint.Z - Origin.Z) > 480.f)
            {
                continue;
            }
            Candidate.Z = Ground.ImpactPoint.Z + HalfHeight + 8;
            if (World->OverlapBlockingTestByChannel(Candidate, FQuat::Identity, ECC_Pawn, Capsule, ClearanceQuery))
            {
                continue;
            }
            Result = Candidate;
            return true;
        }
    }
    return false;
}

bool UBeachLogicCluster::RecoverGroundEnemy(ABeachEnemy* Enemy, int32 Attempt)
{
    if (!Enemy || !CampaignData.IsValid() || !LiveEnemies.Contains(TWeakObjectPtr<ABeachEnemy>(Enemy)) || Enemy->IsResolved())
    {
        return false;
    }
    APawn* Pawn = OwnerGameMode.IsValid() ? UGameplayStatics::GetPlayerPawn(OwnerGameMode.Get(), 0) : nullptr;
    if (!Pawn)
    {
        return false;
    }

    const FVector Before = Enemy->GetActorLocation();
    const float DesiredDistance = FMath::Max(650.f, 1700.f - 300.f * Attempt);
    const float Lane = FMath::Clamp(FVector::DotProduct(Before - Pawn->GetActorLocation(), Pawn->GetActorRightVector()), -420., 420.);
    const auto* Capsule = Enemy->GetCapsuleComponent();
    FVector Destination;
    if (!FindGroundSpawn(Pawn, DesiredDistance, Lane, Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight(), Enemy, Destination))
    {
        return false;
    }
    auto* Movement = Enemy->GetCharacterMovement();
    Movement->StopMovementImmediately();
    Enemy->ConsumeMovementInputVector();
    const FRotator Facing((Pawn->GetActorLocation() - Destination).Rotation());
    Enemy->SetActorLocationAndRotation(Destination, FRotator(0, Facing.Yaw, 0), false, nullptr, ETeleportType::TeleportPhysics);
    Movement->SetMovementMode(MOVE_Walking);
    UE_LOG(
        LogTemp,
        Display,
        TEXT("WAVE_ENEMY_RECOVERED kind=%d attempt=%d from=%s to=%s"),
        static_cast<int32>(Enemy->Kind),
        Attempt,
        *Before.ToString(),
        *Destination.ToString());
    return true;
}
