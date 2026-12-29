#pragma once

#include "CoreMinimal.h"
#include "Config/BeachConfig.h"
#include "Config/BeachEnemyConfig.h"
#include "Time/BeachDateTime.h"

/**
 * One ordered block in a wave recipe. The pointer may only refer to another
 * config; nullptr is rejected by campaign validation/build helpers.
 */
struct FBeachSpawnGroupConfig
{
    FBeachSpawnGroupConfig(const FBeachEnemyConfig* InEnemyConfig, int32 InCount)
        : EnemyConfig(InEnemyConfig)
        , Count(InCount)
    {
    }

    const FBeachEnemyConfig* const EnemyConfig;
    const int32 Count;
};

/**
 * Complete recipe and tuning for one ground or air wave.
 */
struct FBeachWaveConfig
{
    FBeachWaveConfig(
        FBeachDateTime InSpawnInterval,
        float InHealthMultiplier,
        float InSpeedMultiplier,
        float InDamageMultiplier,
        TArray<FBeachSpawnGroupConfig> InSpawnGroups)
        : SpawnInterval(InSpawnInterval)
        , HealthMultiplier(InHealthMultiplier)
        , SpeedMultiplier(InSpeedMultiplier)
        , DamageMultiplier(InDamageMultiplier)
        , SpawnGroups(MoveTemp(InSpawnGroups))
    {
    }

    int32 GetEnemyCount() const
    {
        int32 Total = 0;
        for (const FBeachSpawnGroupConfig& Group : SpawnGroups)
        {
            Total += Group.Count;
        }
        return Total;
    }

    const FBeachDateTime SpawnInterval;
    const float HealthMultiplier;
    const float SpeedMultiplier;
    const float DamageMultiplier;
    const TArray<FBeachSpawnGroupConfig> SpawnGroups;
};

/**
 * Ground and air waves belonging to one stage.
 */
struct FBeachStageConfig
{
    FBeachStageConfig(int32 InStage, TArray<FBeachWaveConfig> InGroundWaves, TArray<FBeachWaveConfig> InAirWaves)
        : Stage(InStage)
        , GroundWaves(MoveTemp(InGroundWaves))
        , AirWaves(MoveTemp(InAirWaves))
    {
    }

    const int32 Stage;
    const TArray<FBeachWaveConfig> GroundWaves;
    const TArray<FBeachWaveConfig> AirWaves;
};

/**
 * Immutable rules for one in-level defence run. Wave recipes are explicit
 * data; LogicCluster only executes them.
 */
class FBeachCampaignConfig : public FBeachConfig
{
public:
    FBeachCampaignConfig(
        FName InConfigId,
        float InMaxBaseHealth,
        FBeachDateTime InCombatStartDelay,
        FBeachDateTime InWaveIntermissionDelay,
        float InAirPhaseRepair,
        TArray<FBeachStageConfig> InStages);

    const FBeachStageConfig* GetStage(int32 StageNumber) const;

    const FBeachWaveConfig* FindWaveConfig(int32 InStage, bool bAir, int32 InWave) const;

    const float MaxBaseHealth;
    const FBeachDateTime CombatStartDelay;
    const FBeachDateTime WaveIntermissionDelay;
    const float AirPhaseRepair;
    const TArray<FBeachStageConfig> Stages;

    static TUniquePtr<FBeachCampaignConfig> CreateDefaultConfig(const TArray<const FBeachEnemyConfig*>& EnemyConfigs);
};
