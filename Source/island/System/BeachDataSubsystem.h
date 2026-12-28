#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Config/BeachConfig.h"
#include "Data/BeachCampaignDataHandler.h"
#include "Data/BeachEnemyDataHandler.h"
#include "Data/BeachProjectileDataHandler.h"
#include "Data/BeachSupplyDataHandler.h"
#include "Data/BeachTurretDataHandler.h"
#include "Events/BeachEventHub.h"
#include "BeachDataSubsystem.generated.h"

/**
 * Game-instance owner for native C++ configs, handlers, and the event hub.
 *
 * This is the only reflected part of the configuration/data foundation. The
 * configs, runtime data, handlers, and event hub deliberately stay native C++.
 */
UCLASS()
class ISLAND_API UBeachDataSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    bool IsReady() const
    {
        return bReady;
    }

    FBeachEventHub* GetEventHub() const
    {
        return EventHub.Get();
    }

    TBeachEnemyDataHandler* GetEnemyDataHandler() const
    {
        return EnemyHandler.Get();
    }

    TBeachCampaignDataHandler* GetCampaignDataHandler() const
    {
        return CampaignHandler.Get();
    }

    TBeachProjectileDataHandler* GetProjectileDataHandler() const
    {
        return ProjectileHandler.Get();
    }

    TBeachTurretDataHandler* GetTurretDataHandler() const
    {
        return TurretHandler.Get();
    }

    TBeachSupplyDataHandler* GetSupplyDataHandler() const
    {
        return SupplyHandler.Get();
    }

    const FBeachConfig* FindConfig(FName ConfigId) const;

    int32 NumConfigs() const
    {
        return Configs.Num();
    }

private:
    // Config objects are created first and destroyed last so every handler and
    // runtime data pointer stays valid for the whole game-instance lifetime.
    TArray<TUniquePtr<FBeachConfig>> Configs;
    TUniquePtr<FBeachEventHub> EventHub;
    TUniquePtr<TBeachEnemyDataHandler> EnemyHandler;
    TUniquePtr<TBeachCampaignDataHandler> CampaignHandler;
    TUniquePtr<TBeachProjectileDataHandler> ProjectileHandler;
    TUniquePtr<TBeachTurretDataHandler> TurretHandler;
    TUniquePtr<TBeachSupplyDataHandler> SupplyHandler;
    bool bReady = false;
};
