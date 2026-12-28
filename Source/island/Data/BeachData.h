#pragma once

#include "CoreMinimal.h"
#include "Config/BeachConfig.h"
#include "Data/BeachCacheData.h"

#include <type_traits>

template <class TData>
class TBeachDataHandler;

DECLARE_MULTICAST_DELEGATE(FBeachDataDestroyedEvent);

/**
 * Base for pure C++ runtime data bound to one immutable config type.
 *
 * Public lifecycle:
 *   Initialize -> ReloadData -> ToCacheData -> OnDestroy
 *
 * ReloadData is the only public entry that selects between config defaults
 * and saved cache, then runs UpdateValue. The three selection/finalization
 * hooks stay protected so callers cannot run them out of order.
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

    virtual void Initialize()
    {
        cacheData.clear();
    }

    /**
     * Single public load entry for both fresh creation and save restoration.
     * Empty cache reloads config defaults; non-empty cache restores save data.
     */
    void ReloadData(const FBeachCacheData& InData)
    {
        if (InData.isEmpty())
        {
            ReloadDataByConfig();
        }
        else
        {
            ReloadDataByData(InData);
        }

        UpdateValue();
    }

    virtual FBeachCacheData ToCacheData()
    {
        return cacheData;
    }

    virtual void OnDestroy()
    {
        OnDestroyedEvent.Broadcast();
        cacheData.clear();
    }

    int32 GetId() const
    {
        return id;
    }

    const FGuid& GetGuid() const
    {
        return guid;
    }

protected:
    /**
     * Rebuild config-derived runtime fields. Derived overrides call this first.
     */
    virtual void ReloadDataByConfig()
    {
        cacheData.clear();
    }

    /**
     * Restore saved fields. Derived overrides call this first.
     *
     * The base first runs the config hook to establish defaults for fields
     * missing from old or partial saves, then keeps the supplied cache for
     * the derived override to read.
     */
    virtual void ReloadDataByData(const FBeachCacheData& InData)
    {
        ReloadDataByConfig();
        cacheData = InData;
    }

    /**
     * Rebuild only in-memory derived structures after all data is loaded
     * (linked nodes, lookup maps, sorted views). Do not use this hook to clamp
     * ordinary fields or as a per-frame gameplay refresh.
     */
    virtual void UpdateValue()
    {
    }

    int32 id = 0;
    FGuid guid;
    FBeachCacheData cacheData;

public:
    /** Presentation-facing notification; zero parameters, listeners clear their own bindings. */
    mutable FBeachDataDestroyedEvent OnDestroyedEvent;

private:
    template <class TData>
    friend class TBeachDataHandler;
};
