#pragma once

#include "CoreMinimal.h"

/**
 * Presentation-owned aim/range/query tuning for supply-triggered area skills.
 * Damage, buff duration and economy values remain in logic configs.
 */
struct FBeachSupplyPresentationConfig
{
    const float FirestormTargetRadius = 780.f;
    const float FirestormAimMinDistance = 300.f;
    const float FirestormAimMaxDistance = 2400.f;
    const float FirestormFallbackAimDistance = 1500.f;
    const float FirestormGroundProbeUp = 1500.f;
    const float FirestormGroundProbeDown = 2000.f;
    const float BirdStrikeSearchRadius = 4500.f;
};
