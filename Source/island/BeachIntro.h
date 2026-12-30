#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Actor.h"
#include "Styling/SlateBrush.h"
#include "BeachCampaign.h"
#include "BeachIntro.generated.h"

class ABeachGameMode;
class ABeachTurret;
class UCameraComponent;
class UStaticMeshComponent;
class USkeletalMeshComponent;
class UPoseableMeshComponent;
class UTexture2D;
class UEditableTextBox;
class UButton;
class USlider;
class UTextBlock;
class UImage;

UENUM(BlueprintType)
enum class EBeachIntroPhase : uint8
{
    Scenic,
    Username,
    Story,
    Menu,
    Landing, Combat, Takeoff, AirCombat, StageLanding, Epilogue
};

UCLASS()
class ISLAND_API UBeachTravelSession : public UGameInstance
{
    GENERATED_BODY()
public:
    UPROPERTY(BlueprintReadOnly) FString Username;
    UPROPERTY(BlueprintReadWrite) float AimSensitivity = .55f;
    bool bRestartDirectly = false;
    bool bReturnToMenu = false;
};

UCLASS(Blueprintable)
class ISLAND_API ABeachBalloon : public AActor
{
    GENERATED_BODY()
public:
    ABeachBalloon();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UPoseableMeshComponent> Rider;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<USkeletalMeshComponent> Propeller;
    UFUNCTION(BlueprintCallable) void SetFirstPerson(bool bFirstPerson);
    UFUNCTION(BlueprintCallable) void ApplySkin(bool bEquipped);

protected:
    virtual void BeginPlay() override;
};

UCLASS(Blueprintable)
class ISLAND_API ABeachIntroDirector : public AActor
{
    GENERATED_BODY()
public:
    ABeachIntroDirector();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UCameraComponent> Camera;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) TSubclassOf<ABeachBalloon> BalloonClass;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) TSubclassOf<class UBeachIntroWidget> IntroWidgetClass;
    UPROPERTY(BlueprintReadOnly) EBeachIntroPhase Phase = EBeachIntroPhase::Scenic;
    UPROPERTY(BlueprintReadOnly) FString Username;
    UPROPERTY(BlueprintReadOnly) FString ScenicTitle;
    UPROPERTY(BlueprintReadOnly) FString StoryVisibleText;
    UPROPERTY(BlueprintReadOnly) int32 StoryPage = 0;
    UPROPERTY(BlueprintReadOnly) float InterfaceOpacity = 0.f;
    UPROPERTY(BlueprintReadOnly) float SceneFade = 1.f;
    UPROPERTY(BlueprintReadOnly) float LandingProgress = 0.f;
    UPROPERTY(BlueprintReadOnly) bool bEpilogueComplete = false;

    void Initialize(ABeachGameMode* InMode, ABeachTurret* InTurret, bool bDirectCombat);
    void BeginStageFlight(const FTransform& Destination);
    void BeginStageLanding();
    void BeginEpilogue();
    void RefreshSkin();
    void ReturnToMenu();
    UFUNCTION(BlueprintCallable) void AdvanceSequence(float DeltaSeconds);
    UFUNCTION(BlueprintCallable) void SkipScenery();
    UFUNCTION(BlueprintCallable) bool AcceptUsername(const FString& Name);
    UFUNCTION(BlueprintCallable) void ContinueStory();
    UFUNCTION(BlueprintCallable) void BeginLanding();
    UFUNCTION(BlueprintCallable) void SetSensitivity(float Value);
    UFUNCTION(BlueprintPure) float GetSensitivity() const;
    UFUNCTION(BlueprintImplementableEvent) void CinematicTick(float DeltaSeconds);

protected:
    virtual void Tick(float DeltaSeconds) override;

