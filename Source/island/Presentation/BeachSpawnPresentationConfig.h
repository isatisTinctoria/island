#pragma once

#include "CoreMinimal.h"

struct FBeachWavePresentationConfig
{
    FBeachWavePresentationConfig(float InSpawnDistance, float InHeightOffset, float InHeightSpread, float InLaneScale)
        : SpawnDistance(InSpawnDistance)
        , HeightOffset(InHeightOffset)
        , HeightSpread(InHeightSpread)
        , LaneScale(InLaneScale)
    {
    }

    const float SpawnDistance;
    const float HeightOffset;
    const float HeightSpread;
    const float LaneScale;
};

struct FBeachStagePresentationConfig
{
    FBeachStagePresentationConfig(int32 InStage, TArray<FBeachWavePresentationConfig> InGroundWaves, TArray<FBeachWavePresentationConfig> InAirWaves)
        : Stage(InStage)
        , GroundWaves(MoveTemp(InGroundWaves))
        , AirWaves(MoveTemp(InAirWaves))
    {
    }

    const int32 Stage;
    const TArray<FBeachWavePresentationConfig> GroundWaves;
    const TArray<FBeachWavePresentationConfig> AirWaves;
};

/**
 * Presentation-owned spawn placement, collision clearance and stuck-recovery tuning.
 * Logic decides when/what to spawn; presentation turns that into a world transform.
 */
struct FBeachSpawnPresentationConfig
{
    FBeachSpawnPresentationConfig(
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
        TArray<float> InSearchLateralOffsets,
        TArray<FBeachStagePresentationConfig> InStages)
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
        , Stages(MoveTemp(InStages))
    {
    }

    static FBeachSpawnPresentationConfig CreateDefault();

    const FBeachStagePresentationConfig* GetStage(int32 StageNumber) const
    {
        return Stages.IsValidIndex(StageNumber - 1) ? &Stages[StageNumber - 1] : nullptr;
    }

    const FBeachWavePresentationConfig* GetWaveLayout(int32 StageNumber, bool bAir, int32 WaveNumber) const
    {
        const FBeachStagePresentationConfig* StageConfig = GetStage(StageNumber);
        if (!StageConfig)
        {
            return nullptr;
        }
        const TArray<FBeachWavePresentationConfig>& Waves = bAir ? StageConfig->AirWaves : StageConfig->GroundWaves;
        return Waves.IsValidIndex(WaveNumber - 1) ? &Waves[WaveNumber - 1] : nullptr;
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
    const TArray<FBeachStagePresentationConfig> Stages;
};
