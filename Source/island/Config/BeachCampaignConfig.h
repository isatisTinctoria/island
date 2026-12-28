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
 * Spawn placement and recovery tuning shared by all encounters.
 */
struct FBeachSpawnRulesConfig
{
    FBeachSpawnRulesConfig(
        float InFallbackGroundDistance,
        float InSpawnRetryDelay,
        float InMountedLaneScale,
        float InAirHeightBase,
        float InSearchMinDistance,
        float InSearchMaxDistance,
        float InProbeUp,
        float InProbeDown,
        float InMinGroundNormalZ,
        float InMaxHeightFromOrigin,
        float InGroundClearance,
        float InRecoverMinDistance,
        float InRecoverBaseDistance,
        float InRecoverDistanceStep,
        float InRecoverLateralClamp,
        float InGroundProgressCheckInterval,
        float InGroundProgressStep,
        float InGroundStuckTime,
        float InGroundOutOfAreaDistance,
        float InGroundOutOfAreaHeight,
        float InMountedSpawnHalfHeight,
        float InInfantrySpawnHalfHeight,
        float InMountedSpawnRadius,
        float InInfantrySpawnRadius,
        int32 InAirHeightPatternSize,
        TArray<float> InLaneOffsets,
        TArray<float> InSearchDistanceOffsets,
        TArray<float> InSearchLateralOffsets)
        : FallbackGroundDistance(InFallbackGroundDistance)
        , SpawnRetryDelay(InSpawnRetryDelay)
        , MountedLaneScale(InMountedLaneScale)
        , AirHeightBase(InAirHeightBase)
        , SearchMinDistance(InSearchMinDistance)
        , SearchMaxDistance(InSearchMaxDistance)
        , ProbeUp(InProbeUp)
        , ProbeDown(InProbeDown)
        , MinGroundNormalZ(InMinGroundNormalZ)
        , MaxHeightFromOrigin(InMaxHeightFromOrigin)
        , GroundClearance(InGroundClearance)
        , RecoverMinDistance(InRecoverMinDistance)
        , RecoverBaseDistance(InRecoverBaseDistance)
        , RecoverDistanceStep(InRecoverDistanceStep)
        , RecoverLateralClamp(InRecoverLateralClamp)
        , GroundProgressCheckInterval(InGroundProgressCheckInterval)
        , GroundProgressStep(InGroundProgressStep)
        , GroundStuckTime(InGroundStuckTime)
        , GroundOutOfAreaDistance(InGroundOutOfAreaDistance)
        , GroundOutOfAreaHeight(InGroundOutOfAreaHeight)
        , MountedSpawnHalfHeight(InMountedSpawnHalfHeight)
        , InfantrySpawnHalfHeight(InInfantrySpawnHalfHeight)
        , MountedSpawnRadius(InMountedSpawnRadius)
        , InfantrySpawnRadius(InInfantrySpawnRadius)
        , AirHeightPatternSize(InAirHeightPatternSize)
        , LaneOffsets(MoveTemp(InLaneOffsets))
        , SearchDistanceOffsets(MoveTemp(InSearchDistanceOffsets))
        , SearchLateralOffsets(MoveTemp(InSearchLateralOffsets))
    {
    }

    const float FallbackGroundDistance;
    const float SpawnRetryDelay;
    const float MountedLaneScale;
    const float AirHeightBase;
    const float SearchMinDistance;
    const float SearchMaxDistance;
    const float ProbeUp;
    const float ProbeDown;
    const float MinGroundNormalZ;
    const float MaxHeightFromOrigin;
    const float GroundClearance;
    const float RecoverMinDistance;
    const float RecoverBaseDistance;
    const float RecoverDistanceStep;
    const float RecoverLateralClamp;
    const float GroundProgressCheckInterval;
    const float GroundProgressStep;
    const float GroundStuckTime;
    const float GroundOutOfAreaDistance;
    const float GroundOutOfAreaHeight;
    const float MountedSpawnHalfHeight;
    const float InfantrySpawnHalfHeight;
    const float MountedSpawnRadius;
    const float InfantrySpawnRadius;
    const int32 AirHeightPatternSize;
    const TArray<float> LaneOffsets;
    const TArray<float> SearchDistanceOffsets;
    const TArray<float> SearchLateralOffsets;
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
        FBeachSpawnRulesConfig InSpawnRules,
        TArray<FBeachStageConfig> InStages);

    const FBeachStageConfig* GetStage(int32 StageNumber) const;

    const FBeachWaveConfig* FindWaveConfig(int32 InStage, bool bAir, int32 InWave) const;

    const float MaxBaseHealth;
    const float CombatStartDelay;
    const float WaveIntermissionDelay;
    const float AirPhaseRepair;
    const FBeachSpawnRulesConfig SpawnRules;
    const TArray<FBeachStageConfig> Stages;

    static TUniquePtr<FBeachCampaignConfig> CreateDefaultConfig(const TArray<const FBeachEnemyConfig*>& EnemyConfigs);
};
