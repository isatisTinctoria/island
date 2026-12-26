#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "GameFramework/SaveGame.h"
#include "BeachCampaign.generated.h"

class ABeachGameMode;
class UTexture2D;
class UPoseableMeshComponent;

UENUM(BlueprintType)
enum class EBeachEnemyKind : uint8
{
    Soldier,
    Runner,
    Ant,
    Spider,
    Dragonfly,
    Count UMETA(Hidden)
};

UENUM(BlueprintType)
enum class EBeachSupply : uint8
{
    RiceWine,
    SpicyNoodles,
    Firestorm,
    Birds,
    Count UMETA(Hidden)
};

struct FBeachEnemySpec
{
    FString Name;
    FString Description;
    FString Icon;
    float Health;
    float Speed;
    int32 Coins;
    float BaseDamage;
};

struct FBeachSupplySpec
{
    FString Name;
    FString Description;
    FString Icon;
    int32 Price;
};

ISLAND_API const FBeachEnemySpec& BeachEnemySpec(EBeachEnemyKind Kind);
ISLAND_API const FBeachSupplySpec& BeachSupplySpec(EBeachSupply Supply);
ISLAND_API UTexture2D* BeachIcon(const FString& Name);
ISLAND_API void BeachSeatedPose(UPoseableMeshComponent* Rider);

UCLASS()
class ISLAND_API UBeachProfileSave : public USaveGame
{
    GENERATED_BODY()
public:
    UBeachProfileSave();
    UPROPERTY(SaveGame,BlueprintReadOnly) int32 Gold = 0;
    UPROPERTY(SaveGame,BlueprintReadOnly) int32 NoodleTokens = 0;
    UPROPERTY(SaveGame,BlueprintReadOnly) TArray<int32> EnemyKills;
    UPROPERTY(SaveGame,BlueprintReadOnly) TArray<int32> Supplies;
    UPROPERTY(SaveGame,BlueprintReadOnly) bool bSkinUnlocked = false;
    UPROPERTY(SaveGame,BlueprintReadOnly) bool bSkinEquipped = false;

    void Normalize();
};

UCLASS(Blueprintable)
class ISLAND_API UBeachPauseWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    void InitializeMode(ABeachGameMode* InMode);
protected:
    virtual void NativeConstruct() override;
    virtual FReply NativeOnKeyDown(const FGeometry& Geometry,const FKeyEvent& Event) override;
private:
    UFUNCTION() void Resume();
    UFUNCTION() void Exit();
    UPROPERTY() TObjectPtr<ABeachGameMode> Mode;
};

