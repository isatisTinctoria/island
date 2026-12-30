#include "Data/BeachResourceData.h"

void TBeachResourceData::Change(int32 Key, double NewValue)
{
    const double OldValue = Get(Key);
    if (OldValue == NewValue)
    {
        return;
    }
    values[Key] = NewValue;
    OnChangedEvent.Broadcast(Key, OldValue, NewValue);
}

bool TBeachResourceData::CanSpend(int32 Key, double Count) const
{
    return IsValidCount(Key, Count) && Count > 0.0 && Get(Key) >= Count;
}

bool TBeachResourceData::TryAdd(int32 Key, double Count)
{
    if (!IsValidCount(Key, Count) || Count <= 0.0)
    {
        return false;
    }
    Change(Key, Get(Key) + Count);
    return true;
}

bool TBeachResourceData::TrySpend(int32 Key, double Count)
{
    if (!CanSpend(Key, Count))
    {
        return false;
    }
    Change(Key, Get(Key) - Count);
    return true;
}

bool TBeachResourceData::SetValue(int32 Key, double Count)
{
    if (!IsValidCount(Key, Count))
    {
        return false;
    }
    Change(Key, Count);
    return true;
}

void TBeachResourceData::InitializeFromDefaults(const FBeachProfileDefaultsConfig& Defaults)
{
    values.clear();
    for (const FBeachInitialResource& Entry : Defaults.GetInitialResources())
    {
        if (IsValidCount(Entry.Key, Entry.Count))
        {
            values[Entry.Key] = Entry.Count;
        }
    }
    OnChangedEvent.Broadcast(0, 0.0, 0.0);
}
