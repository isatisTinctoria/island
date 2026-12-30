#include "Logic/BeachBestiaryLogic.h"

void TBeachBestiaryLogic::Bind(TBeachBestiaryData* InData, TBeachTaskStatisticsService* InStats)
{
    Unbind();
    Data = InData;
    Stats = InStats;
    if (Stats)
    {
        StatHandle = Stats->OnStatEvent.AddRaw(this, &TBeachBestiaryLogic::HandleStat);
    }
}

void TBeachBestiaryLogic::Unbind()
{
    if (Stats && StatHandle.IsValid())
    {
        Stats->OnStatEvent.Remove(StatHandle);
    }
    StatHandle.Reset();
    Data = nullptr;
    Stats = nullptr;
}

void TBeachBestiaryLogic::HandleStat(const FBeachStatParameter& Parameter)
{
    if (!Data || Parameter.Type != EBeachTaskType::KillEnemy)
    {
        return;
    }
    Data->AddKillCount(Parameter.SubType, Parameter.Count);
}