private:
    void SpawnBalloon();
    void UpdateScenery();
    void EnterBalloonView();
    void UpdateBalloonView(float DeltaSeconds);
    void ChangePhase(EBeachIntroPhase NewPhase);
    void UpdateStory();
    void CompleteLanding();
    void SetFade(float Amount);
    void SetMenuCamera(FVector AirLocation, float OrbitTime);
    void MoveAirship(const FVector& PawnPosition);
    void SetMenuInput(bool bInteractive);
    void CaptureTestFrame(const TCHAR* FileName);
    void UpdateFlight(float DeltaSeconds);
    void UpdateEpilogue();
    void CreateIntroWidget();
    void EnterMainMenu();

    UPROPERTY() TObjectPtr<ABeachGameMode> Mode;
    UPROPERTY() TObjectPtr<ABeachTurret> Turret;
    UPROPERTY() TObjectPtr<ABeachBalloon> Balloon;
    UPROPERTY() TObjectPtr<class UBeachIntroWidget> IntroWidget;
    UPROPERTY() TObjectPtr<APlayerController> PC;
    FVector GroundLocation = FVector::ZeroVector;
    FRotator GroundRotation = FRotator::ZeroRotator;
    FVector AirStart = FVector::ZeroVector;
    FVector FlightOrigin = FVector::ZeroVector;
    FVector FlightDestination = FVector::ZeroVector;
    FVector FlightLandingStart = FVector::ZeroVector;
    FRotator FlightRotation = FRotator::ZeroRotator;
    FRotator DestinationRotation = FRotator::ZeroRotator;
    FVector DestinationGround = FVector::ZeroVector;
    float AirTravelProgress = 0.f;
    UPROPERTY() TObjectPtr<class ASkeletalMeshActor> EndingTraveller;
    UPROPERTY() TObjectPtr<class AActor> EndingBowl;
    UPROPERTY() TObjectPtr<class UBillboardComponent> EndingBowlIcon;
    FVector LandingCameraStart = FVector::ZeroVector;
    FQuat LandingRotationStart = FQuat::Identity;
    float LandingFOVStart = 55.f;
    float PhaseTime = 0.f;
    float OrbitTime = 0.f;
    float StoryPageTime = 0.f;
    float StoryHoldTime = 0.f;
    float StoryClock = 0.f;
    int32 LastScenicIndex = -1;
    bool bNameAccepted = false;
    bool bTestFlow = false;
    bool bCampaignUITest = false;
    int32 TestCaptured = 0;
    TArray<FString> StoryPages;
};

UCLASS(Blueprintable)
class ISLAND_API UBeachIntroWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    virtual bool Initialize() override;
    void Reload(ABeachIntroDirector* InDirector);
    void OnDestroy();
    UFUNCTION(BlueprintCallable) void UpdatePresentation();
    void ExecuteShopSupply(EBeachSupply Supply);
    void ExecuteShopSkin();
    void RefreshShopPanel();
    void RefreshBestiaryPanel();
    UFUNCTION(BlueprintImplementableEvent) void RefreshIntro();
    virtual FReply NativeOnKeyDown(const FGeometry& Geometry,const FKeyEvent& KeyEvent) override;

protected:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    virtual void NativeTick(const FGeometry& Geometry,float DeltaSeconds) override;

