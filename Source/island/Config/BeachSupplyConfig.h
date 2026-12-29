#pragma once

#include "CoreMinimal.h"
#include "Config/BeachConfig.h"

/**
 * Immutable combat tuning for in-level consumables and temporary effects.
 * Shop prices/inventory ownership intentionally remain in the existing systems.
 */
class FBeachSupplyConfig : public FBeachConfig
{
public:
    FBeachSupplyConfig(
        FName InConfigId,
        float InWebDuration,
        float InWebFireIntervalMultiplier,
        float InFrenzyDuration,
        float InFrenzyFireIntervalMultiplier,
        float InFrenzyDamageMultiplier,
        float InWineHeal,
        float InMessageDuration,
        float InFirestormDamage,
        float InBirdStrikeDamage);

    const float WebDuration;
    const float WebFireIntervalMultiplier;
    const float FrenzyDuration;
    const float FrenzyFireIntervalMultiplier;
    const float FrenzyDamageMultiplier;
    const float WineHeal;
    const float MessageDuration;
    const float FirestormDamage;
    const float BirdStrikeDamage;

    static TUniquePtr<FBeachSupplyConfig> CreateDefaultConfig();
};
