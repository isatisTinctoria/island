#pragma once

#include "CoreMinimal.h"

struct FBeachHealthChangedEvent
{
    uint64 RuntimeId = 0;
    FName ConfigId;
    float OldHealth = 0.f;
    float NewHealth = 0.f;
    float MaxHealth = 0.f;
    bool bDead = false;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FOnBeachHealthChanged, const FBeachHealthChangedEvent&);

/**
 * Session-scoped, strongly typed event hub.
 *
 * Data objects publish facts after committing a state change. Higher-level
 * logic events will be added alongside these data events. UI and presentation
 * objects subscribe to this object and never become part of the data layer.
 */
class FBeachEventHub
{
public:
    FOnBeachHealthChanged OnHealthChanged;

    void Reset()
    {
        OnHealthChanged.Clear();
    }
};
