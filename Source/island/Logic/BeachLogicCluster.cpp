#include "Logic/BeachLogicCluster.h"

#include "BeachDefense.h"
#include "BeachIntro.h"
#include "Config/BeachConfigIds.h"
#include "System/BeachDataSubsystem.h"
#include "System/BeachOutGameSubsystem.h"
#include "Resource/BeachResourceKeys.h"

DEFINE_LOG_CATEGORY_STATIC(LogBeachLogicCluster, Log, All);

void UBeachLogicCluster::Initialize(UBeachDataSubsystem* InDataSubsystem)
{
    if (bInitialized)
    {
        return;
    }

    if (InDataSubsystem == nullptr || !InDataSubsystem->IsReady())
    {
        UE_LOG(LogBeachLogicCluster, Warning, TEXT("BEACH_LOGIC_NOT_READY data subsystem unavailable"));
        return;
    }

    OwnerGameMode = Cast<ABeachGameMode>(GetOuter());
    if (!OwnerGameMode.IsValid() || InDataSubsystem->GetCampaignConfig() == nullptr
        || InDataSubsystem->GetEnemyConfigs().IsEmpty()
        || InDataSubsystem->GetProjectileConfig() == nullptr
        || InDataSubsystem->GetTurretConfig() == nullptr
        || InDataSubsystem->GetSupplyConfig() == nullptr
        || InDataSubsystem->GetTimerConfig() == nullptr
        || InDataSubsystem->GetTimeProvider() == nullptr)
    {
        UE_LOG(LogBeachLogicCluster, Error, TEXT("BEACH_LOGIC_NOT_READY game mode or configs unavailable"));
        return;
    }

    DataSubsystem = InDataSubsystem;
    OutGameSubsystem = OwnerGameMode->GetGameInstance()?OwnerGameMode->GetGameInstance()->GetSubsystem<UBeachOutGameSubsystem>():nullptr;
    if (!OutGameSubsystem.IsValid() || !OutGameSubsystem->IsReady())
    {
        UE_LOG(LogBeachLogicCluster, Error, TEXT("BEACH_LOGIC_NOT_READY outgame subsystem unavailable"));
        DataSubsystem.Reset();
        return;
    }
    EnemyHandler = MakeUnique<TBeachEnemyDataHandler>();
    TurretHandler = MakeUnique<TBeachTurretDataHandler>();
    ProjectileHandler = MakeUnique<TBeachProjectileDataHandler>();
    CampaignHandler = MakeUnique<TBeachCampaignDataHandler>();
    SupplyHandler = MakeUnique<TBeachSupplyDataHandler>();
    TimerHandler = MakeUnique<TBeachTimerDataHandler>();
    if (!EnemyHandler->Initialize(InDataSubsystem->GetEnemyConfigs())
        || !TurretHandler->Initialize({InDataSubsystem->GetTurretConfig()})
        || !ProjectileHandler->Initialize({InDataSubsystem->GetProjectileConfig()})
        || !CampaignHandler->Initialize({InDataSubsystem->GetCampaignConfig()})
        || !SupplyHandler->Initialize({InDataSubsystem->GetSupplyConfig()})
        || !TimerHandler->Initialize({InDataSubsystem->GetTimerConfig()}))
    {
        UE_LOG(LogBeachLogicCluster, Error, TEXT("BEACH_LOGIC_HANDLER_INIT_FAILED"));
        EnemyHandler.Reset();
        TurretHandler.Reset();
        ProjectileHandler.Reset();
        CampaignHandler.Reset();
        SupplyHandler.Reset();
        TimerHandler.Reset();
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
        TimerHandler->Deinitialize();
        CampaignHandler->Deinitialize();
        EnemyHandler->Deinitialize();
        TurretHandler->Deinitialize();
        ProjectileHandler->Deinitialize();
        SupplyHandler.Reset();
        TimerHandler.Reset();
        CampaignHandler.Reset();
        ProjectileHandler.Reset();
        TurretHandler.Reset();
        EnemyHandler.Reset();
        DataSubsystem.Reset();
        OwnerGameMode.Reset();
        UE_LOG(LogBeachLogicCluster, Error, TEXT("BEACH_LOGIC_RUNTIME_INIT_FAILED"));
        return;
    }

    TimerHandler->SetTimeProvider(InDataSubsystem->GetTimeProvider());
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
    PendingSpawnRequests.Reset();
    if (EnemyHandler.IsValid()) EnemyHandler->DestroyAllData();
    if (ProjectileHandler.IsValid()) ProjectileHandler->DestroyAllData();
    if (TurretHandler.IsValid()) TurretHandler->DestroyAllData();
    if (CampaignHandler.IsValid()) CampaignHandler->DestroyAllData();
    if (SupplyHandler.IsValid()) SupplyHandler->DestroyAllData();
    if (TimerHandler.IsValid()) TimerHandler->DestroyAllData();
    if (EnemyHandler.IsValid()) check(EnemyHandler->Deinitialize());
    if (ProjectileHandler.IsValid()) check(ProjectileHandler->Deinitialize());
    if (TurretHandler.IsValid()) check(TurretHandler->Deinitialize());
    if (CampaignHandler.IsValid()) check(CampaignHandler->Deinitialize());
    if (SupplyHandler.IsValid()) check(SupplyHandler->Deinitialize());
    if (TimerHandler.IsValid()) check(TimerHandler->Deinitialize());
    EnemyHandler.Reset();
    ProjectileHandler.Reset();
    TurretHandler.Reset();
    CampaignHandler.Reset();
    SupplyHandler.Reset();
    TimerHandler.Reset();
    CampaignData.Reset();
    SupplyData.Reset();
    TurretData.Reset();
    OwnerGameMode.Reset();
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

TBeachDataHandle<const TBeachTimerData> UBeachLogicCluster::CreateTimer(const FBeachDateTime& TotalDuration, bool bContinueDuringPause)
{
    if (!bInitialized || !TimerHandler.IsValid())
    {
        return {};
    }
    return TimerHandler->CreateTimer(TotalDuration, bContinueDuringPause);
}

void UBeachLogicCluster::TickTimers(float DeltaSeconds, bool bGamePaused)
{
    if (bInitialized && TimerHandler.IsValid())
    {
        TimerHandler->Tick(DeltaSeconds, bGamePaused);
    }
}

void UBeachLogicCluster::ClearSpawnTimer()
{
    if (const TSharedPtr<const TBeachTimerData> Existing = NextSpawnTimer.Pin())
    {
        if (TimerHandler.IsValid())
        {
            TimerHandler->DestroyData(Existing->GetGuid());
        }
    }
    NextSpawnTimer.Reset();
}

void UBeachLogicCluster::ScheduleSpawnTimer(const FBeachDateTime& Duration)
{
    ClearSpawnTimer();
    if (TimerHandler.IsValid())
    {
        NextSpawnTimer = TimerHandler->CreateTimer(Duration.IsNegative() ? FBeachDateTime() : Duration, false);
    }
}

void UBeachLogicCluster::ScheduleSpawnTimer(float Seconds)
{
    ScheduleSpawnTimer(FBeachDateTime::FromSeconds(FMath::Max(0.f, Seconds)));
}

void UBeachLogicCluster::BeginCombatPhase()
{
    if (bInitialized && CampaignData.IsValid() && !CampaignData->IsCombatActive())
    {
        CampaignData->StartCombat();
        if (TimerHandler.IsValid())
        {
            CampaignData->SetWaveTimer(TimerHandler->CreateTimer(
                CampaignData->config->CombatStartDelay, false));
        }
    }
}

void UBeachLogicCluster::BeginAirCombatPhase()
{
    if (!bInitialized || !CampaignData.IsValid())
    {
        return;
    }

    LiveEnemies.Reset();
    RequeuedKinds.Reset();
    PendingSpawnRequests.Reset();
    NextSpawnTimer.Reset();
    CampaignData->BeginAirPhase();
    if (TimerHandler.IsValid())
    {
        CampaignData->SetWaveTimer(TimerHandler->CreateTimer(
            CampaignData->config->CombatStartDelay, false));
    }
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

bool UBeachLogicCluster::NotifyTurretShot(const TBeachDataHandle<const TBeachTurretData>& InTurretData, float IntervalScale)
{
    const TSharedPtr<TBeachTurretData> Data = FindMutableTurret(InTurretData);
    if (!Data.IsValid())
    {
        return false;
    }
    if (!TimerHandler.IsValid())
    {
        return false;
    }
    const FBeachDateTime Interval = Data->config->FireInterval * static_cast<double>(FMath::Max(0.f, IntervalScale));
    const TBeachDataHandle<TBeachTimerData> Cooldown = TimerHandler->CreateTimer(Interval, false);
    if (!Cooldown.IsValid())
    {
        return false;
    }
    Data->SetFireCooldownTimer(Cooldown);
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
        if (Kind == EBeachEnemyKind::Spider)
        {
            if (TimerHandler.IsValid())
            {
                Data->SetWebCooldownTimer(TimerHandler->CreateTimer(
                    Data->config->WebInitialDelay, false));
            }
        }
    }
    return Created;
}

bool UBeachLogicCluster::ConfirmEnemyWebCast(const FGuid& EnemyGuid)
{
    if (!EnemyHandler.IsValid() || !LiveEnemies.Contains(EnemyGuid))
    {
        return false;
    }
    const TSharedPtr<TBeachEnemyData> Data = EnemyHandler->FindMutableData(EnemyGuid);
    if (!Data.IsValid() || !Data->IsWebRequestPending() || !TimerHandler.IsValid())
    {
        return false;
    }
    const TBeachDataHandle<TBeachTimerData> Cooldown = TimerHandler->CreateTimer(
        Data->config->WebInterval, false);
    if (!Cooldown.IsValid())
    {
        Data->ClearPendingWebRequest();
        return false;
    }
    Data->SetWebCooldownTimer(Cooldown);
    return true;
}

bool UBeachLogicCluster::DeferEnemyWebCast(const FGuid& EnemyGuid)
{
    if (!EnemyHandler.IsValid() || !LiveEnemies.Contains(EnemyGuid))
    {
        return false;
    }
    const TSharedPtr<TBeachEnemyData> Data = EnemyHandler->FindMutableData(EnemyGuid);
    if (!Data.IsValid() || !Data->IsWebRequestPending() || !TimerHandler.IsValid())
    {
        return false;
    }
    const TBeachDataHandle<TBeachTimerData> Retry = TimerHandler->CreateTimer(
        Data->config->WebRetryDelay, false);
    if (!Retry.IsValid())
    {
        Data->ClearPendingWebRequest();
        return false;
    }
    Data->SetWebCooldownTimer(Retry);
    return true;
}

float UBeachLogicCluster::GetFireIntervalScale() const
{
    return SupplyData.IsValid() ? SupplyData->GetFireIntervalScale() : 1.f;
}

float UBeachLogicCluster::GetRoundDamageScale() const
{
    return SupplyData.IsValid() ? SupplyData->GetRoundDamageScale() : 1.f;
}

void UBeachLogicCluster::SetSupplyMessage(const FString& Text)
{
    if (!SupplyData.IsValid() || !TimerHandler.IsValid())
    {
        return;
    }
    if (const TSharedPtr<const TBeachTimerData> OldMessage = SupplyData->GetMessageTimer().Pin())
    {
        TimerHandler->DestroyData(OldMessage->GetGuid());
    }
    const TBeachDataHandle<TBeachTimerData> Timer = TimerHandler->CreateTimer(
        SupplyData->config->MessageDuration, false);
    SupplyData->SetMessage(Timer.IsValid() ? Text : FString(), Timer);
}

void UBeachLogicCluster::ApplyWebDebuff()
{
    if (!CampaignData.IsValid() || !SupplyData.IsValid() || !TimerHandler.IsValid() || !CampaignData->IsCombatActive() || CampaignData->IsFinished())
    {
        return;
    }

    const FBeachDateTime Duration = SupplyData->config->WebDuration;
    if (const TSharedPtr<const TBeachTimerData> Existing = SupplyData->GetWebTimer().Pin())
    {
        const TSharedPtr<TBeachTimerData> MutableTimer = TimerHandler->FindMutableData(Existing->GetGuid());
        const FBeachDateTime Remaining = Existing->GetRemainingTime();
        if (MutableTimer.IsValid() && Remaining < Duration)
        {
            MutableTimer->Extend(Duration - Remaining);
        }
    }
    else
    {
        SupplyData->SetWebTimer(TimerHandler->CreateTimer(Duration, false));
    }
    SetSupplyMessage(TEXT("蛛网命中！射速降低"));
    UE_LOG(LogTemp, Display, TEXT("CAMPAIGN_WEB"));
}

void UBeachLogicCluster::UseSupply(EBeachSupply Supply)
{
    ABeachGameMode* GameMode = OwnerGameMode.Get();
    if (!GameMode || !CampaignData.IsValid() || !SupplyData.IsValid()
        || !CampaignData->IsCombatActive() || CampaignData->IsFinished())
    {
        return;
    }

    if (Supply == EBeachSupply::RiceWine
        && CampaignData->GetHealth() >= CampaignData->GetMaxHealth()
        && !SupplyData->IsWebActive())
    {
        SetSupplyMessage(TEXT("生命已满，当前无负面状态"));
        return;
    }
    if (Supply == EBeachSupply::Firestorm && CampaignData->IsAirCombat())
    {
        SetSupplyMessage(TEXT("喷火仅可用于地面战斗"));
        return;
    }
    if (Supply == EBeachSupply::Birds && !CampaignData->IsAirCombat())
    {
        SetSupplyMessage(TEXT("飞鸟大招仅可用于空战"));
        return;
    }
    if (!OutGameSubsystem.IsValid() || !OutGameSubsystem->TryConsumeSupply(Supply))
    {
        SetSupplyMessage(TEXT("物资不足，可在商店购买"));
        return;
    }

    switch (Supply)
    {
        case EBeachSupply::RiceWine:
            CampaignData->Heal(SupplyData->GetWineHeal());
            if (const TSharedPtr<const TBeachTimerData> OldWeb = SupplyData->GetWebTimer().Pin())
            {
                TimerHandler->DestroyData(OldWeb->GetGuid());
            }
            SupplyData->SetWebTimer({});
            SetSupplyMessage(TEXT("米酒：恢复生命，负面状态解除"));
            break;
        case EBeachSupply::SpicyNoodles:
            if (const TSharedPtr<const TBeachTimerData> OldFrenzy = SupplyData->GetFrenzyTimer().Pin())
            {
                TimerHandler->DestroyData(OldFrenzy->GetGuid());
            }
            SupplyData->SetFrenzyTimer(TimerHandler->CreateTimer(
                SupplyData->config->FrenzyDuration, false));
            SetSupplyMessage(FString::Printf(TEXT("火鸡面：狂暴 %.0f 秒"), SupplyData->GetFrenzyDuration().toDouble()));
            break;
        case EBeachSupply::Firestorm:
            SetSupplyMessage(TEXT("喷火！"));
            OnAreaSkillRequestedEvent.Broadcast(Supply);
            break;
        case EBeachSupply::Birds:
            SetSupplyMessage(TEXT("飞鸟突袭！"));
            OnAreaSkillRequestedEvent.Broadcast(Supply);
            break;
        default:
            break;
    }

    UE_LOG(
        LogTemp,
        Display,
        TEXT("CAMPAIGN_SUPPLY used=%d gold=%d"),
        static_cast<int32>(Supply),
        OutGameSubsystem.IsValid()&&OutGameSubsystem->GetResourceData()?static_cast<int32>(OutGameSubsystem->GetResourceData()->Get(BeachResourceKey::Gold)):0);
}

int32 UBeachLogicCluster::ApplyAreaSkillTargets(EBeachSupply Supply, const TArray<FGuid>& TargetGuids)
{
    if (!bInitialized || !SupplyData.IsValid() || !CampaignData.IsValid() || !EnemyHandler.IsValid()
        || !CampaignData->IsCombatActive() || CampaignData->IsFinished())
    {
        return 0;
    }
    if (Supply != EBeachSupply::Firestorm && Supply != EBeachSupply::Birds)
    {
        return 0;
    }
    const float Damage = Supply == EBeachSupply::Firestorm
        ? SupplyData->config->FirestormDamage
        : SupplyData->config->BirdStrikeDamage;
    const bool bNeedsAirTarget = Supply == EBeachSupply::Birds;
    TSet<FGuid> Applied;
    int32 HitCount = 0;
    for (const FGuid& Guid : TargetGuids)
    {
        if (Applied.Contains(Guid) || !LiveEnemies.Contains(Guid))
        {
            continue;
        }
        const EBeachEnemyKind Kind = LiveEnemies.FindChecked(Guid);
        if ((Kind == EBeachEnemyKind::Dragonfly) != bNeedsAirTarget)
        {
            continue;
        }
        const TSharedPtr<TBeachEnemyData> Enemy = EnemyHandler->FindMutableData(Guid);
        if (!Enemy.IsValid() || Enemy->IsDead() || Enemy->IsResolved())
        {
            continue;
        }
        const float Before = Enemy->GetHp();
        Enemy->ApplyDamage(Damage);
        if (Enemy->GetHp() < Before)
        {
            Applied.Add(Guid);
            ++HitCount;
        }
    }
    return HitCount;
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
        if (OutGameSubsystem.IsValid()) OutGameSubsystem->ReportVictoryReward();
    }
    OnMatchEndedEvent.Broadcast(bWon);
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
        if (OutGameSubsystem.IsValid()) OutGameSubsystem->ReportEnemyKilled(Kind,1.0);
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
        CampaignData->ScheduleNextWave();
        if (TimerHandler.IsValid())
        {
            CampaignData->SetWaveTimer(TimerHandler->CreateTimer(
            CampaignData->config->WaveIntermissionDelay, false));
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
    if (!CampaignData.IsValid())
    {
        return;
    }

    if (CampaignData->IsAirCombat())
    {
        CampaignData->AdvanceAfterAirPhase();
        LiveEnemies.Reset();
        RequeuedKinds.Reset();
        PendingSpawnRequests.Reset();
        OnStageLandingRequestedEvent.Broadcast();
        UE_LOG(LogTemp, Display, TEXT("CAMPAIGN_LANDING station=%d"), CampaignData->GetStage());
    }
    else if (CampaignData->GetStage() < CampaignData->config->Stages.Num())
    {
        CampaignData->EndCombat();
        OnStageFlightRequestedEvent.Broadcast(CampaignData->GetStage() + 1);
        UE_LOG(LogTemp, Display, TEXT("CAMPAIGN_TAKEOFF station=%d"), CampaignData->GetStage());
    }
    else
    {
        EndMatchResult(true);
    }
}

void UBeachLogicCluster::UpdateWaves()
{
    if (!bInitialized || !CampaignData.IsValid() || !CampaignData->config)
    {
        return;
    }
    RefreshLiveEnemies();
    const FBeachStageConfig* StageConfig = CampaignData->GetStageConfig();
    if (!StageConfig)
    {
        return;
    }
    const bool bAirCombat = CampaignData->IsAirCombat();
    const TArray<FBeachWaveConfig>& WaveList = bAirCombat ? StageConfig->AirWaves : StageConfig->GroundWaves;
    if (CampaignData->GetActiveEnemies() == 0
        && CampaignData->GetRemaining() == 0
        && !CampaignData->HasWaveTimer())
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
        ClearSpawnTimer();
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
                NextWave.SpawnInterval.toDouble());
        }
    }

    TArray<FGuid> ReadyWebCasters;
    if (EnemyHandler.IsValid())
    {
        for (const TPair<FGuid, EBeachEnemyKind>& Pair : LiveEnemies)
        {
            if (Pair.Value != EBeachEnemyKind::Spider)
            {
                continue;
            }
            const TSharedPtr<TBeachEnemyData> Enemy = EnemyHandler->FindMutableData(Pair.Key);
            if (Enemy.IsValid() && Enemy->TryBeginWebRequest())
            {
                ReadyWebCasters.Add(Pair.Key);
            }
        }
    }
    for (const FGuid& EnemyGuid : ReadyWebCasters)
    {
        OnEnemyWebCastRequestedEvent.Broadcast(EnemyGuid);
    }
    if (!PendingSpawnRequests.IsEmpty())
    {
        return;
    }

    if (CampaignData->GetRemaining() <= 0 || NextSpawnTimer.IsValid())
    {
        return;
    }

    const FBeachWaveConfig* WaveConfig = CampaignData->GetWaveConfig();
    if (!WaveConfig)
    {
        return;
    }
    const bool bReplacement = !RequeuedKinds.IsEmpty();
    EBeachEnemyKind Kind = bReplacement ? RequeuedKinds[0] : ChooseEnemyKind(*WaveConfig, WaveSpawnCursor);
