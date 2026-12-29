#pragma once

#include "CoreMinimal.h"
#include "Config/BeachConfig.h"
#include "Time/BeachDateTime.h"

/**
 * Immutable combat tuning for in-level consumables and temporary effects.
 * Shop prices/inventory ownership intentionally remain in the existing systems.
 */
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
