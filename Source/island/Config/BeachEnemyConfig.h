#pragma once

#include "CoreMinimal.h"
#include "Config/BeachConfig.h"
#include "Time/BeachDateTime.h"

/** 一种敌人原型的不可变定义。配置实例只保存玩法数值和对其他配置的引用，绝不保存表现对象、运行时数据或引擎资源。 */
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

    /** 在 C++ 中构建默认敌人配置对象；数值有意与当前玩法表保持一致。 */
    static TArray<TUniquePtr<FBeachEnemyConfig>> CreateDefaultConfigs();
};
