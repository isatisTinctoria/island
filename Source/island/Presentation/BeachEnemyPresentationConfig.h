#pragma once

#include "CoreMinimal.h"

/**
 * Presentation-owned enemy collision/contact/webshot flight tuning.
 * Ability cooldown, web debuff timing and combat damage remain logic data.
 */
struct FBeachEnemyPresentationConfig
{
    const float DefenceContactDistance = 285.f;
    const float WebRange = 2100.f;
    const float WebProjectileSpeed = 680.f;
    const float WebProjectileLifetime = 5.f;
    const float WebImpactMargin = 110.f;
};
