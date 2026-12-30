#pragma once

#include "CoreMinimal.h"

/** 表现层拥有的补给范围技能瞄准、距离与查询参数；伤害、增益时长和经济数值仍属于逻辑配置。 */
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
