#pragma once

#include "CoreMinimal.h"
#include "BeachCampaign.h"

class ABeachGameMode;

/** Presentation-only targeting, VFX and bird spawning for area supplies. */
class FBeachAreaSkillPresenter final
{
public:
    explicit FBeachAreaSkillPresenter(ABeachGameMode* InOwner) : Owner(InOwner) {}
    void HandleAreaSkill(EBeachSupply Supply);
private:
    TWeakObjectPtr<ABeachGameMode> Owner;
};
