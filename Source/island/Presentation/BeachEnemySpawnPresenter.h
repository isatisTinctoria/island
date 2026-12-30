#pragma once

#include "CoreMinimal.h"

class ABeachGameMode;
class ABeachEnemy;
class APawn;
class AActor;

/** Presentation-only enemy spawn placement, actor creation and ground recovery. */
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
