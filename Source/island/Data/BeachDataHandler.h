#pragma once

#include "CoreMinimal.h"
#include "Config/BeachConfig.h"
#include "Data/BeachData.h"
#include "Events/BeachEventHub.h"

#include <type_traits>

/**
 * Creates runtime data for one config type and owns its initialization policy.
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
        bInitialized = true;
        return true;
    }

    void Deinitialize()
    {
        Configs.Reset();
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

    const TConfig* GetConfig(FName ConfigId) const
    {
        return Configs.FindRef(ConfigId);
    }

    TUniquePtr<TData> CreateData(FName ConfigId, const FBeachSaveData* InSaveData = nullptr)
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

        TUniquePtr<TData> Data = MakeUnique<TData>();
        Data->config = FoundConfig;
        Data->eventHub = EventHub;
        Data->saveData = InSaveData;
        Data->RuntimeId = ++NextRuntimeId;

        Data->Initialize();
        Data->ReloadDataByConfig();
        if (InSaveData != nullptr)
        {
            Data->ReloadDataByData();
        }
        Data->UpdateValue();

        return Data;
    }

    bool ReloadData(TUniquePtr<TData>& Data, const FBeachSaveData* InSaveData = nullptr)
    {
        if (!Data.IsValid())
        {
            return false;
        }

        Data->saveData = InSaveData;
        Data->ReloadDataByConfig();
        if (InSaveData != nullptr)
        {
            Data->ReloadDataByData();
        }
        Data->UpdateValue();
        return true;
    }

    void DestroyData(TUniquePtr<TData>& Data)
    {
        if (!Data.IsValid())
        {
            return;
        }

        Data->OnDestroy();
        Data.Reset();
    }

private:
    TMap<FName, const TConfig*> Configs;
    FBeachEventHub* EventHub = nullptr;
    uint64 NextRuntimeId = 0;
    bool bInitialized = false;
};
