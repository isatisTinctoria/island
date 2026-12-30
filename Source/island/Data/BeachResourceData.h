#pragma once

#include "Config/BeachProfileDefaultsConfig.h"
#include "Config/BeachResourceConfig.h"
#include "Data/BeachData.h"
#include "Resource/BeachResourceKeys.h"

#include <unordered_map>

DECLARE_MULTICAST_DELEGATE_ThreeParams(FBeachResourceChangedEvent, int32, double, double);

/** Long-lived numeric player resource table. */
class TBeachResourceData final : public TBeachData<FBeachResourceConfig>
{
    using Base = TBeachData<FBeachResourceConfig>;

public:
    double Get(int32 Key) const
    {
        const auto It = values.find(Key);
        return It == values.end() ? 0.0 : It->second;
    }
    bool Has(int32 Key) const { return values.find(Key) != values.end(); }
    const std::unordered_map<int32, double>& GetValues() const { return values; }

    bool CanSpend(int32 Key, double Count) const;
    bool TryAdd(int32 Key, double Count);
    bool TrySpend(int32 Key, double Count);
    bool SetValue(int32 Key, double Count);
    void InitializeFromDefaults(const FBeachProfileDefaultsConfig& Defaults);

    void Initialize() override { Base::Initialize(); }

    FBeachCacheData ToCacheData() override
    {
        cacheData.clear();
        FBeachCacheMap Map;
        for (const auto& Pair : values)
        {
            Map.emplace(std::to_string(Pair.first), FBeachCacheValue(Pair.second));
        }
        cacheData.setMap("values", MoveTemp(Map));
        return Base::ToCacheData();
    }

    void OnDestroy() override
    {
        values.clear();
        OnChangedEvent.Broadcast(0, 0.0, 0.0);
        Base::OnDestroy();
    }

protected:
    void ReloadDataByConfig() override
    {
        Base::ReloadDataByConfig();
        values.clear();
    }

    void ReloadDataByData(const FBeachCacheData& InData) override
    {
        Base::ReloadDataByData(InData);
        values.clear();
        FBeachCacheMap Map;
        if (InData.tryGetMap("values", Map))
        {
            for (const auto& Pair : Map)
            {
                if (const double* Value = std::get_if<double>(&Pair.second.Value))
                {
                    try
                    {
                        const int32 Key = std::stoi(Pair.first);
                        if (BeachResourceKey::IsKnownNumeric(Key) && IsValidCount(Key, *Value))
                        {
                            values[Key] = *Value;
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
    static bool IsValidCount(int32 Key, double Count)
    {
        return BeachResourceKey::IsKnownNumeric(Key)
            && std::isfinite(Count) && Count >= 0.0
            && FMath::IsNearlyEqual(Count, FMath::RoundToDouble(Count), 1.e-9);
    }
    void Change(int32 Key, double NewValue);

    std::unordered_map<int32, double> values;

public:
    mutable FBeachResourceChangedEvent OnChangedEvent;
};
