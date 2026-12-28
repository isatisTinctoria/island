#include "System/BeachDataSubsystem.h"

#include "Config/BeachCampaignConfig.h"
#include "Config/BeachEnemyConfig.h"
#include "Config/BeachProjectileConfig.h"
#include "Config/BeachSupplyConfig.h"
#include "Config/BeachTurretConfig.h"

DEFINE_LOG_CATEGORY_STATIC(LogBeachDataSubsystem, Log, All);

void UBeachDataSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    bReady = false;
    SupplyHandler.Reset();
    TurretHandler.Reset();
    ProjectileHandler.Reset();
    EnemyHandler.Reset();
    CampaignHandler.Reset();
    if (EventHub.IsValid())
    {
        EventHub->Reset();
    }
    EventHub.Reset();
    Configs.Reset();

    EventHub = MakeUnique<FBeachEventHub>();
    EnemyHandler = MakeUnique<TBeachEnemyDataHandler>();
    CampaignHandler = MakeUnique<TBeachCampaignDataHandler>();
    ProjectileHandler = MakeUnique<TBeachProjectileDataHandler>();
    TurretHandler = MakeUnique<TBeachTurretDataHandler>();
    SupplyHandler = MakeUnique<TBeachSupplyDataHandler>();

    TArray<TUniquePtr<FBeachEnemyConfig>> EnemyConfigObjects = FBeachEnemyConfig::CreateDefaultConfigs();
    TArray<const FBeachEnemyConfig*> EnemyConfigPointers;
    EnemyConfigPointers.Reserve(EnemyConfigObjects.Num());

    for (TUniquePtr<FBeachEnemyConfig>& EnemyConfig : EnemyConfigObjects)
    {
        EnemyConfigPointers.Add(EnemyConfig.Get());
        Configs.Add(TUniquePtr<FBeachConfig>(MoveTemp(EnemyConfig)));
    }

    TUniquePtr<FBeachProjectileConfig> ProjectileConfigObject = FBeachProjectileConfig::CreateDefaultConfig();
    const FBeachProjectileConfig* ProjectileConfigPointer = ProjectileConfigObject.Get();
    TUniquePtr<FBeachTurretConfig> TurretConfigObject = FBeachTurretConfig::CreateDefaultConfig(ProjectileConfigPointer);
    const FBeachTurretConfig* TurretConfigPointer = TurretConfigObject.Get();

    Configs.Add(TUniquePtr<FBeachConfig>(MoveTemp(ProjectileConfigObject)));
    Configs.Add(TUniquePtr<FBeachConfig>(MoveTemp(TurretConfigObject)));
    TUniquePtr<FBeachCampaignConfig> CampaignConfigObject = FBeachCampaignConfig::CreateDefaultConfig(EnemyConfigPointers);
    if (!CampaignConfigObject.IsValid())
    {
        UE_LOG(LogBeachDataSubsystem, Error, TEXT("Failed to build campaign config."));
        TurretHandler.Reset();
        ProjectileHandler.Reset();
        EnemyHandler.Reset();
        CampaignHandler.Reset();
        SupplyHandler.Reset();
        EventHub.Reset();
        Configs.Reset();
        return;
    }
    const TArray<const FBeachCampaignConfig*> CampaignConfigPointers{CampaignConfigObject.Get()};
    Configs.Add(TUniquePtr<FBeachConfig>(MoveTemp(CampaignConfigObject)));
    TUniquePtr<FBeachSupplyConfig> SupplyConfigObject = FBeachSupplyConfig::CreateDefaultConfig();
    const TArray<const FBeachSupplyConfig*> SupplyConfigPointers{SupplyConfigObject.Get()};
    Configs.Add(TUniquePtr<FBeachConfig>(MoveTemp(SupplyConfigObject)));

    const TArray<const FBeachProjectileConfig*> ProjectileConfigPointers{ProjectileConfigPointer};
    const TArray<const FBeachTurretConfig*> TurretConfigPointers{TurretConfigPointer};

    if (!EnemyHandler->Initialize(EnemyConfigPointers, EventHub.Get())
        || !CampaignHandler->Initialize(CampaignConfigPointers, EventHub.Get())
        || !ProjectileHandler->Initialize(ProjectileConfigPointers, EventHub.Get())
        || !TurretHandler->Initialize(TurretConfigPointers, EventHub.Get())
        || !SupplyHandler->Initialize(SupplyConfigPointers, EventHub.Get()))
    {
        UE_LOG(LogBeachDataSubsystem, Error, TEXT("Failed to initialize data handlers."));

        TurretHandler.Reset();
        ProjectileHandler.Reset();
        EnemyHandler.Reset();
        CampaignHandler.Reset();
        SupplyHandler.Reset();
        EventHub.Reset();
        Configs.Reset();
        return;
    }

    bReady = true;
    UE_LOG(
        LogBeachDataSubsystem,
        Display,
        TEXT("BEACH_DATA_READY configs=%d enemyConfigs=%d turretConfigs=%d projectileConfigs=%d campaignConfigs=%d supplyConfigs=%d"),
        Configs.Num(),
        EnemyHandler->NumConfigs(),
        TurretHandler->NumConfigs(),
        ProjectileHandler->NumConfigs(),
        CampaignHandler->NumConfigs(),
        SupplyHandler->NumConfigs());
}

void UBeachDataSubsystem::Deinitialize()
{
    bReady = false;

    // Release dependents first. Config objects are the final native resources
    // to go away, after both handlers and the event hub.
    TurretHandler.Reset();
    ProjectileHandler.Reset();
    EnemyHandler.Reset();
    CampaignHandler.Reset();
    SupplyHandler.Reset();
    if (EventHub.IsValid())
    {
        EventHub->Reset();
    }
    EventHub.Reset();
    Configs.Reset();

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
