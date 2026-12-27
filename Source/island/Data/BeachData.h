#pragma once

#include "CoreMinimal.h"
#include "Config/BeachConfig.h"
#include "Data/BeachSaveData.h"

#include <type_traits>

class FBeachEventHub;
template <class TData>
class TBeachDataHandler;

/**
 * Base for pure C++ runtime data bound to one immutable config type.
 *
 * The five virtual functions below are the fixed data lifecycle:
 *   Initialize -> ReloadDataByConfig -> [ReloadDataByData] -> UpdateValue
 * and OnDestroy when the handler releases the instance.
 */
template <class TConfig>
class TBeachData
{
    static_assert(std::is_base_of_v<FBeachConfig, TConfig>, "TConfig must derive from FBeachConfig");

public:
    using ConfigType = TConfig;

    TBeachData() = default;
    virtual ~TBeachData() = default;

    TBeachData(const TBeachData&) = delete;
    TBeachData& operator=(const TBeachData&) = delete;

    /**
     * Strongly typed read-only view of the bound config.
     * Config instances live for the entire game instance and are never reassigned.
     */
    const TConfig* config = nullptr;

    virtual void Initialize() = 0;
    virtual void ReloadDataByConfig() = 0;
    virtual void ReloadDataByData() = 0;
    virtual void UpdateValue() = 0;
    virtual void OnDestroy() = 0;

    uint64 GetRuntimeId() const
    {
        return RuntimeId;
    }

protected:
    FBeachEventHub* eventHub = nullptr;
    const FBeachSaveData* saveData = nullptr;
    uint64 RuntimeId = 0;

private:
    template <class TData>
    friend class TBeachDataHandler;
};
