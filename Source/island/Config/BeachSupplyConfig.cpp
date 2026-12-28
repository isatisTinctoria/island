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
    float InFirestormTargetRadius,
    float InFirestormAimMinDistance,
    float InFirestormAimMaxDistance,
    float InFirestormFallbackAimDistance,
    float InFirestormGroundProbeUp,
    float InFirestormGroundProbeDown,
    float InBirdStrikeDamage,
    float InBirdStrikeSearchRadius)
    : FBeachConfig(InConfigId)
    , WebDuration(InWebDuration)
    , WebFireIntervalMultiplier(InWebFireIntervalMultiplier)
    , FrenzyDuration(InFrenzyDuration)
    , FrenzyFireIntervalMultiplier(InFrenzyFireIntervalMultiplier)
    , FrenzyDamageMultiplier(InFrenzyDamageMultiplier)
    , WineHeal(InWineHeal)
    , MessageDuration(InMessageDuration)
    , FirestormDamage(InFirestormDamage)
    , FirestormTargetRadius(InFirestormTargetRadius)
    , FirestormAimMinDistance(InFirestormAimMinDistance)
    , FirestormAimMaxDistance(InFirestormAimMaxDistance)
    , FirestormFallbackAimDistance(InFirestormFallbackAimDistance)
    , FirestormGroundProbeUp(InFirestormGroundProbeUp)
    , FirestormGroundProbeDown(InFirestormGroundProbeDown)
    , BirdStrikeDamage(InBirdStrikeDamage)
    , BirdStrikeSearchRadius(InBirdStrikeSearchRadius)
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
        780.f,
        300.f,
        2400.f,
        1500.f,
        1500.f,
        2000.f,
        190.f,
        4500.f);
}
