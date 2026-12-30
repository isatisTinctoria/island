#pragma once

#include "CoreMinimal.h"
#include "BeachCampaign.h"

class ABeachGameMode;

/** 范围补给专用的表现层目标筛选、特效和鸟群生成。 */
class FBeachAreaSkillPresenter final
{
public:
    explicit FBeachAreaSkillPresenter(ABeachGameMode* InOwner) : Owner(InOwner) {}
    void HandleAreaSkill(EBeachSupply Supply);
private:
    TWeakObjectPtr<ABeachGameMode> Owner;
};
