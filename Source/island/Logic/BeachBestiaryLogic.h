#pragma once

#include "Data/BeachBestiaryData.h"
#include "Resource/BeachTaskStatistics.h"

/** 长期存活的监听者：图鉴是统计事件的一种投影。 */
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
