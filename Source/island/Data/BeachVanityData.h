#pragma once

#include "Config/BeachProfileDefaultsConfig.h"
#include "Config/BeachVanityConfig.h"
#include "Data/BeachData.h"
#include "Resource/BeachResourceKeys.h"

#include <unordered_map>

DECLARE_MULTICAST_DELEGATE_ThreeParams(FBeachVanityChangedEvent, int32, int32, int32);

struct FBeachVanityStatus
{
    inline static constexpr int32 Lock = 0;
    inline static constexpr int32 Unlock = 1;
    inline static constexpr int32 DressOn = 2;
};

/** Long-lived one-slot vanity state machine. */
class TBeachVanityData final : public TBeachData<FBeachVanityConfig>
{
    using Base = TBeachData<FBeachVanityConfig>;

public:
    int32 GetStatus(int32 Key) const
    {
        const auto It = statuses.find(Key);
        return It == statuses.end() ? FBeachVanityStatus::Lock : It->second;
    }
    const std::unordered_map<int32, int32>& GetStatuses() const { return statuses; }

    bool Grant(int32 Key, double Count);
    bool Equip(int32 Key);
    bool Unequip(int32 Key);
    bool Toggle(int32 Key);
    void InitializeFromDefaults(const FBeachProfileDefaultsConfig& Defaults);

    void Initialize() override { Base::Initialize(); }

    FBeachCacheData ToCacheData() override
    {
        cacheData.clear();
        FBeachCacheMap Map;
        for (const auto& Pair : statuses)
        {
            Map.emplace(std::to_string(Pair.first), FBeachCacheValue(static_cast<int32>(Pair.second)));
        }
        cacheData.setMap("statuses", MoveTemp(Map));
        return Base::ToCacheData();
    }

    void OnDestroy() override
    {
        statuses.clear();
        OnChangedEvent.Broadcast(0, 0, 0);
        Base::OnDestroy();
    }

protected:
    void ReloadDataByConfig() override
    {
        Base::ReloadDataByConfig();
        statuses.clear();
    }

    void ReloadDataByData(const FBeachCacheData& InData) override
    {
        Base::ReloadDataByData(InData);
        statuses.clear();
        FBeachCacheMap Map;
        if (InData.tryGetMap("statuses", Map))
        {
            for (const auto& Pair : Map)
            {
                if (const int32* Value = std::get_if<int32>(&Pair.second.Value))
                {
                    try
                    {
                        const int32 Key = std::stoi(Pair.first);
                        if (BeachResourceKey::IsKnownVanity(Key) && IsValidStatus(*Value))
                        {
                            statuses[Key] = *Value;
                        }
                    }
                    catch (...)
                    {
                    }
                }
            }
        }
    }

    void UpdateValue() override {}

private:
    static bool IsValidStatus(int32 Status)
    {
        return Status == FBeachVanityStatus::Lock
            || Status == FBeachVanityStatus::Unlock
            || Status == FBeachVanityStatus::DressOn;
    }
    bool SetStatus(int32 Key, int32 NewStatus);

    std::unordered_map<int32, int32> statuses;

public:
    mutable FBeachVanityChangedEvent OnChangedEvent;
};
