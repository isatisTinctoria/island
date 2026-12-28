#pragma once

#include "CoreMinimal.h"
#include "Config/BeachConfig.h"
#include "Config/BeachEnemyConfig.h"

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
        float InSpawnInterval,
        float InSpawnDistance,
        float InHeightOffset,
        float InHeightSpread,
        float InLaneScale,
        float InHealthMultiplier,
        float InSpeedMultiplier,
        float InDamageMultiplier,
        TArray<FBeachSpawnGroupConfig> InSpawnGroups)
        : SpawnInterval(InSpawnInterval)
        , SpawnDistance(InSpawnDistance)
        , HeightOffset(InHeightOffset)
        , HeightSpread(InHeightSpread)
        , LaneScale(InLaneScale)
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

    const float SpawnInterval;
    const float SpawnDistance;
    const float HeightOffset;
    const float HeightSpread;
    const float LaneScale;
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
        float InCombatStartDelay,
        float InWaveIntermissionDelay,
        float InAirPhaseRepair,
        TArray<FBeachStageConfig> InStages);

    const FBeachStageConfig* GetStage(int32 StageNumber) const;

    const FBeachWaveConfig* FindWaveConfig(int32 InStage, bool bAir, int32 InWave) const;

    const float MaxBaseHealth;
    const float CombatStartDelay;
    const float WaveIntermissionDelay;
    const float AirPhaseRepair;
    const TArray<FBeachStageConfig> Stages;

    static TUniquePtr<FBeachCampaignConfig> CreateDefaultConfig(const TArray<const FBeachEnemyConfig*>& EnemyConfigs);
};
