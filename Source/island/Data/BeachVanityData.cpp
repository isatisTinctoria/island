#include "Data/BeachVanityData.h"

bool TBeachVanityData::SetStatus(int32 Key, int32 NewStatus)
{
    if (!BeachResourceKey::IsKnownVanity(Key) || !IsValidStatus(NewStatus))
    {
        return false;
    }
    const int32 OldStatus = GetStatus(Key);
    if (OldStatus == NewStatus)
    {
        return false;
    }
    statuses[Key] = NewStatus;
    OnChangedEvent.Broadcast(Key, OldStatus, NewStatus);
    return true;
}

bool TBeachVanityData::Grant(int32 Key, double Count)
{
    if (!std::isfinite(Count) || Count <= 0.0 || GetStatus(Key) != FBeachVanityStatus::Lock)
    {
        return false;
    }
    return SetStatus(Key, FBeachVanityStatus::Unlock);
}

bool TBeachVanityData::Equip(int32 Key)
{
    const int32 Current = GetStatus(Key);
    if (Current == FBeachVanityStatus::Lock)
    {
        return false;
    }
    // One global vanity slot: any other DressOn returns to Unlock.
    bool bChanged = false;
    for (auto& Pair : statuses)
    {
        if (Pair.first != Key && Pair.second == FBeachVanityStatus::DressOn)
        {
            const int32 Old = Pair.second;
            Pair.second = FBeachVanityStatus::Unlock;
            OnChangedEvent.Broadcast(Pair.first, Old, Pair.second);
            bChanged = true;
        }
    }
    bChanged = SetStatus(Key, FBeachVanityStatus::DressOn) || bChanged;
    if (bChanged)
    {
    }
    return bChanged;
}

bool TBeachVanityData::Unequip(int32 Key)
{
    return GetStatus(Key) == FBeachVanityStatus::DressOn
        && SetStatus(Key, FBeachVanityStatus::Unlock);
}

bool TBeachVanityData::Toggle(int32 Key)
{
    return GetStatus(Key) == FBeachVanityStatus::DressOn ? Unequip(Key) : Equip(Key);
}

void TBeachVanityData::InitializeFromDefaults(const FBeachProfileDefaultsConfig& Defaults)
{
    statuses.clear();
    for (const FBeachInitialVanity& Entry : Defaults.GetInitialVanityStatuses())
    {
        if (BeachResourceKey::IsKnownVanity(Entry.Key) && IsValidStatus(Entry.Status))
        {
            statuses[Entry.Key] = Entry.Status;
        }
    }
    OnChangedEvent.Broadcast(0, 0, 0);
}
