#pragma once

#include "CoreMinimal.h"

#include <type_traits>

/**
 * Non-owning handle issued by TBeachDataHandler.
 *
 * TData is owned by its module handler. This wrapper only pins a temporary
 * shared reference for an immediate read; callers must not retain that strong
 * reference. TBeachDataHandle<const TData> is the presentation-facing form.
 */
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
