#include "Logic/BeachLogicCluster.h"

#include "BeachDefense.h"
#include "BeachIntro.h"
#include "Config/BeachConfigIds.h"
#include "Components/CapsuleComponent.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "System/BeachDataSubsystem.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogBeachLogicCluster, Log, All);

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
    if (!OwnerGameMode.IsValid() || InDataSubsystem->GetCampaignConfig() == nullptr
        || InDataSubsystem->GetEnemyConfigs().IsEmpty()
        || InDataSubsystem->GetProjectileConfig() == nullptr
        || InDataSubsystem->GetTurretConfig() == nullptr
        || InDataSubsystem->GetSupplyConfig() == nullptr)
    {
        UE_LOG(LogBeachLogicCluster, Error, TEXT("BEACH_LOGIC_NOT_READY game mode or configs unavailable"));
        return;
    }

    DataSubsystem = InDataSubsystem;
    EventHub = InDataSubsystem->GetEventHub();
    EnemyHandler = MakeUnique<TBeachEnemyDataHandler>();
    TurretHandler = MakeUnique<TBeachTurretDataHandler>();
    ProjectileHandler = MakeUnique<TBeachProjectileDataHandler>();
    CampaignHandler = MakeUnique<TBeachCampaignDataHandler>();
    SupplyHandler = MakeUnique<TBeachSupplyDataHandler>();
    if (!EnemyHandler->Initialize(InDataSubsystem->GetEnemyConfigs(), EventHub)
        || !TurretHandler->Initialize({InDataSubsystem->GetTurretConfig()}, EventHub)
        || !ProjectileHandler->Initialize({InDataSubsystem->GetProjectileConfig()}, EventHub)
        || !CampaignHandler->Initialize({InDataSubsystem->GetCampaignConfig()}, EventHub)
        || !SupplyHandler->Initialize({InDataSubsystem->GetSupplyConfig()}, EventHub))
    {
        UE_LOG(LogBeachLogicCluster, Error, TEXT("BEACH_LOGIC_HANDLER_INIT_FAILED"));
        EnemyHandler.Reset();
        TurretHandler.Reset();
        ProjectileHandler.Reset();
        CampaignHandler.Reset();
        SupplyHandler.Reset();
        EventHub = nullptr;
        DataSubsystem.Reset();
        OwnerGameMode.Reset();
        return;
    }

    StorageManager = MakeUnique<FBeachStorageManager>();
    CampaignData = CampaignHandler->CreateData(BeachConfigIds::CampaignDefault);
    SupplyData = SupplyHandler->CreateData(BeachConfigIds::SupplyBattleBuffs);
    if (!StorageManager->Initialize() || !CampaignData.IsValid() || !SupplyData.IsValid())
    {
        SupplyHandler->DestroyAllData();
        CampaignHandler->DestroyAllData();
        if (StorageManager.IsValid())
        {
            StorageManager->Shutdown();
            StorageManager.Reset();
        }
        SupplyHandler->Deinitialize();
        CampaignHandler->Deinitialize();
        EnemyHandler->Deinitialize();
        TurretHandler->Deinitialize();
        ProjectileHandler->Deinitialize();
        SupplyHandler.Reset();
        CampaignHandler.Reset();
        ProjectileHandler.Reset();
        TurretHandler.Reset();
        EnemyHandler.Reset();
        EventHub = nullptr;
        DataSubsystem.Reset();
        OwnerGameMode.Reset();
        UE_LOG(LogBeachLogicCluster, Error, TEXT("BEACH_LOGIC_RUNTIME_INIT_FAILED"));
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

    LiveEnemies.Reset();
    RequeuedKinds.Reset();
    if (EnemyHandler.IsValid()) EnemyHandler->DestroyAllData();
    if (ProjectileHandler.IsValid()) ProjectileHandler->DestroyAllData();
    if (TurretHandler.IsValid()) TurretHandler->DestroyAllData();
    if (CampaignHandler.IsValid()) CampaignHandler->DestroyAllData();
    if (SupplyHandler.IsValid()) SupplyHandler->DestroyAllData();
    if (EnemyHandler.IsValid()) check(EnemyHandler->Deinitialize());
    if (ProjectileHandler.IsValid()) check(ProjectileHandler->Deinitialize());
    if (TurretHandler.IsValid()) check(TurretHandler->Deinitialize());
    if (CampaignHandler.IsValid()) check(CampaignHandler->Deinitialize());
    if (SupplyHandler.IsValid()) check(SupplyHandler->Deinitialize());
    EnemyHandler.Reset();
    ProjectileHandler.Reset();
    TurretHandler.Reset();
    CampaignHandler.Reset();
    SupplyHandler.Reset();
    CampaignData.Reset();
    SupplyData.Reset();
    TurretData.Reset();
    OwnerGameMode.Reset();
    EventHub = nullptr;
    DataSubsystem.Reset();

    UE_LOG(LogBeachLogicCluster, Display, TEXT("BEACH_LOGIC_STOPPED"));
}

