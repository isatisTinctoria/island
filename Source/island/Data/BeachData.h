#pragma once

#include "CoreMinimal.h"
#include "Config/BeachConfig.h"
#include "Data/BeachCacheData.h"

#include <type_traits>

template <class TData>
class TBeachDataHandler;

DECLARE_MULTICAST_DELEGATE(FBeachDataDestroyedEvent);

/** 绑定到一种不可变配置类型的纯 C++ 运行时数据基类。公开生命周期为 Initialize -> ReloadData -> ToCacheData -> OnDestroy；ReloadData 是唯一在配置默认值与存档缓存之间选择的公开入口，随后执行 UpdateValue。三个选择/收尾钩子保持 protected，调用方无法乱序执行。 */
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

    /** 已绑定配置的强类型只读视图。配置实例在整个 GameInstance 生命周期存在且不会被重新赋值。 */
    const TConfig* config = nullptr;

    virtual void Initialize()
    {
        cacheData.clear();
    }

    /** 新建与恢复存档共用的唯一公开加载入口。空缓存恢复配置默认值，非空缓存恢复存档数据。 */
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
    /** 重建由配置派生的运行时字段；派生类重写应先调用基类实现。 */
    virtual void ReloadDataByConfig()
    {
        cacheData.clear();
    }

    /** 恢复存档字段，派生类重写应先调用基类实现。基类先运行配置钩子为旧存档或部分存档缺失字段建立默认值，再保留传入缓存供派生类读取。 */
    virtual void ReloadDataByData(const FBeachCacheData& InData)
    {
        ReloadDataByConfig();
        cacheData = InData;
    }

    /** 全部数据加载后仅重建内存派生结构（链接节点、查找表、排序视图）。不要用此钩子裁剪普通字段，也不要将其作为逐帧玩法刷新。 */
    virtual void UpdateValue()
    {
    }

    int32 id = 0;
    FGuid guid;
    FBeachCacheData cacheData;

public:
    /** 面向表现层的销毁通知；无参数，监听者据此清理自己的绑定。 */
    mutable FBeachDataDestroyedEvent OnDestroyedEvent;

private:
    template <class TData>
    friend class TBeachDataHandler;
};
