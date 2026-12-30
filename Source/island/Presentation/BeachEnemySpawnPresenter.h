#pragma once

#include "CoreMinimal.h"

class ABeachGameMode;
class ABeachEnemy;
class APawn;
class AActor;

/** 刷怪专用的表现层位置选择、Actor 创建与地面回收。 */
class FBeachEnemySpawnPresenter final
{
public:
    explicit FBeachEnemySpawnPresenter(ABeachGameMode* InOwner) : Owner(InOwner) {}
    ABeachEnemy* HandleSpawnRequest(FGuid RequestId, uint8 KindValue);
    bool RecoverGroundEnemy(ABeachEnemy* Enemy, int32 Attempt);

private:
    bool FindGroundSpawn(const APawn* Pawn, float ForwardDistance, float Lateral, float Radius, float HalfHeight, const AActor* Ignore, FVector& Result) const;
    TWeakObjectPtr<ABeachGameMode> Owner;
    int32 PresentationSpawnIndex = 0;
};
