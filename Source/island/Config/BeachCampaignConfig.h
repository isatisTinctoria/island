#pragma once

#include "CoreMinimal.h"
#include "Config/BeachConfig.h"
#include "Config/BeachEnemyConfig.h"
#include "Time/BeachDateTime.h"

/** 波次配方中的一个有序区块。指针只能指向其他配置；nullptr 会被战役校验/构建辅助函数拒绝。 */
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

/** 一个地面或空中波次的完整配方与参数。 */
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

/** 属于一个阶段的地面与空中波次。 */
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

/** 一次关卡内防御运行的不可变规则。波次配方是显式数据，LogicCluster 只负责执行。 */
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
