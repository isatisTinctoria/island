#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "BeachLogicCluster.generated.h"

class FBeachEventHub;
class UBeachDataSubsystem;

/**
 * Single orchestration entry for cross-module gameplay logic.
 *
 * Foundation skeleton only: it owns no gameplay rules yet. Combat, campaign,
 * economy, and flow rules will be moved here in later vertical slices while
 * Object and UI classes communicate only through its facade and the event hub.
 */
UCLASS()
class ISLAND_API UBeachLogicCluster : public UObject
{
    GENERATED_BODY()

public:
    void Initialize(UBeachDataSubsystem* InDataSubsystem);
    void Shutdown();

    bool IsInitialized() const
    {
        return bInitialized;
    }

    UBeachDataSubsystem* GetDataSubsystem() const;

    FBeachEventHub* GetEventHub() const
    {
        return EventHub;
    }

private:
    TWeakObjectPtr<UBeachDataSubsystem> DataSubsystem;
    FBeachEventHub* EventHub = nullptr;
    bool bInitialized = false;
};
