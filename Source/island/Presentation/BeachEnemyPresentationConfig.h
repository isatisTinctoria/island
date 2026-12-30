#pragma once

#include "CoreMinimal.h"

/** 表现层拥有的敌人碰撞、接触和蛛网弹飞行参数；技能冷却、蛛网减益时长和战斗伤害仍属于逻辑数据。 */
struct FBeachEnemyPresentationConfig
{
    const float DefenceContactDistance = 285.f;
    const float WebRange = 2100.f;
    const float WebProjectileSpeed = 680.f;
    const float WebProjectileLifetime = 5.f;
    const float WebImpactMargin = 110.f;
};
