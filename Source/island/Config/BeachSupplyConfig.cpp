#include "Config/BeachSupplyConfig.h"

#include "Config/BeachConfigIds.h"

FBeachSupplyConfig::FBeachSupplyConfig(
    FName InConfigId,
    FBeachDateTime InWebDuration,
    float InWebFireIntervalMultiplier,
    FBeachDateTime InFrenzyDuration,
    float InFrenzyFireIntervalMultiplier,
    float InFrenzyDamageMultiplier,
    float InWineHeal,
    FBeachDateTime InMessageDuration,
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
        FBeachDateTime::FromSeconds(4.f),
        2.4f,
        FBeachDateTime::FromSeconds(10.f),
        0.46f,
        1.5f,
        35.f,
        FBeachDateTime::FromSeconds(2.6f),
        190.f,
        190.f);
}
