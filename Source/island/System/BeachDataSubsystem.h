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

/** 不可变原生 C++ 配置的 GameInstance 所有者。运行时 DataHandler 属于 UBeachLogicCluster，每场战斗一套；子系统只提供配置和局外服务依赖。 */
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
    // 配置对象最先创建、最后销毁，使所有 Handler 和
    // 运行时数据指针在整个 GameInstance 生命周期内有效。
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
