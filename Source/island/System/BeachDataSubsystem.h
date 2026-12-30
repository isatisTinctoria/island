#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Config/BeachConfig.h"
#include "Config/BeachCampaignConfig.h"
#include "Config/BeachEnemyConfig.h"
#include "Config/BeachProjectileConfig.h"
#include "Config/BeachSupplyConfig.h"
#include "Config/BeachTimerConfig.h"
#include "Config/BeachResourceConfig.h"
#include "Config/BeachVanityConfig.h"
#include "Config/BeachProfileDefaultsConfig.h"
#include "Config/BeachBestiaryConfig.h"
#include "Config/BeachShopConfig.h"
#include "Config/BeachTurretConfig.h"
#include "Time/BeachSessionClock.h"
#include "BeachDataSubsystem.generated.h"

/**
 * Game-instance owner for immutable native C++ configs.
 *
 * Runtime data handlers belong to UBeachLogicCluster, one set per combat
 * session. The subsystem only supplies configs (and the neutral event hub
 * until the per-object event migration is complete).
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

    const TArray<const FBeachEnemyConfig*>& GetEnemyConfigs() const { return EnemyConfigs; }
    const FBeachProjectileConfig* GetProjectileConfig() const { return ProjectileConfig; }
    const FBeachTurretConfig* GetTurretConfig() const { return TurretConfig; }
    const FBeachCampaignConfig* GetCampaignConfig() const { return CampaignConfig; }
    const FBeachSupplyConfig* GetSupplyConfig() const { return SupplyConfig; }
    const FBeachTimerConfig* GetTimerConfig() const { return TimerConfig; }
    const FBeachResourceConfig* GetResourceConfig() const { return ResourceConfig; }
    const FBeachVanityConfig* GetVanityConfig() const { return VanityConfig; }
    const FBeachProfileDefaultsConfig* GetProfileDefaultsConfig() const { return ProfileDefaultsConfig; }
    const FBeachBestiaryConfig* GetBestiaryConfig() const { return BestiaryConfig; }
    const FBeachShopConfig* GetShopConfig() const { return ShopConfig; }
    const IBeachTimeProvider* GetTimeProvider() const { return SessionClock.Get(); }

    const FBeachConfig* FindConfig(FName ConfigId) const;

    int32 NumConfigs() const
    {
        return Configs.Num();
    }

private:
    // Config objects are created first and destroyed last so every handler and
    // runtime data pointer stays valid for the whole game-instance lifetime.
    TArray<TUniquePtr<FBeachConfig>> Configs;
    TArray<const FBeachEnemyConfig*> EnemyConfigs;
    const FBeachProjectileConfig* ProjectileConfig = nullptr;
    const FBeachTurretConfig* TurretConfig = nullptr;
    const FBeachCampaignConfig* CampaignConfig = nullptr;
    const FBeachSupplyConfig* SupplyConfig = nullptr;
    const FBeachTimerConfig* TimerConfig = nullptr;
    const FBeachResourceConfig* ResourceConfig = nullptr;
    const FBeachVanityConfig* VanityConfig = nullptr;
    const FBeachProfileDefaultsConfig* ProfileDefaultsConfig = nullptr;
    const FBeachBestiaryConfig* BestiaryConfig = nullptr;
    const FBeachShopConfig* ShopConfig = nullptr;
    TUniquePtr<FBeachSessionClock> SessionClock;
    bool bReady = false;
};
