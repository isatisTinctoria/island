#include "Data/BeachBestiaryData.h"

#include <cmath>

const FBeachBestiaryEntryData* TBeachBestiaryData::FindByKind(int32 EnemyKind) const
{
    for (const FBeachBestiaryEntryData& Entry : entries)
    {
        if (Entry.EnemyKind == EnemyKind)
        {
            return &Entry;
        }
    }
    return nullptr;
}

bool TBeachBestiaryData::AddKillCount(int32 EnemyKind, double Count)
{
    if (!std::isfinite(Count) || Count <= 0.0 || !FMath::IsNearlyEqual(Count, FMath::RoundToDouble(Count), 1.e-9))
    {
        return false;
    }
    for (FBeachBestiaryEntryData& Entry : entries)
    {
        if (Entry.EnemyKind == EnemyKind)
        {
            Entry.KillCount += static_cast<int64>(FMath::RoundToDouble(Count));
            Entry.bUnlocked = Entry.KillCount > 0;
            OnChangedEvent.Broadcast();
            return true;
        }
    }
    return false;
}
