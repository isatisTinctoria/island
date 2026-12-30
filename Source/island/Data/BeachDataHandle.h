#pragma once

#include "CoreMinimal.h"

#include <type_traits>

/** 由 TBeachDataHandler 发放的非拥有句柄。TData 由模块 Handler 拥有；此包装仅临时固定共享引用以便立即读取，调用方不得保留强引用。TBeachDataHandle<const TData> 是面向表现层的形式。 */
template <class TData>
class TBeachDataHandle
{
public:
    TBeachDataHandle() = default;
    TBeachDataHandle(const TWeakPtr<TData>& InWeak) : Weak(InWeak) {}

    template <class TOther, typename = std::enable_if_t<std::is_convertible_v<TOther*, TData*>>>
    TBeachDataHandle(const TBeachDataHandle<TOther>& Other)
        : Weak(Other.GetWeak())
    {
    }

    bool IsValid() const { return Weak.IsValid(); }
    explicit operator bool() const { return Weak.IsValid(); }

    void Reset() { Weak.Reset(); }

    TSharedPtr<TData> Pin() const { return Weak.Pin(); }
    TData* Get() const { return Weak.Pin().Get(); }
    TData* operator->() const { return Weak.Pin().Get(); }
    TWeakPtr<TData> GetWeak() const { return Weak; }
    FGuid GetGuid() const
    {
        const TSharedPtr<TData> Locked = Weak.Pin();
        return Locked.IsValid() ? Locked->GetGuid() : FGuid();
    }

private:
    TWeakPtr<TData> Weak;
};
