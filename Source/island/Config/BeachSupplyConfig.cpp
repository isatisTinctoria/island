#include "Config/BeachSupplyConfig.h"

#include "Config/BeachConfigIds.h"

FBeachSupplyConfig::FBeachSupplyConfig(
    FName InConfigId,
    float InWebDuration,
    float InWebFireIntervalMultiplier,
    float InFrenzyDuration,
    float InFrenzyFireIntervalMultiplier,
    float InFrenzyDamageMultiplier,
    float InWineHeal,
    float InMessageDuration,
    float InFirestormDamage,
    float InBirdStrikeDamage)
    : FBeachConfig(InConfigId)
    , WebDuration(InWebDuration)
    , WebFireIntervalMultiplier(InWebFireIntervalMultiplier)
    , FrenzyDuration(InFrenzyDuration)
    , FrenzyFireIntervalMultiplier(InFrenzyFireIntervalMultiplier)
    , FrenzyDamageMultiplier(InFrenzyDamageMultiplier)
    , WineHeal(InWineHeal)
    , MessageDuration(InMessageDuration)
    , FirestormDamage(InFirestormDamage)
    , BirdStrikeDamage(InBirdStrikeDamage)
{
}

TUniquePtr<FBeachSupplyConfig> FBeachSupplyConfig::CreateDefaultConfig()
{
    return MakeUnique<FBeachSupplyConfig>(
        BeachConfigIds::SupplyBattleBuffs,
        4.f,
        2.4f,
        10.f,
        0.46f,
        1.5f,
        35.f,
        2.6f,
        190.f,
        190.f);
}
