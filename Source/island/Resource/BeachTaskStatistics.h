#pragma once

#include "CoreMinimal.h"
#include "BeachCampaign.h"

enum class EBeachTaskType : uint8
{
    KillEnemy = 1,
    GainResource = 2,
    UseSupply = 3,
    ClearStage = 4
};

/** 唯一转发参数。Count 是正增量，不是累计总量。 */
struct FBeachStatParameter
{
    EBeachTaskType Type = EBeachTaskType::KillEnemy;
    int32 SubType = 0;
    double Count = 0.0;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FBeachStatEvent, const FBeachStatParameter&);

/** 无状态中转，不计数、不持久化、不解释任务条件；每个消费者拥有自己的投影并决定如何处理参数。 */
class TBeachTaskStatisticsService final
{
public:
    bool ReportEnemyKilled(EBeachEnemyKind Kind, double Count = 1.0);
    bool ReportGainResource(int32 ResourceKey, double Count);
    bool Publish(const FBeachStatParameter& Parameter);

    mutable FBeachStatEvent OnStatEvent;
};
