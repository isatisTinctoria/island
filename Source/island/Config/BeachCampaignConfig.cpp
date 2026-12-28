#include "Config/BeachCampaignConfig.h"

#include "Config/BeachConfigIds.h"

FBeachCampaignConfig::FBeachCampaignConfig(
    FName InConfigId,
    float InMaxBaseHealth,
    float InCombatStartDelay,
    float InWaveIntermissionDelay,
    float InAirPhaseRepair,
    FBeachSpawnRulesConfig InSpawnRules,
    TArray<FBeachStageConfig> InStages)
    : FBeachConfig(InConfigId)
    , MaxBaseHealth(InMaxBaseHealth)
    , CombatStartDelay(InCombatStartDelay)
    , WaveIntermissionDelay(InWaveIntermissionDelay)
    , AirPhaseRepair(InAirPhaseRepair)
    , SpawnRules(MoveTemp(InSpawnRules))
    , Stages(MoveTemp(InStages))
{
}

const FBeachStageConfig* FBeachCampaignConfig::GetStage(int32 StageNumber) const
{
    const int32 Index = StageNumber - 1;
    return Stages.IsValidIndex(Index) ? &Stages[Index] : nullptr;
}

const FBeachWaveConfig* FBeachCampaignConfig::FindWaveConfig(int32 InStage, bool bAir, int32 InWave) const
{
    const FBeachStageConfig* StageConfig = GetStage(InStage);
    if (!StageConfig)
    {
        return nullptr;
    }
    const TArray<FBeachWaveConfig>& Waves = bAir ? StageConfig->AirWaves : StageConfig->GroundWaves;
    const int32 WaveIndex = InWave - 1;
    return Waves.IsValidIndex(WaveIndex) ? &Waves[WaveIndex] : nullptr;
}

