#pragma once

#include "CoreMinimal.h"
#include "Config/BeachConfig.h"
#include "Time/BeachDateTime.h"

/** 关卡内消耗品和临时效果的不可变战斗参数。价格与库存归属由商店/资源系统管理。 */
class FBeachSupplyConfig : public FBeachConfig
{
public:
    FBeachSupplyConfig(
        FName InConfigId,
        FBeachDateTime InWebDuration,
        float InWebFireIntervalMultiplier,
        FBeachDateTime InFrenzyDuration,
        float InFrenzyFireIntervalMultiplier,
        float InFrenzyDamageMultiplier,
        float InWineHeal,
        FBeachDateTime InMessageDuration,
        float InFirestormDamage,
        float InBirdStrikeDamage);

    const FBeachDateTime WebDuration;
    const float WebFireIntervalMultiplier;
    const FBeachDateTime FrenzyDuration;
    const float FrenzyFireIntervalMultiplier;
    const float FrenzyDamageMultiplier;
    const float WineHeal;
    const FBeachDateTime MessageDuration;
    const float FirestormDamage;
    const float BirdStrikeDamage;

    static TUniquePtr<FBeachSupplyConfig> CreateDefaultConfig();
};
