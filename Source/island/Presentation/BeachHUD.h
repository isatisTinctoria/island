#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "BeachHUD.generated.h"

class UBeachStatusWidget;

/** 表现层专用 HUD：拥有状态 Widget 和瞬时命中反馈。 */
UCLASS()
class ISLAND_API ABeachHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void DrawHUD() override;
    void SetBattleHUDVisible(bool bVisible);
    void NotifyEnemyDamaged(float Health,float MaxHealth,bool bDead);
private:
    UPROPERTY() TObjectPtr<UBeachStatusWidget> Status;
    float HitFeedbackUntil = 0.f;
    float HitTargetHealth = 0.f;
    bool bLastHitKilled = false;
};
