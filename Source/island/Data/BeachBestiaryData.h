#pragma once

#include "Config/BeachBestiaryConfig.h"
#include "Data/BeachData.h"

#include <unordered_map>
#include <vector>

DECLARE_MULTICAST_DELEGATE(FBeachBestiaryChangedEvent);

struct FBeachBestiaryEntryData
{
    int32 EnemyKind = 0;
    int32 SortOrder = 0;
    FString Name;
    FString Description;
    FString IconName;
    int64 KillCount = 0;
    bool bUnlocked = false;
};

/** Long-lived bestiary projection; owns its own persisted kill counts. */
class TBeachBestiaryData final : public TBeachData<FBeachBestiaryConfig>
{
    using Base = TBeachData<FBeachBestiaryConfig>;

public:
    const std::vector<FBeachBestiaryEntryData>& GetEntries() const { return entries; }
    const FBeachBestiaryEntryData* FindByKind(int32 EnemyKind) const;
    bool AddKillCount(int32 EnemyKind, double Count);

    void Initialize() override { Base::Initialize(); }
    FBeachCacheData ToCacheData() override
    {
        cacheData.clear();
        FBeachCacheMap Map;
        for (const FBeachBestiaryEntryData& Entry : entries)
        {
            if (Entry.KillCount > 0)
            {
                Map.emplace(std::to_string(Entry.EnemyKind), FBeachCacheValue(Entry.KillCount));
            }
        }
        cacheData.setMap("kills", MoveTemp(Map));
        return Base::ToCacheData();
    }
    void OnDestroy() override
    {
        entries.clear();
        Base::OnDestroy();
    }

protected:
    void ReloadDataByConfig() override
    {
        Base::ReloadDataByConfig();
        entries.clear();
        if (config)
        {
            for (const FBeachBestiaryEntryConfig& Source : config->GetEntries())
            {
                FBeachBestiaryEntryData Entry;
                Entry.EnemyKind = Source.EnemyKind;
                Entry.SortOrder = Source.SortOrder;
                Entry.Name = Source.Name;
                Entry.Description = Source.Description;
                Entry.IconName = Source.IconName;
                entries.push_back(MoveTemp(Entry));
            }
        }
    }
    void ReloadDataByData(const FBeachCacheData& InData) override
    {
        Base::ReloadDataByData(InData);
        FBeachCacheMap Map;
        if (!InData.tryGetMap("kills", Map))
        {
            return;
        }
        for (const auto& Pair : Map)
        {
            const int64* Count = std::get_if<int64>(&Pair.second.Value);
            if (!Count)
            {
                continue;
            }
            try
            {
                const int32 Kind = std::stoi(Pair.first);
                for (FBeachBestiaryEntryData& Entry : entries)
                {
                    if (Entry.EnemyKind == Kind && *Count > 0)
                    {
                        Entry.KillCount = *Count;
                        Entry.bUnlocked = true;
                        break;
                    }
                }
            }
            catch (...)
            {
            }
        }
    }
    void UpdateValue() override {}

private:
    std::vector<FBeachBestiaryEntryData> entries;

public:
    mutable FBeachBestiaryChangedEvent OnChangedEvent;
};
