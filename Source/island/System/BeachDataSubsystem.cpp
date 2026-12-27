#include "System/BeachDataSubsystem.h"

#include "Config/BeachEnemyConfig.h"

DEFINE_LOG_CATEGORY_STATIC(LogBeachDataSubsystem, Log, All);

void UBeachDataSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    bReady = false;
    EnemyHandler.Reset();
    if (EventHub.IsValid())
    {
        EventHub->Reset();
    }
    EventHub.Reset();
    Configs.Reset();

    EventHub = MakeUnique<FBeachEventHub>();
    EnemyHandler = MakeUnique<TBeachEnemyDataHandler>();

    TArray<TUniquePtr<FBeachEnemyConfig>> EnemyConfigObjects = FBeachEnemyConfig::CreateDefaultConfigs();
    TArray<const FBeachEnemyConfig*> EnemyConfigPointers;
    EnemyConfigPointers.Reserve(EnemyConfigObjects.Num());

    for (TUniquePtr<FBeachEnemyConfig>& EnemyConfig : EnemyConfigObjects)
    {
        EnemyConfigPointers.Add(EnemyConfig.Get());
        Configs.Add(TUniquePtr<FBeachConfig>(MoveTemp(EnemyConfig)));
    }

    if (!EnemyHandler->Initialize(EnemyConfigPointers, EventHub.Get()))
    {
        UE_LOG(LogBeachDataSubsystem, Error, TEXT("Failed to initialize enemy config handler."));

        EnemyHandler.Reset();
        EventHub.Reset();
        Configs.Reset();
        return;
    }

    bReady = true;
    UE_LOG(
        LogBeachDataSubsystem,
        Display,
        TEXT("BEACH_DATA_READY configs=%d enemyConfigs=%d"),
        Configs.Num(),
        EnemyHandler->NumConfigs());
}

void UBeachDataSubsystem::Deinitialize()
{
    bReady = false;

    // Release dependents first. Config objects are the final native resources
    // to go away, after both handlers and the event hub.
    EnemyHandler.Reset();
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
