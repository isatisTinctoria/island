#pragma once

#include "CoreMinimal.h"

class ABeachGameMode;

/** 蛛网弹专用的表现层射程检查、Actor 生成与确认/延迟反馈。 */
class FBeachEnemyAbilityPresenter final
{
public:
    explicit FBeachEnemyAbilityPresenter(ABeachGameMode* InOwner) : Owner(InOwner) {}
    void HandleWebCastRequested(FGuid EnemyGuid);
private:
    TWeakObjectPtr<ABeachGameMode> Owner;
};
