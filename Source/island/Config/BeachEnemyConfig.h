#pragma once

#include "CoreMinimal.h"
#include "Config/BeachConfig.h"
#include "Time/BeachDateTime.h"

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
        FBeachDateTime InWebInitialDelay,
        FBeachDateTime InWebInterval,
        FBeachDateTime InWebRetryDelay);

    const FString DisplayName;
    const FString Description;
    const FString IconName;
    const float MaxHealth;
    const float MoveSpeed;
    const float ContactDamage;
    const int32 GoldReward;
    const FBeachDateTime WebInitialDelay;
    const FBeachDateTime WebInterval;
    const FBeachDateTime WebRetryDelay;

    /**
     * Builds the default enemy configuration objects in C++.
     * Values are intentionally kept equivalent to the current gameplay table.
     */
    static TArray<TUniquePtr<FBeachEnemyConfig>> CreateDefaultConfigs();
};
