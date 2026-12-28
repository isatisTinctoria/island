#pragma once

#include "CoreMinimal.h"
#include "Config/BeachConfig.h"
#include "Data/BeachData.h"
#include "Data/BeachDataHandle.h"
#include "Events/BeachEventHub.h"

#include <type_traits>

/**
 * Sole strong owner of one module's runtime data.
 *
 * CreateData allocates the object, initializes it and returns only a weak
 * handle. Callers never receive ownership. DestroyData is the only normal
 * release path: it publishes OnDestroy events while a temporary strong
 * reference is held, then releases that reference and the GUID registry entry.
 */
template <class TData>
class TBeachDataHandler
{
public:
    using TConfig = typename TData::ConfigType;

    static_assert(std::is_base_of_v<TBeachData<TConfig>, TData>, "TData must derive from TBeachData<TConfig>");

    bool Initialize(const TArray<const TConfig*>& InConfigs, FBeachEventHub* InEvents = nullptr)
    {
        if (OwnedData.Num() != 0)
        {
            return false;
        }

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
        bInitialized = true;
        return true;
    }

    /**
     * Deinitialize refuses to discard active data. The owning logic layer must
     * destroy its data first so OnDestroy events and GUID cleanup cannot be lost.
     */
    bool Deinitialize()
    {
        if (OwnedData.Num() != 0)
        {
            return false;
        }

        Configs.Reset();
        EventHub = nullptr;
        bInitialized = false;
        return true;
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
        return OwnedData.Num();
    }

    const TConfig* GetConfig(FName ConfigId) const
    {
        return Configs.FindRef(ConfigId);
    }

    TArray<FGuid> GetActiveGuids() const
    {
        TArray<FGuid> Result;
        OwnedData.GetKeys(Result);
        return Result;
    }

    /**
     * Creates and loads data, owned exclusively by this handler.
     */
    TBeachDataHandle<TData> CreateData(
        FName ConfigId,
        const FGuid& RequestedGuid = FGuid(),
        const FBeachCacheData* InCacheData = nullptr)
    {
        if (!bInitialized)
        {
            return {};
        }

        const TConfig* FoundConfig = Configs.FindRef(ConfigId);
        if (FoundConfig == nullptr)
        {
            return {};
        }

        const FGuid DataGuid = RequestedGuid.IsValid() ? RequestedGuid : FGuid::NewGuid();
        if (!DataGuid.IsValid() || OwnedData.Contains(DataGuid))
        {
            return {};
        }

        TSharedPtr<TData> Data = MakeShared<TData>();
        Data->config = FoundConfig;
        Data->eventHub = EventHub;
        Data->id = ++NextRuntimeId;
        Data->guid = DataGuid;

        Data->Initialize();

        const FBeachCacheData EmptyCache;
        Data->ReloadData(InCacheData != nullptr ? *InCacheData : EmptyCache);
        OwnedData.Add(DataGuid, Data);
        return TBeachDataHandle<TData>(TWeakPtr<TData>(Data));
    }

    TSharedPtr<const TData> FindData(const FGuid& DataGuid) const
    {
        const TSharedPtr<TData> Found = OwnedData.FindRef(DataGuid);
        return Found;
    }

    /**
     * Mutable access is for the owning logic layer. Presentation receives only
     * TWeakPtr<const TData> and must mutate through logic commands.
     */
    TSharedPtr<TData> FindMutableData(const FGuid& DataGuid)
    {
        return OwnedData.FindRef(DataGuid);
    }

    bool ReloadData(const TBeachDataHandle<TData>& Data, const FBeachCacheData& InCacheData)
    {
        const TSharedPtr<TData> Locked = Data.Pin();
        if (!Locked.IsValid() || !OwnedData.Contains(Locked->GetGuid()))
        {
            return false;
        }

        Locked->ReloadData(InCacheData);
        return true;
    }

    FBeachCacheData ToCacheData(const TBeachDataHandle<TData>& Data) const
    {
        const TSharedPtr<const TData> Locked = Data.Pin();
        return Locked.IsValid() ? Locked->ToCacheData() : FBeachCacheData();
    }

    bool DestroyData(const TBeachDataHandle<TData>& Data)
    {
        const TSharedPtr<TData> Locked = Data.Pin();
        return Locked.IsValid() && DestroyData(Locked->GetGuid());
    }

    bool DestroyData(const FGuid& DataGuid)
    {
        TSharedPtr<TData> StrongData;
        if (!OwnedData.RemoveAndCopyValue(DataGuid, StrongData) || !StrongData.IsValid())
        {
            return false;
        }

        // Remove the registry entry first so a re-entrant DestroyData call from
        // an OnDestroy listener is rejected. The local strong reference keeps
        // the object and weak handles valid until OnDestroy returns.
        StrongData->OnDestroy();
        StrongData.Reset();
        return true;
    }

    int32 DestroyAllData()
    {
        const TArray<FGuid> Guids = GetActiveGuids();
        int32 Count = 0;
        for (const FGuid& Guid : Guids)
        {
            Count += DestroyData(Guid) ? 1 : 0;
        }
        return Count;
    }

private:
    TMap<FName, const TConfig*> Configs;
    TMap<FGuid, TSharedPtr<TData>> OwnedData;
    FBeachEventHub* EventHub = nullptr;
    int32 NextRuntimeId = 0;
    bool bInitialized = false;
};
