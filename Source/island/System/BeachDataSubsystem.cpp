#include "System/BeachDataSubsystem.h"

#include "Config/BeachCampaignConfig.h"
#include "Config/BeachEnemyConfig.h"
#include "Config/BeachProjectileConfig.h"
#include "Config/BeachTurretConfig.h"

DEFINE_LOG_CATEGORY_STATIC(LogBeachDataSubsystem, Log, All);

void UBeachDataSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    bReady = false;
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
    TUniquePtr<FBeachCampaignConfig> CampaignConfigObject = FBeachCampaignConfig::CreateDefaultConfig();
    const TArray<const FBeachCampaignConfig*> CampaignConfigPointers{CampaignConfigObject.Get()};
    Configs.Add(TUniquePtr<FBeachConfig>(MoveTemp(CampaignConfigObject)));

    const TArray<const FBeachProjectileConfig*> ProjectileConfigPointers{ProjectileConfigPointer};
    const TArray<const FBeachTurretConfig*> TurretConfigPointers{TurretConfigPointer};

    if (!EnemyHandler->Initialize(EnemyConfigPointers, EventHub.Get())
        || !CampaignHandler->Initialize(CampaignConfigPointers, EventHub.Get())
        || !ProjectileHandler->Initialize(ProjectileConfigPointers, EventHub.Get())
        || !TurretHandler->Initialize(TurretConfigPointers, EventHub.Get()))
    {
        UE_LOG(LogBeachDataSubsystem, Error, TEXT("Failed to initialize data handlers."));

        TurretHandler.Reset();
        ProjectileHandler.Reset();
        EnemyHandler.Reset();
        CampaignHandler.Reset();
        EventHub.Reset();
        Configs.Reset();
        return;
    }

    bReady = true;
    UE_LOG(
        LogBeachDataSubsystem,
        Display,
        TEXT("BEACH_DATA_READY configs=%d enemyConfigs=%d turretConfigs=%d projectileConfigs=%d campaignConfigs=%d"),
        Configs.Num(),
        EnemyHandler->NumConfigs(),
        TurretHandler->NumConfigs(),
        ProjectileHandler->NumConfigs(),
        CampaignHandler->NumConfigs());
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