TUniquePtr<FBeachCampaignConfig> FBeachCampaignConfig::CreateDefaultConfig(const TArray<const FBeachEnemyConfig*>& EnemyConfigs)
{
    auto FindEnemy = [&EnemyConfigs](FName Id) -> const FBeachEnemyConfig*
    {
        for (const FBeachEnemyConfig* Enemy : EnemyConfigs)
        {
            if (Enemy && Enemy->GetConfigId() == Id)
            {
                return Enemy;
            }
        }
        return nullptr;
    };

    const FBeachEnemyConfig* Soldier = FindEnemy(FName(TEXT("Enemy.Soldier")));
    const FBeachEnemyConfig* Runner = FindEnemy(FName(TEXT("Enemy.Runner")));
    const FBeachEnemyConfig* Ant = FindEnemy(FName(TEXT("Enemy.Ant")));
    const FBeachEnemyConfig* Spider = FindEnemy(FName(TEXT("Enemy.Spider")));
    const FBeachEnemyConfig* Dragonfly = FindEnemy(FName(TEXT("Enemy.Dragonfly")));
    check(Soldier && Runner && Ant && Spider && Dragonfly);

    auto Group = [](const FBeachEnemyConfig* Enemy, int32 Count)
    {
        return FBeachSpawnGroupConfig(Enemy, Count);
    };
    auto Wave = [](
        float Interval,
        float Distance,
        float HeightOffset,
        float HeightSpread,
        float LaneScale,
        float HealthScale,
        float SpeedScale,
        float DamageScale,
        TArray<FBeachSpawnGroupConfig> Groups)
    {
        return FBeachWaveConfig(
            Interval,
            Distance,
            HeightOffset,
            HeightSpread,
            LaneScale,
            HealthScale,
            SpeedScale,
            DamageScale,
            MoveTemp(Groups));
    };

    TArray<FBeachWaveConfig> Stage1Ground;
    Stage1Ground.Add(Wave(1.52f, 2200.f, 0.f, 0.f, 1.f, 1.f, 1.f, 1.f, {Group(Soldier, 6)}));
    Stage1Ground.Add(Wave(1.42f, 2200.f, 0.f, 0.f, 1.f, 1.f, 1.f, 1.f, {
        Group(Soldier, 1), Group(Runner, 1), Group(Soldier, 2), Group(Runner, 1), Group(Soldier, 2)
    }));

    TArray<FBeachWaveConfig> Stage2Ground;
    Stage2Ground.Add(Wave(1.39f, 2200.f, 0.f, 0.f, 1.f, 1.f, 1.f, 1.f, {
        Group(Runner, 1), Group(Ant, 1), Group(Soldier, 2), Group(Ant, 1), Group(Soldier, 1), Group(Runner, 1), Group(Ant, 1)
    }));
    Stage2Ground.Add(Wave(1.29f, 2200.f, 0.f, 0.f, 1.f, 1.f, 1.f, 1.f, {
        Group(Soldier, 1), Group(Spider, 1), Group(Ant, 1), Group(Soldier, 1), Group(Runner, 1),
        Group(Ant, 1), Group(Soldier, 1), Group(Spider, 1), Group(Ant, 1)
    }));

    TArray<FBeachWaveConfig> Stage3Ground;
    Stage3Ground.Add(Wave(1.26f, 2200.f, 0.f, 0.f, 1.f, 1.f, 1.f, 1.f, {
        Group(Ant, 1), Group(Soldier, 1), Group(Spider, 1), Group(Ant, 1), Group(Runner, 1),
        Group(Spider, 1), Group(Ant, 1), Group(Soldier, 1), Group(Spider, 1), Group(Ant, 1)
    }));
    Stage3Ground.Add(Wave(1.16f, 2200.f, 0.f, 0.f, 1.f, 1.f, 1.f, 1.f, {
        Group(Runner, 1), Group(Spider, 1), Group(Ant, 1), Group(Soldier, 1), Group(Spider, 1),
        Group(Ant, 1), Group(Runner, 1), Group(Spider, 1), Group(Ant, 1), Group(Soldier, 1), Group(Spider, 1)
    }));
    Stage3Ground.Add(Wave(1.06f, 2200.f, 0.f, 0.f, 1.f, 1.f, 1.f, 1.f, {
        Group(Ant, 1), Group(Runner, 1), Group(Spider, 1), Group(Ant, 1), Group(Soldier, 1), Group(Spider, 1),
        Group(Ant, 1), Group(Runner, 1), Group(Spider, 1), Group(Ant, 1), Group(Soldier, 1), Group(Spider, 1)
    }));

    TArray<FBeachWaveConfig> Stage1Air;
    Stage1Air.Add(Wave(2.15f, 3200.f, 200.f, 130.f, 1.35f, 1.f, 1.f, 1.f, {Group(Dragonfly, 6)}));

    TArray<FBeachWaveConfig> Stage2Air;
    Stage2Air.Add(Wave(1.85f, 3200.f, 200.f, 175.f, 1.55f, 1.15f, 34.f / 30.f, 17.f / 15.f, {Group(Dragonfly, 6)}));
    Stage2Air.Add(Wave(1.45f, 3100.f, 200.f, 220.f, 1.9f, 1.35f, 77.f / 60.f, 19.f / 15.f, {Group(Dragonfly, 8)}));

    TArray<FBeachStageConfig> Stages;
    Stages.Emplace(1, MoveTemp(Stage1Ground), MoveTemp(Stage1Air));
    Stages.Emplace(2, MoveTemp(Stage2Ground), MoveTemp(Stage2Air));
    Stages.Emplace(3, MoveTemp(Stage3Ground), TArray<FBeachWaveConfig>{});

    FBeachSpawnRulesConfig Rules(
        1000.f,
        0.4f,
        1.35f,
        200.f,
        550.f,
        3000.f,
        1200.f,
        1800.f,
        0.60f,
        480.f,
        8.f,
        650.f,
        1700.f,
        300.f,
        420.f,
        1.f,
        100.f,
        5.f,
        4500.f,
        750.f,
        125.f,
        88.f,
        75.f,
        35.f,
        3,
        {0.f, -220.f, 220.f, -420.f, 420.f},
        {0.f, -280.f, 280.f, -560.f, 560.f, -840.f, 840.f},
        {0.f, -220.f, 220.f, -440.f, 440.f, -660.f, 660.f});

    return MakeUnique<FBeachCampaignConfig>(
        BeachConfigIds::CampaignDefault,
        100.f,
        3.f,
        3.5f,
        18.f,
        MoveTemp(Rules),
        MoveTemp(Stages));
}