private:
    UFUNCTION() void SubmitName();
    UFUNCTION() void NameCommitted(const FText& Text,ETextCommit::Type Method);
    UFUNCTION() void SkipScenery();
    UFUNCTION() void ContinueStory();
    UFUNCTION() void PlayGame();
    UFUNCTION() void OpenSettings();
    UFUNCTION() void ShowShop();
    UFUNCTION() void ShowBestiary();
    UFUNCTION() void BuyWine();
    UFUNCTION() void BuySpicy();
    UFUNCTION() void BuyFire();
    UFUNCTION() void BuyBirds();
    UFUNCTION() void BuySkin();
    UFUNCTION() void BackToMenu();
    void BuySupply(EBeachSupply Supply);
    void UpdateShopAndBestiary();
    void HandleIntroDataChanged();
    void HandleIntroResourceChanged(int32 Key,double Count);
    void HandleIntroVanityChanged(int32 Key,int32 OldStatus,int32 NewStatus);
    void UnbindDataEvents();
    UFUNCTION() void CloseOptions();
    UFUNCTION() void ChangeSensitivity(float Value);
    void DisplayPanel(const TCHAR* Name,bool bVisible);
    void SetText(const TCHAR* Name,const FString& Text);
    void SetPanelOpacity(const TCHAR* Name,float Opacity);

    UPROPERTY() TObjectPtr<ABeachIntroDirector> Director;
    UPROPERTY() TObjectPtr<UEditableTextBox> NameField;
    UPROPERTY() TObjectPtr<USlider> AimSlider;
    TWeakObjectPtr<class UBeachOutGameSubsystem> IntroOutGame;
    FDelegateHandle IntroResourceHandle;
    FDelegateHandle IntroShopHandle;
    FDelegateHandle IntroVanityHandle;
    FDelegateHandle IntroBestiaryHandle;
    UPROPERTY() TObjectPtr<class UBeachShopWidget> ShopWidget;
    UPROPERTY() TObjectPtr<class UBeachBestiaryWidget> BestiaryWidget;
    EBeachIntroPhase PreviousPhase = EBeachIntroPhase::Combat;
    bool bSettings = false;
    bool bShop = false;
    bool bBestiary = false;
};

UCLASS()
class ISLAND_API UBeachShopWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    virtual bool Initialize() override;
    void Reload(class UBeachIntroWidget* InHost);
    void OnDestroy();
private:
    UFUNCTION() void BuyWine();
    UFUNCTION() void BuySpicy();
    UFUNCTION() void BuyFire();
    UFUNCTION() void BuyBirds();
    UFUNCTION() void BuySkin();
    void HandleResourceChanged(int32 Key,double Count);
    void HandleShopChanged();
    void HandleVanityChanged(int32 Key,int32 OldStatus,int32 NewStatus);
    void Refresh();
    UPROPERTY() TObjectPtr<class UBeachIntroWidget> Host;
    UPROPERTY() TObjectPtr<UButton> BuyWineButton;
    UPROPERTY() TObjectPtr<UButton> BuySpicyButton;
    UPROPERTY() TObjectPtr<UButton> BuyFireButton;
    UPROPERTY() TObjectPtr<UButton> BuyBirdsButton;
    UPROPERTY() TObjectPtr<UButton> BuySkinButton;
    FDelegateHandle ResourceHandle;
    FDelegateHandle ShopHandle;
    FDelegateHandle VanityHandle;
};

UCLASS()
class ISLAND_API UBeachBestiaryWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    virtual bool Initialize() override;
    void Reload(class UBeachIntroWidget* InHost);
    void OnDestroy();
private:
    void HandleBestiaryChanged();
    void Refresh();
    UPROPERTY() TObjectPtr<class UBeachIntroWidget> Host;
    FDelegateHandle BestiaryHandle;
};

UCLASS(Blueprintable)
class ISLAND_API UBeachRadarWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    UBeachRadarWidget(const FObjectInitializer& ObjectInitializer);
    virtual bool Initialize() override;
    void Reload(ABeachGameMode* InMode);
    void OnDestroy();

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Radar") float Range = 3900.f;

protected:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    virtual void NativeTick(const FGeometry& Geometry,float DeltaSeconds) override;
    virtual int32 NativePaint(const FPaintArgs& Args,const FGeometry& Geometry,const FSlateRect& CullingRect,
        FSlateWindowElementList& DrawElements,int32 Layer,const FWidgetStyle& Style,bool bParentEnabled) const override;

private:
    void BuildTerrain();
    UPROPERTY() TObjectPtr<UTexture2D> TerrainTexture;
    FSlateBrush TerrainBrush;
    FVector Origin = FVector::ZeroVector;
    FVector Forward = FVector::ForwardVector;
    FVector Right = FVector::RightVector;
    TArray<FVector2D> Contacts;
    float Heading = 0.f;
    float RefreshTime = 0.f;
    TWeakObjectPtr<ABeachGameMode> BoundMode;
};
