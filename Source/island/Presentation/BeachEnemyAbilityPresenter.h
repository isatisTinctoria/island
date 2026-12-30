#pragma once

#include "CoreMinimal.h"

class ABeachGameMode;

/** Presentation-only webshot range check, actor spawn and confirm/defer feedback. */
class FBeachEnemyAbilityPresenter final
{
public:
    explicit FBeachEnemyAbilityPresenter(ABeachGameMode* InOwner) : Owner(InOwner) {}
    void HandleWebCastRequested(FGuid EnemyGuid);
private:
    TWeakObjectPtr<ABeachGameMode> Owner;
};
