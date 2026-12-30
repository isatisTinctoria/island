#pragma once

#include "Data/BeachBestiaryData.h"
#include "Resource/BeachTaskStatistics.h"

/** Long-lived listener: the bestiary is one projection of stat events. */
class TBeachBestiaryLogic final
{
public:
    void Bind(TBeachBestiaryData* InData, TBeachTaskStatisticsService* InStats);
    void Unbind();
    void HandleStat(const FBeachStatParameter& Parameter);

private:
    TBeachBestiaryData* Data = nullptr;
    TBeachTaskStatisticsService* Stats = nullptr;
    FDelegateHandle StatHandle;
};
