#pragma once

#include "CoreMinimal.h"
#include "Config/BeachConfig.h"
#include "Data/BeachData.h"
#include "Data/BeachDataHandle.h"

#include <type_traits>

/** 一个模块运行时数据的唯一强拥有者。CreateData 分配并初始化对象，只返回弱句柄，调用方绝不获得所有权。DestroyData 是唯一正常释放路径：持有临时强引用时发布 OnDestroy 事件，随后释放引用及 GUID 注册项。 */
template <class TData>
class TBeachDataHandler
{
public:
    using TConfig = typename TData::ConfigType;

    static_assert(std::is_base_of_v<TBeachData<TConfig>, TData>, "TData must derive from TBeachData<TConfig>");

    bool Initialize(const TArray<const TConfig*>& InConfigs)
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
        NextRuntimeId = 0;
        bInitialized = true;
        return true;
    }

    /** Deinitialize 会拒绝丢弃仍活动的数据；所属逻辑层必须先销毁数据，避免丢失 OnDestroy 事件和 GUID 清理。 */
    bool Deinitialize()
    {
        if (OwnedData.Num() != 0)
        {
            return false;
        }

        Configs.Reset();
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

    /** 创建并加载数据，只由此 Handler 拥有。 */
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

    /** 可变访问仅供所属逻辑层使用；表现层只接收 TWeakPtr<const TData>，必须通过逻辑命令修改。 */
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

        // 先移除注册项，以便拒绝来自
        // 监听者的重入调用会被拒绝。本地强引用保证
        // 对象和弱句柄在 OnDestroy 返回前保持有效。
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
    int32 NextRuntimeId = 0;
    bool bInitialized = false;
};