#if !UE_BUILD_SHIPPING
    if (bForceNextSpawnSpiderForTest)
    {
        bForceNextSpawnSpiderForTest = false;
        Kind = EBeachEnemyKind::Spider;
    }
#endif
    FBeachPendingEnemySpawn Request;
    Request.Kind = Kind;
    Request.HealthScale = WaveConfig->HealthMultiplier;
    Request.SpeedScale = WaveConfig->SpeedMultiplier;
    Request.DamageScale = WaveConfig->DamageMultiplier;
    Request.SpawnInterval = WaveConfig->SpawnInterval;
    Request.bReplacement = bReplacement;

    const FGuid RequestId = FGuid::NewGuid();
    PendingSpawnRequests.Add(RequestId, Request);
    OnEnemySpawnRequestedEvent.Broadcast(RequestId, Kind);
}

TBeachDataHandle<const TBeachEnemyData> UBeachLogicCluster::CreateEnemyDataForRequest(const FGuid& RequestId)
{
    const FBeachPendingEnemySpawn* Request = PendingSpawnRequests.Find(RequestId);
    if (!Request || !bInitialized)
    {
        return {};
    }
    const TBeachDataHandle<const TBeachEnemyData> EnemyData = CreateEnemyData(
        Request->Kind, Request->HealthScale, Request->SpeedScale, Request->DamageScale);
    const TSharedPtr<const TBeachEnemyData> Locked = EnemyData.Pin();
    if (!Locked.IsValid())
    {
        return {};
    }

    const FBeachPendingEnemySpawn Accepted = *Request;
    LiveEnemies.Add(Locked->GetGuid(), Accepted.Kind);
    CampaignData->SetEnemyCounts(LiveEnemies.Num(), CampaignData->GetRemaining() - 1);
    if (Accepted.bReplacement)
    {
        if (!RequeuedKinds.IsEmpty())
        {
            RequeuedKinds.RemoveAt(0);
        }
    }
    else
    {
        ++WaveSpawnCursor;
    }
    PendingSpawnRequests.Remove(RequestId);
    ScheduleSpawnTimer(Accepted.SpawnInterval);
    return EnemyData;
}

void UBeachLogicCluster::RejectEnemySpawnRequest(const FGuid& RequestId, float RetryDelay)
{
    FBeachPendingEnemySpawn Request;
    if (PendingSpawnRequests.RemoveAndCopyValue(RequestId, Request))
    {
        ScheduleSpawnTimer(RetryDelay);
    }
}