UBeachDataSubsystem* UBeachLogicCluster::GetDataSubsystem() const
{
    return DataSubsystem.Get();
}

const TBeachCampaignData* UBeachLogicCluster::GetCampaignData() const
{
    return CampaignData.Pin().Get();
}

const TBeachSupplyData* UBeachLogicCluster::GetSupplyData() const
{
    return SupplyData.Pin().Get();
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

TSharedPtr<TBeachEnemyData> UBeachLogicCluster::FindMutableEnemy(const TBeachDataHandle<const TBeachEnemyData>& EnemyData) const
{
    const TSharedPtr<const TBeachEnemyData> Locked = EnemyData.Pin();
    if (!Locked.IsValid() || !EnemyHandler.IsValid())
    {
        return nullptr;
    }
    return EnemyHandler->FindMutableData(Locked->GetGuid());
}

TSharedPtr<TBeachProjectileData> UBeachLogicCluster::FindMutableProjectile(const TBeachDataHandle<const TBeachProjectileData>& ProjectileData) const
{
    const TSharedPtr<const TBeachProjectileData> Locked = ProjectileData.Pin();
    if (!Locked.IsValid() || !ProjectileHandler.IsValid())
    {
        return nullptr;
    }
    return ProjectileHandler->FindMutableData(Locked->GetGuid());
}

TSharedPtr<TBeachTurretData> UBeachLogicCluster::FindMutableTurret(const TBeachDataHandle<const TBeachTurretData>& InTurretData) const
{
    const TSharedPtr<const TBeachTurretData> Locked = InTurretData.Pin();
    if (!Locked.IsValid() || !TurretHandler.IsValid())
    {
        return nullptr;
    }
    return TurretHandler->FindMutableData(Locked->GetGuid());
}

bool UBeachLogicCluster::ApplyEnemyDamage(const TBeachDataHandle<const TBeachEnemyData>& EnemyData, float Damage)
{
    if (!bInitialized)
    {
        return false;
    }

    const TSharedPtr<TBeachEnemyData> Data = FindMutableEnemy(EnemyData);
    return Data.IsValid() && Data->ApplyDamage(Damage);
}

bool UBeachLogicCluster::ApplyProjectileDamage(
    const TBeachDataHandle<const TBeachProjectileData>& ProjectileData,
    const TBeachDataHandle<const TBeachEnemyData>& EnemyData)
{
    const TSharedPtr<TBeachProjectileData> Projectile = FindMutableProjectile(ProjectileData);
    const TSharedPtr<TBeachEnemyData> Enemy = FindMutableEnemy(EnemyData);
    if (!bInitialized || !Projectile.IsValid() || !Enemy.IsValid()
        || Projectile->GetDamage() <= 0.f || Enemy->IsDead() || Enemy->IsResolved())
    {
        return false;
    }

    const float Before = Enemy->GetHp();
    Enemy->ApplyDamage(Projectile->GetDamage());
    return Enemy->GetHp() < Before;
}

TBeachDataHandle<const TBeachTurretData> UBeachLogicCluster::RequestPlayerTurretData()
{
    if (!bInitialized || !TurretHandler.IsValid())
    {
        return {};
    }
    if (!TurretData.IsValid())
    {
        TurretData = TurretHandler->CreateData(BeachConfigIds::TurretPlayer);
    }
    return TurretData;
}

bool UBeachLogicCluster::SetTurretSensitivity(const TBeachDataHandle<const TBeachTurretData>& InTurretData, float InSensitivity)
{
    const TSharedPtr<TBeachTurretData> Data = FindMutableTurret(InTurretData);
    if (!Data.IsValid())
    {
        return false;
    }
    Data->SetSensitivity(InSensitivity);
    return true;
}

bool UBeachLogicCluster::SetTurretZoom(const TBeachDataHandle<const TBeachTurretData>& InTurretData, bool bZoom)
{
    const TSharedPtr<TBeachTurretData> Data = FindMutableTurret(InTurretData);
    if (!Data.IsValid())
    {
        return false;
    }
    Data->SetZoom(bZoom);
    return true;
}

bool UBeachLogicCluster::NotifyTurretShot(const TBeachDataHandle<const TBeachTurretData>& InTurretData, float Now, float IntervalScale)
{
    const TSharedPtr<TBeachTurretData> Data = FindMutableTurret(InTurretData);
    if (!Data.IsValid())
    {
        return false;
    }
    Data->NotifyShot(Now, IntervalScale);
    return true;
}

TBeachDataHandle<const TBeachProjectileData> UBeachLogicCluster::CreatePlayerProjectileData(float DamageScale)
{
    if (!bInitialized || !ProjectileHandler.IsValid())
    {
        return {};
    }
    const TBeachDataHandle<TBeachProjectileData> Created = ProjectileHandler->CreateData(BeachConfigIds::ProjectilePlayerCannon);
    if (const TSharedPtr<TBeachProjectileData> Data = Created.Pin())
    {
        Data->ScaleDamage(DamageScale);
    }
    return Created;
}

bool UBeachLogicCluster::TryResolveProjectile(const TBeachDataHandle<const TBeachProjectileData>& ProjectileData)
{
    const TSharedPtr<TBeachProjectileData> Data = FindMutableProjectile(ProjectileData);
    if (!Data.IsValid() || Data->IsResolved())
    {
        return false;
    }
    Data->MarkResolved();
    return true;
}

bool UBeachLogicCluster::ReleaseProjectileData(const TBeachDataHandle<const TBeachProjectileData>& ProjectileData)
{
    const TSharedPtr<const TBeachProjectileData> Locked = ProjectileData.Pin();
    return Locked.IsValid() && ProjectileHandler.IsValid() && ProjectileHandler->DestroyData(Locked->GetGuid());
}

TBeachDataHandle<const TBeachEnemyData> UBeachLogicCluster::CreateEnemyData(EBeachEnemyKind Kind, float HealthScale, float SpeedScale, float DamageScale)
{
    if (!bInitialized || !EnemyHandler.IsValid())
    {
        return {};
    }
    const TBeachDataHandle<TBeachEnemyData> Created = EnemyHandler->CreateData(BeachEnemyConfigId(Kind));
    if (const TSharedPtr<TBeachEnemyData> Data = Created.Pin())
    {
        Data->ConfigureRuntimeStats(
            Data->config->MaxHealth * HealthScale,
            Data->config->MoveSpeed * SpeedScale,
            Data->config->ContactDamage * DamageScale);
    }
    return Created;
}

float UBeachLogicCluster::GetFireIntervalScale(float Now) const
{
    return SupplyData.IsValid() ? SupplyData->GetFireIntervalScale(Now) : 1.f;
}

float UBeachLogicCluster::GetRoundDamageScale(float Now) const
{
    return SupplyData.IsValid() ? SupplyData->GetRoundDamageScale(Now) : 1.f;
}

void UBeachLogicCluster::SetSupplyMessage(const FString& Text, float Now)
{
    if (SupplyData.IsValid())
    {
        SupplyData->SetMessage(Text, Now);
    }
}

void UBeachLogicCluster::TickSupplyState(float Now)
{
    if (SupplyData.IsValid())
    {
        SupplyData->ClearExpiredMessage(Now);
    }
}

void UBeachLogicCluster::ApplyWebDebuff(float Now)
{
    if (!CampaignData.IsValid() || !SupplyData.IsValid() || !CampaignData->IsCombatActive() || CampaignData->IsFinished())
    {
        return;
    }

    SupplyData->ApplyWeb(Now);
    SetSupplyMessage(TEXT("蛛网命中！射速降低"), Now);
    UE_LOG(LogTemp, Display, TEXT("CAMPAIGN_WEB"));
}

void UBeachLogicCluster::UseSupply(EBeachSupply Supply, float Now)
{
    ABeachGameMode* GameMode = OwnerGameMode.Get();
    if (!GameMode || !CampaignData.IsValid() || !SupplyData.IsValid()
        || !CampaignData->IsCombatActive() || CampaignData->IsFinished() || GameMode->IsPausedByMenu())
    {
        return;
    }

    UBeachTravelSession* Session = Cast<UBeachTravelSession>(GameMode->GetGameInstance());
    if (!Session || !Session->Profile)
    {
        return;
    }
    if (Supply == EBeachSupply::RiceWine
        && CampaignData->GetHealth() >= CampaignData->GetMaxHealth()
        && !SupplyData->IsWebActive(Now))
    {
        SetSupplyMessage(TEXT("生命已满，当前无负面状态"), Now);
        return;
    }
    if (Supply == EBeachSupply::Firestorm && CampaignData->IsAirCombat())
    {
        SetSupplyMessage(TEXT("喷火仅可用于地面战斗"), Now);
        return;
    }
    if (Supply == EBeachSupply::Birds && !CampaignData->IsAirCombat())
    {
        SetSupplyMessage(TEXT("飞鸟大招仅可用于空战"), Now);
        return;
    }
    if (!Session->Consume(Supply))
    {
        SetSupplyMessage(TEXT("物资不足，可在商店购买"), Now);
        return;
    }

    switch (Supply)
    {
        case EBeachSupply::RiceWine:
            CampaignData->Heal(SupplyData->GetWineHeal());
            SupplyData->ClearWeb();
            SetSupplyMessage(TEXT("米酒：恢复生命，负面状态解除"), Now);
            break;
        case EBeachSupply::SpicyNoodles:
            SupplyData->StartFrenzy(Now);
            SetSupplyMessage(FString::Printf(TEXT("火鸡面：狂暴 %.0f 秒"), SupplyData->GetFrenzyDuration()), Now);
            break;
        case EBeachSupply::Firestorm:
            PerformFirestorm();
            SetSupplyMessage(TEXT("喷火！"), Now);
            break;
        case EBeachSupply::Birds:
            PerformBirdStrike();
            SetSupplyMessage(TEXT("飞鸟突袭！"), Now);
            break;
        default:
            break;
    }

    UE_LOG(
        LogTemp,
        Display,
        TEXT("CAMPAIGN_SUPPLY used=%d gold=%d"),
        static_cast<int32>(Supply),
        Session->Profile->Gold);
}

void UBeachLogicCluster::PerformFirestorm()
{
    ABeachGameMode* GameMode = OwnerGameMode.Get();
    if (!GameMode || !SupplyData.IsValid())
    {
        return;
    }
    auto* Turret = Cast<ABeachTurret>(UGameplayStatics::GetPlayerPawn(GameMode, 0));
    if (!Turret)
    {
        return;
    }
    UWorld* World = GameMode->GetWorld();
    FVector Center = Turret->CalculateAimPoint();
    FVector Offset = Center - Turret->GetActorLocation();
    const FBeachSupplyConfig* SupplyConfig = SupplyData->config;
    if (Offset.Size2D() > SupplyConfig->FirestormAimMaxDistance || Offset.Size2D() < SupplyConfig->FirestormAimMinDistance)
    {
        Center = Turret->GetActorLocation() + Turret->YawPivot->GetForwardVector() * SupplyConfig->FirestormFallbackAimDistance;
    }
    FHitResult Ground;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(FirestormGround), true, Turret);
    if (World->LineTraceSingleByChannel(
        Ground,
        Center + FVector(0, 0, SupplyConfig->FirestormGroundProbeUp),
        Center - FVector(0, 0, SupplyConfig->FirestormGroundProbeDown),
        ECC_Visibility,
        Query))
    {
        Center = Ground.ImpactPoint;
    }
    if (auto* System = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/Vefects/Free_Fire/Shared/Particles/NS_Fire_Floor_02.NS_Fire_Floor_02")))
    {
        for (int32 Index = 0; Index < 5; ++Index)
        {
            const float Angle = Index * 2 * PI / 5;
            const FVector Position = Center + FVector(FMath::Cos(Angle) * 260, FMath::Sin(Angle) * 260, 0);
            if (auto* FX = UNiagaraFunctionLibrary::SpawnSystemAtLocation(GameMode, System, Position, FRotator::ZeroRotator, FVector(2.5), true, true))
            {
                FTimerHandle Timer;
                GameMode->GetWorldTimerManager().SetTimer(
                    Timer,
                    FTimerDelegate::CreateWeakLambda(FX, [FX] { FX->Deactivate(); FX->DestroyComponent(); }),
                    3.f,
                    false);
            }
        }
    }
    TArray<ABeachEnemy*> Targets;
    for (TActorIterator<ABeachEnemy> It(World); It; ++It)
    {
        if (It->data.IsValid() && It->data->GetHp() > 0 && !It->IsAirborne() && FVector::Dist2D(It->GetActorLocation(), Center) < SupplyConfig->FirestormTargetRadius)
        {
            Targets.Add(*It);
        }
    }
    for (ABeachEnemy* Target : Targets)
    {
        UGameplayStatics::ApplyDamage(Target, SupplyConfig->FirestormDamage, Turret->GetController(), Turret, UDamageType::StaticClass());
    }
}

void UBeachLogicCluster::PerformBirdStrike()
{
    ABeachGameMode* GameMode = OwnerGameMode.Get();
    if (!GameMode || !SupplyData.IsValid())
    {
        return;
    }
    auto* Turret = Cast<ABeachTurret>(UGameplayStatics::GetPlayerPawn(GameMode, 0));
    if (!Turret)
    {
        return;
    }
    UWorld* World = GameMode->GetWorld();
    const FBeachSupplyConfig* SupplyConfig = SupplyData->config;
    TArray<ABeachEnemy*> Targets;
    for (TActorIterator<ABeachEnemy> It(World); It; ++It)
    {
        if (It->data.IsValid() && It->data->GetHp() > 0 && It->IsAirborne()
            && FVector::Dist(It->GetActorLocation(), Turret->GetActorLocation()) < SupplyConfig->BirdStrikeSearchRadius)
        {
            Targets.Add(*It);
        }
    }
    for (ABeachEnemy* Target : Targets)
    {
        const FVector Destination = Target->GetActorLocation();
        for (int32 Index = 0; Index < 3; ++Index)
        {
            const FVector Start = Turret->GetActorLocation()
                + Turret->GetActorRightVector() * (Index - 1) * 140
                + FVector(0, 0, 300 + Index * 100);
            if (auto* Bird = World->SpawnActor<ABeachBirdEffect>(Start, (Destination - Start).Rotation()))
            {
                Bird->Initialize(Destination);
            }
        }
        UGameplayStatics::ApplyDamage(Target, SupplyConfig->BirdStrikeDamage, Turret->GetController(), Turret, UDamageType::StaticClass());
    }
    if (Targets.IsEmpty())
    {
        for (int32 Index = 0; Index < 4; ++Index)
        {
            FVector Start = Turret->GetActorLocation()
                + Turret->GetActorRightVector() * (Index - 1.5f) * 120
                + FVector(0, 0, 320);
            if (auto* Bird = World->SpawnActor<ABeachBirdEffect>(Start, Turret->GetActorRotation()))
            {
                Bird->Initialize(Start + Turret->GetActorForwardVector() * 2200 + FVector(0, 0, 200));
            }
        }
    }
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

void UBeachLogicCluster::ResolveWaveEnemy(const TBeachDataHandle<const TBeachEnemyData>& EnemyData, bool bKilled)
{
    const TSharedPtr<const TBeachEnemyData> Locked = EnemyData.Pin();
    if (!Locked.IsValid() || !CampaignData.IsValid())
    {
        return;
    }
    const FGuid EnemyGuid = Locked->GetGuid();
    EBeachEnemyKind Kind = EBeachEnemyKind::Soldier;
    if (!LiveEnemies.RemoveAndCopyValue(EnemyGuid, Kind))
    {
        return;
    }
    const TSharedPtr<TBeachEnemyData> Enemy = EnemyHandler->FindMutableData(EnemyGuid);
    if (!Enemy.IsValid())
    {
        return;
    }

    CampaignData->SetEnemyCounts(LiveEnemies.Num(), CampaignData->GetRemaining());
    if (CampaignData->IsFinished())
    {
        EnemyHandler->DestroyData(EnemyGuid);
        return;
    }

    if (bKilled)
    {
        if (ABeachGameMode* GameMode = OwnerGameMode.Get())
        {
            if (UBeachTravelSession* Session = Cast<UBeachTravelSession>(GameMode->GetGameInstance()))
            {
                Session->RecordKill(Kind);
            }
        }
    }

    Enemy->MarkResolved(bKilled);
    CampaignData->RecordResolvedEnemy(bKilled, Enemy->GetContactDamage());
    UE_LOG(
        LogTemp,
        Display,
        TEXT("DEFENCE_RESOLVED kind=%d killed=%d kills=%d health=%.0f active=%d"),
        static_cast<int32>(Kind),
        bKilled,
        CampaignData->GetKills(),
        CampaignData->GetHealth(),
        CampaignData->GetActiveEnemies());
    EnemyHandler->DestroyData(EnemyGuid);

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

void UBeachLogicCluster::ReportLostEnemy(const TBeachDataHandle<const TBeachEnemyData>& EnemyData)
{
    const TSharedPtr<const TBeachEnemyData> Locked = EnemyData.Pin();
    if (!Locked.IsValid() || !CampaignData.IsValid())
    {
        return;
    }
    const FGuid EnemyGuid = Locked->GetGuid();
    EBeachEnemyKind Kind = EBeachEnemyKind::Soldier;
    if (!LiveEnemies.RemoveAndCopyValue(EnemyGuid, Kind))
    {
        return;
    }

    if (CampaignData->IsCombatActive() && !CampaignData->IsFinished())
    {
        CampaignData->SetEnemyCounts(LiveEnemies.Num(), CampaignData->GetRemaining() + 1);
        RequeuedKinds.Add(Kind);
        UE_LOG(
            LogTemp,
            Display,
            TEXT("WAVE_LOST_REQUEUED kind=%d remaining=%d"),
            static_cast<int32>(Kind),
            CampaignData->GetRemaining());
    }
    else
    {
        CampaignData->SetEnemyCounts(LiveEnemies.Num(), CampaignData->GetRemaining());
    }
    if (EnemyHandler.IsValid())
    {
        EnemyHandler->DestroyData(EnemyGuid);
    }
}

bool UBeachLogicCluster::IsEnemyLive(const ABeachEnemy* Enemy) const
{
    return Enemy != nullptr && LiveEnemies.Contains(Enemy->GetDataGuid());
}

EBeachEnemyKind UBeachLogicCluster::ChooseEnemyKind(const FBeachWaveConfig& WaveConfig, int32 SpawnOffset) const
{
    for (const FBeachSpawnGroupConfig& Group : WaveConfig.SpawnGroups)
    {
        if (SpawnOffset < Group.Count)
        {
            const FName ConfigId = Group.EnemyConfig != nullptr ? Group.EnemyConfig->GetConfigId() : NAME_None;
            if (ConfigId == FName(TEXT("Enemy.Runner"))) return EBeachEnemyKind::Runner;
            if (ConfigId == FName(TEXT("Enemy.Ant"))) return EBeachEnemyKind::Ant;
            if (ConfigId == FName(TEXT("Enemy.Spider"))) return EBeachEnemyKind::Spider;
            if (ConfigId == FName(TEXT("Enemy.Dragonfly"))) return EBeachEnemyKind::Dragonfly;
            return EBeachEnemyKind::Soldier;
        }
        SpawnOffset -= Group.Count;
    }
    return EBeachEnemyKind::Soldier;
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
        if (!EnemyHandler.IsValid() || !EnemyHandler->FindData(It.Key()).IsValid())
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
    else if (CampaignData->GetStage() < CampaignData->config->Stages.Num())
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
    if (!bInitialized || !CampaignData.IsValid() || !GameMode || !CampaignData->config)
    {
        return;
    }

    RefreshLiveEnemies();
    const float Now = GameMode->GetWorld()->GetTimeSeconds();
    const FBeachStageConfig* StageConfig = CampaignData->GetStageConfig();
    if (!StageConfig)
    {
        return;
    }
    const bool bAirCombat = CampaignData->IsAirCombat();
    const TArray<FBeachWaveConfig>& WaveList = bAirCombat ? StageConfig->AirWaves : StageConfig->GroundWaves;
    if (CampaignData->GetActiveEnemies() == 0
        && CampaignData->GetRemaining() == 0
        && Now >= CampaignData->GetNextWaveTime())
    {
        if (CampaignData->GetWave() >= WaveList.Num())
        {
            StartNextSegment();
            return;
        }

        const int32 Stage = CampaignData->GetStage();
        const FBeachWaveConfig& NextWave = WaveList[CampaignData->GetWave()];
        CampaignData->StartNextWave(NextWave.GetEnemyCount());
        WaveSpawnCursor = 0;
        NextSpawnTime = Now;
        UE_LOG(
            LogTemp,
            Display,
            TEXT("DEFENCE_WAVE %d station=%d air=%d count=%d"),
            CampaignData->GetWave(),
            Stage,
            CampaignData->IsAirCombat(),
            CampaignData->GetRemaining());
        if (bAirCombat && !NextWave.SpawnGroups.IsEmpty() && NextWave.SpawnGroups[0].EnemyConfig != nullptr)
        {
            const FBeachEnemyConfig* EnemyConfig = NextWave.SpawnGroups[0].EnemyConfig;
            UE_LOG(
                LogTemp,
                Display,
                TEXT("AIR_WAVE_TUNING station=%d wave=%d health=%.0f speed=%.0f damage=%.0f interval=%.2f"),
                Stage,
                CampaignData->GetWave(),
                EnemyConfig->MaxHealth * NextWave.HealthMultiplier,
                EnemyConfig->MoveSpeed * NextWave.SpeedMultiplier,
                EnemyConfig->ContactDamage * NextWave.DamageMultiplier,
                NextWave.SpawnInterval);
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

    const FBeachWaveConfig* WaveConfig = CampaignData->GetWaveConfig();
    if (!WaveConfig)
    {
        return;
    }
    const FBeachSpawnRulesConfig& Rules = CampaignData->config->SpawnRules;
    const int32 Stage = CampaignData->GetStage();
    const bool bReplacement = !RequeuedKinds.IsEmpty();
    const EBeachEnemyKind Kind = bReplacement ? RequeuedKinds[0] : ChooseEnemyKind(*WaveConfig, WaveSpawnCursor);
    const bool Mounted = Kind == EBeachEnemyKind::Ant || Kind == EBeachEnemyKind::Spider || Kind == EBeachEnemyKind::Dragonfly;
    const float HalfHeight = Mounted ? Rules.MountedSpawnHalfHeight : Rules.InfantrySpawnHalfHeight;
    const float Radius = Mounted ? Rules.MountedSpawnRadius : Rules.InfantrySpawnRadius;
    if (Rules.LaneOffsets.IsEmpty())
    {
        return;
    }
    const float LaneOffset = Rules.LaneOffsets[SpawnIndex % Rules.LaneOffsets.Num()];
    const float GroundLaneScale = Mounted ? Rules.MountedLaneScale : 1.f;
    const float LaneScale = WaveConfig->LaneScale * (bAirCombat ? 1.f : GroundLaneScale);
    const float Lateral = LaneOffset * LaneScale;
    FVector Spawn = Pawn->GetActorLocation()
        + Pawn->GetActorForwardVector() * WaveConfig->SpawnDistance
        + Pawn->GetActorRightVector() * Lateral;
    if (bAirCombat)
    {
        Spawn.Z += WaveConfig->HeightOffset + ((SpawnIndex % FMath::Max(1, Rules.AirHeightPatternSize)) - 1) * WaveConfig->HeightSpread;
    }
    else if (!FindGroundSpawn(Pawn, WaveConfig->SpawnDistance, Lateral, Radius, HalfHeight, nullptr, Spawn))
    {
        if (!FindGroundSpawn(Pawn, Rules.FallbackGroundDistance, Lateral, Radius, HalfHeight, nullptr, Spawn))
        {
            // Existing living enemies may temporarily occupy every safe lane.
            NextSpawnTime = Now + Rules.SpawnRetryDelay;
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
        const TBeachDataHandle<const TBeachEnemyData> EnemyData = CreateEnemyData(
            Kind, WaveConfig->HealthMultiplier, WaveConfig->SpeedMultiplier, WaveConfig->DamageMultiplier);
        const TSharedPtr<const TBeachEnemyData> EnemyDataLocked = EnemyData.Pin();
        if (!EnemyDataLocked.IsValid())
        {
            Enemy->Destroy();
            return;
        }
        Enemy->BindData(EnemyData);

        // Register before BeginPlay: even a pawn destroyed during spawning
        // must be accounted for exactly once and replaced if necessary.
        LiveEnemies.Add(EnemyDataLocked->GetGuid(), Kind);
        CampaignData->SetEnemyCounts(LiveEnemies.Num(), CampaignData->GetRemaining() - 1);
        ++SpawnIndex;
        if (bReplacement)
        {
            RequeuedKinds.RemoveAt(0);
        }
        else
        {
            ++WaveSpawnCursor;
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
    NextSpawnTime = Now + WaveConfig->SpawnInterval;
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
    if (!Pawn || !OwnerGameMode.IsValid() || !CampaignData.IsValid() || !CampaignData->config)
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
    const FBeachSpawnRulesConfig& Rules = CampaignData->config->SpawnRules;
    FCollisionQueryParams GroundQuery(SCENE_QUERY_STAT(SafeGroundSpawn), true, Pawn);
    FCollisionQueryParams ClearanceQuery(SCENE_QUERY_STAT(SafeGroundClearance), false, Pawn);
    if (Ignore)
    {
        GroundQuery.AddIgnoredActor(Ignore);
        ClearanceQuery.AddIgnoredActor(Ignore);
    }
    const FCollisionObjectQueryParams GroundObjects(ECC_WorldStatic);
    const FCollisionShape Capsule = FCollisionShape::MakeCapsule(Radius, HalfHeight);
    for (const float DistanceOffset : Rules.SearchDistanceOffsets)
    {
        const float Distance = ForwardDistance + DistanceOffset;
        if (Distance < Rules.SearchMinDistance || Distance > Rules.SearchMaxDistance)
        {
            continue;
        }
        for (const float LaneOffset : Rules.SearchLateralOffsets)
        {
            FVector Candidate = Origin + Forward * Distance + Right * (Lateral + LaneOffset);
            FHitResult Ground;
            if (!World->LineTraceSingleByObjectType(Ground, Candidate + FVector(0, 0, Rules.ProbeUp), Candidate - FVector(0, 0, Rules.ProbeDown), GroundObjects, GroundQuery))
            {
                continue;
            }
            if (Ground.ImpactNormal.Z < Rules.MinGroundNormalZ || FMath::Abs(Ground.ImpactPoint.Z - Origin.Z) > Rules.MaxHeightFromOrigin)
            {
                continue;
            }
            Candidate.Z = Ground.ImpactPoint.Z + HalfHeight + Rules.GroundClearance;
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
    if (!Enemy || !CampaignData.IsValid() || !CampaignData->config
        || !LiveEnemies.Contains(Enemy->GetDataGuid()) || Enemy->IsResolved())
    {
        return false;
    }
    APawn* Pawn = OwnerGameMode.IsValid() ? UGameplayStatics::GetPlayerPawn(OwnerGameMode.Get(), 0) : nullptr;
    if (!Pawn)
    {
        return false;
    }

    const FVector Before = Enemy->GetActorLocation();
    const FBeachSpawnRulesConfig& Rules = CampaignData->config->SpawnRules;
    const float DesiredDistance = FMath::Max(Rules.RecoverMinDistance, Rules.RecoverBaseDistance - Rules.RecoverDistanceStep * Attempt);
    const float Lane = FMath::Clamp(
        FVector::DotProduct(Before - Pawn->GetActorLocation(), Pawn->GetActorRightVector()),
        -Rules.RecoverLateralClamp,
        Rules.RecoverLateralClamp);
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
