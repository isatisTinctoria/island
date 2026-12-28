#pragma once

#include "CoreMinimal.h"
#include "Config/BeachConfig.h"

/**
 * Immutable definition of one enemy archetype.
 *
 * Config instances hold gameplay values and references to other configs only.
 * They never hold presentation objects, runtime data, or engine assets.
 */
class FBeachEnemyConfig : public FBeachConfig
{
public:
    FBeachEnemyConfig(
        FName InConfigId,
        FString InDisplayName,
        FString InDescription,
        FString InIconName,
        float InMaxHealth,
        float InMoveSpeed,
        float InContactDamage,
        int32 InGoldReward,
        float InDefenceContactDistance,
        float InWebInitialDelay,
        float InWebInterval,
        float InWebRange,
        float InWebProjectileSpeed,
        float InWebProjectileLifetime,
        float InWebImpactMargin);

    const FString DisplayName;
    const FString Description;
    const FString IconName;
    const float MaxHealth;
    const float MoveSpeed;
    const float ContactDamage;
    const int32 GoldReward;
    const float DefenceContactDistance;
    const float WebInitialDelay;
    const float WebInterval;
    const float WebRange;
    const float WebProjectileSpeed;
    const float WebProjectileLifetime;
    const float WebImpactMargin;

    /**
     * Builds the default enemy configuration objects in C++.
     * Values are intentionally kept equivalent to the current gameplay table.
     */
    static TArray<TUniquePtr<FBeachEnemyConfig>> CreateDefaultConfigs();
};
