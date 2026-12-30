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

/** The single forwarded parameter. Count is a positive increment, never a total. */
struct FBeachStatParameter
{
    EBeachTaskType Type = EBeachTaskType::KillEnemy;
    int32 SubType = 0;
    double Count = 0.0;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FBeachStatEvent, const FBeachStatParameter&);

/**
 * Stateless relay. It does not count, persist or interpret task conditions.
 * Every consumer owns its projection and chooses what to do with the parameter.
 */
class TBeachTaskStatisticsService final
{
public:
    bool ReportEnemyKilled(EBeachEnemyKind Kind, double Count = 1.0);
    bool ReportGainResource(int32 ResourceKey, double Count);
    bool Publish(const FBeachStatParameter& Parameter);

    mutable FBeachStatEvent OnStatEvent;
};
