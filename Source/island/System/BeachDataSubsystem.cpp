#include "System/BeachDataSubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogBeachDataSubsystem, Log, All);

void UBeachDataSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    bReady = false;
    Configs.Reset();
    EnemyConfigs.Reset();
    ProjectileConfig = nullptr;
    TurretConfig = nullptr;
    CampaignConfig = nullptr;
    SupplyConfig = nullptr;
    TimerConfig = nullptr;
    SessionClock.Reset();


    TArray<TUniquePtr<FBeachEnemyConfig>> EnemyConfigObjects = FBeachEnemyConfig::CreateDefaultConfigs();
    TArray<const FBeachEnemyConfig*> EnemyConfigPointers;
    EnemyConfigPointers.Reserve(EnemyConfigObjects.Num());
    for (TUniquePtr<FBeachEnemyConfig>& EnemyConfig : EnemyConfigObjects)
    {
        EnemyConfigPointers.Add(EnemyConfig.Get());
        Configs.Add(TUniquePtr<FBeachConfig>(MoveTemp(EnemyConfig)));
    }
    EnemyConfigs = EnemyConfigPointers;

    TUniquePtr<FBeachProjectileConfig> ProjectileConfigObject = FBeachProjectileConfig::CreateDefaultConfig();
    ProjectileConfig = ProjectileConfigObject.Get();
    TUniquePtr<FBeachTurretConfig> TurretConfigObject = FBeachTurretConfig::CreateDefaultConfig(ProjectileConfig);
    TurretConfig = TurretConfigObject.Get();
    Configs.Add(TUniquePtr<FBeachConfig>(MoveTemp(ProjectileConfigObject)));
    Configs.Add(TUniquePtr<FBeachConfig>(MoveTemp(TurretConfigObject)));

    TUniquePtr<FBeachCampaignConfig> CampaignConfigObject = FBeachCampaignConfig::CreateDefaultConfig(EnemyConfigPointers);
    if (!CampaignConfigObject.IsValid())
    {
        UE_LOG(LogBeachDataSubsystem, Error, TEXT("Failed to build campaign config."));
        Configs.Reset();
        EnemyConfigs.Reset();
        ProjectileConfig = nullptr;
        TurretConfig = nullptr;
        return;
    }
    CampaignConfig = CampaignConfigObject.Get();
    Configs.Add(TUniquePtr<FBeachConfig>(MoveTemp(CampaignConfigObject)));

    TUniquePtr<FBeachSupplyConfig> SupplyConfigObject = FBeachSupplyConfig::CreateDefaultConfig();
    SupplyConfig = SupplyConfigObject.Get();
    Configs.Add(TUniquePtr<FBeachConfig>(MoveTemp(SupplyConfigObject)));

    TUniquePtr<FBeachTimerConfig> TimerConfigObject = FBeachTimerConfig::CreateDefaultConfig();
    TimerConfig = TimerConfigObject.Get();
    Configs.Add(TUniquePtr<FBeachConfig>(MoveTemp(TimerConfigObject)));

    SessionClock = MakeUnique<FBeachSessionClock>();

    bReady = true;
    UE_LOG(
        LogBeachDataSubsystem,
        Display,
        TEXT("BEACH_DATA_READY configs=%d enemyConfigs=%d turretConfigs=%d projectileConfigs=%d campaignConfigs=%d supplyConfigs=%d timerConfigs=%d"),
        Configs.Num(),
        EnemyConfigs.Num(),
        1,
        1,
        1,
        1,
        1);
}

void UBeachDataSubsystem::Deinitialize()
{
    bReady = false;

    Configs.Reset();
    EnemyConfigs.Reset();
    ProjectileConfig = nullptr;
    TurretConfig = nullptr;
    CampaignConfig = nullptr;
    SupplyConfig = nullptr;
    TimerConfig = nullptr;
    SessionClock.Reset();

    Super::Deinitialize();
}

const FBeachConfig* UBeachDataSubsystem::FindConfig(FName ConfigId) const
{
    for (const TUniquePtr<FBeachConfig>& Config : Configs)
    {
        if (Config.IsValid() && Config->GetConfigId() == ConfigId)
        {
            return Config.Get();
        }
    }

    return nullptr;
}
