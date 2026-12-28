#include "Config/BeachEnemyConfig.h"

FBeachEnemyConfig::FBeachEnemyConfig(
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
    float InWebImpactMargin)
    : FBeachConfig(InConfigId)
    , DisplayName(MoveTemp(InDisplayName))
    , Description(MoveTemp(InDescription))
    , IconName(MoveTemp(InIconName))
    , MaxHealth(InMaxHealth)
    , MoveSpeed(InMoveSpeed)
    , ContactDamage(InContactDamage)
    , GoldReward(InGoldReward)
    , DefenceContactDistance(InDefenceContactDistance)
    , WebInitialDelay(InWebInitialDelay)
    , WebInterval(InWebInterval)
    , WebRange(InWebRange)
    , WebProjectileSpeed(InWebProjectileSpeed)
    , WebProjectileLifetime(InWebProjectileLifetime)
    , WebImpactMargin(InWebImpactMargin)
{
}

TArray<TUniquePtr<FBeachEnemyConfig>> FBeachEnemyConfig::CreateDefaultConfigs()
{
    TArray<TUniquePtr<FBeachEnemyConfig>> Result;
    Result.Reserve(5);

    Result.Add(MakeUnique<FBeachEnemyConfig>(
        FName(TEXT("Enemy.Soldier")),
        FString(TEXT("普通士兵")),
        FString(TEXT("基础步兵，沿地面接近防线。")),
        FString(TEXT("T_EnemySoldier")),
        68.f,
        215.f,
        10.f,
        8,
        285.f,
        0.f,
        0.f,
        0.f,
        0.f,
        0.f,
        0.f));

    Result.Add(MakeUnique<FBeachEnemyConfig>(
        FName(TEXT("Enemy.Runner")),
        FString(TEXT("疾跑士兵")),
        FString(TEXT("机动步兵，移动速度更快，须优先击杀。")),
        FString(TEXT("T_EnemyRunner")),
        75.f,
        420.f,
        12.f,
        12,
        285.f,
        0.f,
        0.f,
        0.f,
        0.f,
        0.f,
        0.f));

    Result.Add(MakeUnique<FBeachEnemyConfig>(
        FName(TEXT("Enemy.Ant")),
        FString(TEXT("蚂蚁骑兵")),
        FString(TEXT("骑乘巨蚁，生命值较高，冲撞伤害较大。")),
        FString(TEXT("T_EnemyAnt")),
        125.f,
        300.f,
        16.f,
        18,
        285.f,
        0.f,
        0.f,
        0.f,
        0.f,
        0.f,
        0.f));

    Result.Add(MakeUnique<FBeachEnemyConfig>(
        FName(TEXT("Enemy.Spider")),
        FString(TEXT("蜘蛛骑兵")),
        FString(TEXT("每隔约 3.5 秒发射蛛网，命中后使炮台射速降低 4 秒。")),
        FString(TEXT("T_EnemySpider")),
        145.f,
        250.f,
        17.f,
        25,
        285.f,
        2.7f,
        3.5f,
        2100.f,
        680.f,
        5.f,
        110.f));

    Result.Add(MakeUnique<FBeachEnemyConfig>(
        FName(TEXT("Enemy.Dragonfly")),
        FString(TEXT("蜻蜓骑兵")),
        FString(TEXT("从空中接近飞艇，后段空战生命、速度和冲撞伤害提高，可用飞鸟击落。")),
        FString(TEXT("T_EnemyDragonfly")),
        100.f,
        300.f,
        15.f,
        22,
        285.f,
        0.f,
        0.f,
        0.f,
        0.f,
        0.f,
        0.f));

    return Result;
}
