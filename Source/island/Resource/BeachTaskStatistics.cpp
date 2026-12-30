#include "Resource/BeachTaskStatistics.h"

#include <cmath>

bool TBeachTaskStatisticsService::ReportEnemyKilled(EBeachEnemyKind Kind, double Count)
{
    FBeachStatParameter Parameter;
    Parameter.Type = EBeachTaskType::KillEnemy;
    Parameter.SubType = static_cast<int32>(Kind);
    Parameter.Count = Count;
    return Publish(Parameter);
}

bool TBeachTaskStatisticsService::ReportGainResource(int32 ResourceKey, double Count)
{
    FBeachStatParameter Parameter;
    Parameter.Type = EBeachTaskType::GainResource;
    Parameter.SubType = ResourceKey;
    Parameter.Count = Count;
    return Publish(Parameter);
}

bool TBeachTaskStatisticsService::Publish(const FBeachStatParameter& Parameter)
{
    if (!std::isfinite(Parameter.Count) || Parameter.Count <= 0.0)
    {
        return false;
    }
    OnStatEvent.Broadcast(Parameter);
    return true;
}
