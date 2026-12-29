#include "Config/BeachCampaignConfig.h"

#include "Config/BeachConfigIds.h"

FBeachCampaignConfig::FBeachCampaignConfig(
    FName InConfigId,
    float InMaxBaseHealth,
    FBeachDateTime InCombatStartDelay,
    FBeachDateTime InWaveIntermissionDelay,
    float InAirPhaseRepair,
    TArray<FBeachStageConfig> InStages)
    : FBeachConfig(InConfigId)
    , MaxBaseHealth(InMaxBaseHealth)
    , CombatStartDelay(InCombatStartDelay)
    , WaveIntermissionDelay(InWaveIntermissionDelay)
    , AirPhaseRepair(InAirPhaseRepair)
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
        float HealthScale,
        float SpeedScale,
        float DamageScale,
        TArray<FBeachSpawnGroupConfig> Groups)
    {
        return FBeachWaveConfig(
            FBeachDateTime::FromSeconds(Interval),
            HealthScale,
            SpeedScale,
            DamageScale,
            MoveTemp(Groups));
    };

    TArray<FBeachWaveConfig> Stage1Ground;
    Stage1Ground.Add(Wave(1.52f, 1.f, 1.f, 1.f, {Group(Soldier, 6)}));
    Stage1Ground.Add(Wave(1.42f, 1.f, 1.f, 1.f, {
        Group(Soldier, 1), Group(Runner, 1), Group(Soldier, 2), Group(Runner, 1), Group(Soldier, 2)
    }));

    TArray<FBeachWaveConfig> Stage2Ground;
    Stage2Ground.Add(Wave(1.39f, 1.f, 1.f, 1.f, {
        Group(Runner, 1), Group(Ant, 1), Group(Soldier, 2), Group(Ant, 1), Group(Soldier, 1), Group(Runner, 1), Group(Ant, 1)
    }));
    Stage2Ground.Add(Wave(1.29f, 1.f, 1.f, 1.f, {
        Group(Soldier, 1), Group(Spider, 1), Group(Ant, 1), Group(Soldier, 1), Group(Runner, 1),
        Group(Ant, 1), Group(Soldier, 1), Group(Spider, 1), Group(Ant, 1)
    }));

    TArray<FBeachWaveConfig> Stage3Ground;
    Stage3Ground.Add(Wave(1.26f, 1.f, 1.f, 1.f, {
        Group(Ant, 1), Group(Soldier, 1), Group(Spider, 1), Group(Ant, 1), Group(Runner, 1),
        Group(Spider, 1), Group(Ant, 1), Group(Soldier, 1), Group(Spider, 1), Group(Ant, 1)
    }));
    Stage3Ground.Add(Wave(1.16f, 1.f, 1.f, 1.f, {
        Group(Runner, 1), Group(Spider, 1), Group(Ant, 1), Group(Soldier, 1), Group(Spider, 1),
        Group(Ant, 1), Group(Runner, 1), Group(Spider, 1), Group(Ant, 1), Group(Soldier, 1), Group(Spider, 1)
    }));
    Stage3Ground.Add(Wave(1.06f, 1.f, 1.f, 1.f, {
        Group(Ant, 1), Group(Runner, 1), Group(Spider, 1), Group(Ant, 1), Group(Soldier, 1), Group(Spider, 1),
        Group(Ant, 1), Group(Runner, 1), Group(Spider, 1), Group(Ant, 1), Group(Soldier, 1), Group(Spider, 1)
    }));

    TArray<FBeachWaveConfig> Stage1Air;
    Stage1Air.Add(Wave(2.15f, 1.f, 1.f, 1.f, {Group(Dragonfly, 6)}));

    TArray<FBeachWaveConfig> Stage2Air;
    Stage2Air.Add(Wave(1.85f, 1.15f, 34.f / 30.f, 17.f / 15.f, {Group(Dragonfly, 6)}));
    Stage2Air.Add(Wave(1.45f, 1.35f, 77.f / 60.f, 19.f / 15.f, {Group(Dragonfly, 8)}));

    TArray<FBeachStageConfig> Stages;
    Stages.Emplace(1, MoveTemp(Stage1Ground), MoveTemp(Stage1Air));
    Stages.Emplace(2, MoveTemp(Stage2Ground), MoveTemp(Stage2Air));
    Stages.Emplace(3, MoveTemp(Stage3Ground), TArray<FBeachWaveConfig>{});

    return MakeUnique<FBeachCampaignConfig>(
        BeachConfigIds::CampaignDefault,
        100.f,
        FBeachDateTime::FromSeconds(3.f),
        FBeachDateTime::FromSeconds(3.5f),
        18.f,
        MoveTemp(Stages));
}
