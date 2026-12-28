#pragma once

#include "CoreMinimal.h"
#include "Config/BeachConfig.h"
#include "Data/BeachData.h"
#include "Events/BeachEventHub.h"

#include <type_traits>

/**
 * Creates runtime data for one config type and owns its lifecycle policy.
 * It never owns config objects and never takes ownership of runtime data.
 */
template <class TData>
class TBeachDataHandler
{
public:
    using TConfig = typename TData::ConfigType;

    static_assert(std::is_base_of_v<TBeachData<TConfig>, TData>, "TData must derive from TBeachData<TConfig>");

    bool Initialize(const TArray<const TConfig*>& InConfigs, FBeachEventHub* InEvents = nullptr)
    {
        TMap<FName, const TConfig*> Pending;
        Pending.Reserve(InConfigs.Num());

        for (const TConfig* InConfig : InConfigs)
        {
            if (InConfig == nullptr || InConfig->GetConfigId().IsNone() || Pending.Contains(InConfig->GetConfigId()))
            {
                bInitialized = false;
                return false;
            }

            Pending.Add(InConfig->GetConfigId(), InConfig);
        }

        if (Pending.IsEmpty())
        {
            bInitialized = false;
            return false;
        }

        Configs = MoveTemp(Pending);
        EventHub = InEvents;
        NextRuntimeId = 0;
        AssignedGuids.Reset();
        bInitialized = true;
        return true;
    }

    void Deinitialize()
    {
        Configs.Reset();
        AssignedGuids.Reset();
        EventHub = nullptr;
        bInitialized = false;
    }

    bool IsInitialized() const
    {
        return bInitialized;
    }

    int32 NumConfigs() const
    {
        return Configs.Num();
    }

    int32 NumActiveData() const
    {
        return AssignedGuids.Num();
    }

    const TConfig* GetConfig(FName ConfigId) const
    {
        return Configs.FindRef(ConfigId);
    }

    /**
     * Creates and loads data.
     *
     * A valid RequestedGuid restores the stable persistent identity; otherwise
     * a new GUID is assigned. In-memory committed GUIDs must be unique.
     * A null cache or an empty cache follows the config-default path.
     */
    TUniquePtr<TData> CreateData(
        FName ConfigId,
        const FGuid& RequestedGuid = FGuid(),
        const FBeachCacheData* InCacheData = nullptr)
    {
        if (!bInitialized)
        {
            return nullptr;
        }

        const TConfig* FoundConfig = Configs.FindRef(ConfigId);
        if (FoundConfig == nullptr)
        {
            return nullptr;
        }

        const FGuid DataGuid = RequestedGuid.IsValid() ? RequestedGuid : FGuid::NewGuid();
        if (!DataGuid.IsValid() || AssignedGuids.Contains(DataGuid))
        {
            return nullptr;
        }

        TUniquePtr<TData> Data = MakeUnique<TData>();
        Data->config = FoundConfig;
        Data->eventHub = EventHub;
        Data->id = ++NextRuntimeId;
        Data->guid = DataGuid;
        AssignedGuids.Add(DataGuid);

        Data->Initialize();

        const FBeachCacheData EmptyCache;
        Data->ReloadData(InCacheData != nullptr ? *InCacheData : EmptyCache);
        return Data;
    }

    bool ReloadData(TUniquePtr<TData>& Data, const FBeachCacheData& InCacheData)
    {
        if (!Data.IsValid())
        {
            return false;
        }

        Data->ReloadData(InCacheData);
        return true;
    }

    FBeachCacheData ToCacheData(TData& Data)
    {
        return Data.ToCacheData();
    }

    void DestroyData(TUniquePtr<TData>& Data)
    {
        if (!Data.IsValid())
        {
            return;
        }

        const FGuid ReleasedGuid = Data->guid;
        Data->OnDestroy();
        Data.Reset();
        AssignedGuids.Remove(ReleasedGuid);
    }

private:
    TMap<FName, const TConfig*> Configs;
    FBeachEventHub* EventHub = nullptr;
    int32 NextRuntimeId = 0;
    TSet<FGuid> AssignedGuids;
    bool bInitialized = false;
};
