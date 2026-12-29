#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Actor.h"
#include "InputActionValue.h"
#include "Blueprint/UserWidget.h"
#include "BeachCampaign.h"
#include "Data/BeachDataHandle.h"
#include "Data/BeachEnemyData.h"
#include "Data/BeachProjectileData.h"
#include "Data/BeachTurretData.h"
#include "Presentation/BeachSpawnPresentationConfig.h"
#include "Presentation/BeachSupplyPresentationConfig.h"
#include "Presentation/BeachEnemyPresentationConfig.h"
#include "BeachDefense.generated.h"

class UCameraComponent;
class UStaticMeshComponent;
class USphereComponent;
class UProjectileMovementComponent;
class UPointLightComponent;
class UInputAction;
class UInputMappingContext;
class UMaterialInterface;
class UBeachLogicCluster;
class TBeachCampaignData;
class TBeachSupplyData;

UCLASS(Blueprintable)
class ISLAND_API ABeachTurret : public APawn
{
    GENERATED_BODY()
public:
    ABeachTurret();
    TBeachDataHandle<const TBeachTurretData> data;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<USceneComponent> YawPivot;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<USceneComponent> PitchPivot;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UCameraComponent> Camera;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<USceneComponent> Muzzle;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UPointLightComponent> Flash;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) TObjectPtr<UInputMappingContext> Mapping;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) bool bUseBlueprintInput = false;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) TObjectPtr<UInputAction> LookAction;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) TObjectPtr<UInputAction> FireAction;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) TObjectPtr<UInputAction> ZoomAction;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) TObjectPtr<UInputAction> RestartAction;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) TSubclassOf<class ABeachProjectile> ProjectileClass;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) TObjectPtr<class USoundBase> FireSound;
    UFUNCTION(BlueprintCallable) void ApplyAim(FVector2D MouseDelta);
    UFUNCTION(BlueprintCallable) bool CanFire() const;
    UFUNCTION(BlueprintCallable) FVector CalculateAimPoint() const;
    UFUNCTION(BlueprintCallable) void SpawnRound(FVector AimPoint);
    UFUNCTION(BlueprintCallable) void ShowMuzzleFlash();
    UFUNCTION(BlueprintCallable, BlueprintImplementableEvent) void AimInput(FVector2D MouseDelta);
    UFUNCTION(BlueprintCallable, BlueprintImplementableEvent) void FireInput();
    void SetSensitivity(float InSensitivity);
    float GetSensitivity() const;
protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void SetupPlayerInputComponent(UInputComponent* Input) override;
    virtual void Tick(float DeltaSeconds) override;
private:
    void EnsureData();
    bool TraceAim(FHitResult& Hit) const;
    void Look(const FInputActionValue& Value);
    void Fire(const FInputActionValue& Value);
    void Zoom(const FInputActionValue& Value);
    void EndZoom(const FInputActionValue& Value);
    void RestartMatch(const FInputActionValue& Value);
    void PauseKey();
    void UseWine();
    void UseSpicy();
    void UseFire();
    void UseBirds();
    void UseSupply(EBeachSupply Supply);
    float FlashUntil = 0;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> FlashMesh;
};

UCLASS(Blueprintable)
class ISLAND_API ABeachProjectile : public AActor
{
    GENERATED_BODY()
public:
    ABeachProjectile();
    TBeachDataHandle<const TBeachProjectileData> data;
    void BindData(const TBeachDataHandle<const TBeachProjectileData>& InData);
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<USphereComponent> Collision;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> Tracer;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UProjectileMovementComponent> Movement;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) TObjectPtr<UMaterialInterface> ImpactMaterial;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) TObjectPtr<class USoundBase> HitSound;
    UFUNCTION(BlueprintCallable) bool DamageEnemy(AActor* Target);
    void ResolveAirHit(AActor* Target,const FHitResult& Hit);
    void EnableAirFlight();
    UFUNCTION(BlueprintCallable) void PlaceImpact(const FHitResult& Hit);
    UFUNCTION(BlueprintCallable) void FinishImpact();
    UFUNCTION(BlueprintImplementableEvent) void ResolveHit(AActor* Target, const FHitResult& Hit);
protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
private:
    UFUNCTION() void OnHit(UPrimitiveComponent* Component, AActor* Other, UPrimitiveComponent* OtherComponent, FVector Impulse, const FHitResult& Hit);
};

UCLASS(Blueprintable)
class ISLAND_API ABeachEnemy : public ACharacter
{
    GENERATED_BODY()
public:
    ABeachEnemy();
    // Borrowed read-only handle. The module DataHandler inside LogicCluster owns the object.
    TBeachDataHandle<const TBeachEnemyData> data;
    FGuid GetDataGuid() const { return data.GetGuid(); }
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<class UTextRenderComponent> HostileMarker;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) EBeachEnemyKind Kind = EBeachEnemyKind::Soldier;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> MountBody;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> MountDetails;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<class USkeletalMeshComponent> WingedMount;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<class UPoseableMeshComponent> MountedRider;
    UFUNCTION(BlueprintCallable) void ConfigureKind(EBeachEnemyKind NewKind);
    void BindData(const TBeachDataHandle<const TBeachEnemyData>& InData);
    bool IsResolved() const { return bResolvedPresentation || (data.IsValid() && data->IsResolved()); }
    UFUNCTION(BlueprintPure) float GetHealth() const { return data.IsValid() ? data->GetHp() : 0.f; }
    UFUNCTION(BlueprintPure) float GetMaxHealth() const { return data.IsValid() ? data->GetMaxHp() : 0.f; }
    UFUNCTION(BlueprintPure) bool IsAirborne() const { return Kind==EBeachEnemyKind::Dragonfly; }
    FVector GetAimLocation() const;
    FVector GetAirHitAimLocation(FName Zone) const;
    UFUNCTION(BlueprintCallable) void ApproachDefence(float DeltaSeconds);
    UFUNCTION(BlueprintCallable) void CheckReachedDefence();
    UFUNCTION(BlueprintCallable) bool ReduceHealth(float Damage);
    UFUNCTION(BlueprintCallable) void Die();
    UFUNCTION(BlueprintImplementableEvent) void ReceiveShot(float Damage);
    UFUNCTION(BlueprintImplementableEvent) void Advance(float DeltaSeconds);
    virtual float TakeDamage(float Damage, struct FDamageEvent const& Event, AController* InstigatorController, AActor* DamageCauser) override;
protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void Tick(float DeltaSeconds) override;
private:
    UPROPERTY() TArray<TObjectPtr<UPrimitiveComponent>> AirHitVolumes;
    void CreateAirHitVolumes();
    FVector AirDeathVelocity=FVector::ZeroVector;
    bool bAirCrashLanded=false;
    FVector GroundDeathLocation=FVector::ZeroVector;
    FRotator GroundDeathRotation=FRotator::ZeroRotator;
    float GroundDeathElapsed=0;
    float NextProgressCheck=0;
    float LastGroundProgress=0;
    double BestGroundDistance=1.e12;
    int32 GroundRecoveryAttempts=0;
    bool bResolvedPresentation=false;
    FDelegateHandle EnemyHealthChangedHandle;
    FDelegateHandle EnemyDestroyedHandle;
    void HandleEnemyHealthChangedEvent(float OldHealth,float NewHealth);
    void HandleEnemyDataDestroyedEvent();
    void UnbindEnemyDataEvents();
    void CheckGroundProgress();
};

UCLASS(Blueprintable)
class ISLAND_API ABeachWebShot : public AActor
{
    GENERATED_BODY()
public:
    ABeachWebShot();
    void Initialize(APawn* InTarget,float InSpeed,float InImpactMargin,float InLifetime);
protected:
    virtual void Tick(float DeltaSeconds) override;
private:
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Web;
    UPROPERTY() TObjectPtr<APawn> Target;
    float WebSpeed=0;
    float ImpactMargin=0;
};

UCLASS(Blueprintable)
class ISLAND_API ABeachBirdEffect : public AActor
{
    GENERATED_BODY()
public:
    ABeachBirdEffect();
    void Initialize(const FVector& End);
protected:
    virtual void Tick(float DeltaSeconds) override;
private:
    UPROPERTY() TObjectPtr<class USkeletalMeshComponent> Bird;
    FVector StartLocation=FVector::ZeroVector;
    FVector EndLocation=FVector::ZeroVector;
    float Elapsed=0;
};

UCLASS(Blueprintable)
class ISLAND_API ABeachGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ABeachGameMode();
    virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite) TSubclassOf<ABeachEnemy> EnemyClass;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite) TMap<EBeachEnemyKind,TSubclassOf<ABeachEnemy>> EnemyVariants;
    FBeachSpawnPresentationConfig SpawnPresentationConfig = FBeachSpawnPresentationConfig::CreateDefault();
    FBeachSupplyPresentationConfig SupplyPresentationConfig;
    FBeachEnemyPresentationConfig EnemyPresentationConfig;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) TSubclassOf<UBeachPauseWidget> PauseWidgetClass;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) TSubclassOf<class UBeachStatusWidget> StatusWidgetClass;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) TSubclassOf<class ABeachIntroDirector> IntroDirectorClass;
    UPROPERTY(BlueprintReadOnly) bool bPausedByMenu = false;
    bool IsCombatActive() const;
    bool IsAirCombat() const;
    bool IsFinished() const;
    bool IsVictory() const;
    int32 GetStage() const;
    int32 GetWave() const;
    int32 GetTotalWaves() const;
    int32 GetKills() const;
    int32 GetActiveEnemies() const;
    int32 GetRemaining() const;
    float GetHealth() const;
    float GetMaxHealth() const;
    float GetNextWaveRemainingSeconds() const;
    bool IsPausedByMenu() const { return bPausedByMenu; }
    UFUNCTION(BlueprintCallable) void BeginCombat();
    UFUNCTION(BlueprintCallable) void BeginAirCombat();
    UFUNCTION(BlueprintCallable) void EndCombatForTravel();
    UFUNCTION(BlueprintCallable) void TogglePauseMenu();
    UFUNCTION(BlueprintCallable) void ReturnToMenu();
    UFUNCTION(BlueprintCallable) void UseSupply(EBeachSupply Supply);
    UFUNCTION(BlueprintCallable) void ApplyWebDebuff();
    UFUNCTION(BlueprintPure) float FireIntervalScale() const;
    UFUNCTION(BlueprintPure) float RoundDamageScale() const;
    FTransform GetStationTransform(int32 Station) const;
    UFUNCTION(BlueprintCallable) void RestartDefence();
    UFUNCTION(BlueprintCallable) void UpdateWaves();
    UFUNCTION(BlueprintCallable) void ReportEnemy(bool bKilled);
    void ResolveWaveEnemy(ABeachEnemy* Enemy,bool bKilled);
    void ReportLostEnemy(ABeachEnemy* Enemy);
    bool RecoverGroundEnemy(ABeachEnemy* Enemy,int32 Attempt);
    UFUNCTION(BlueprintCallable) void EndMatchResult(bool bWon);
    UFUNCTION(BlueprintImplementableEvent) void WaveTick();
    UBeachLogicCluster* GetLogicCluster() const { return LogicCluster.Get(); }
    const TBeachCampaignData* GetCampaignData() const;
    bool HasIntroDirector() const { return IntroDirector != nullptr; }
    void PlayStageLandingPresentation();
    void PlayStageFlightPresentation(int32 NextStation);
    void PlayMatchEnding(bool bWon);
protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void Tick(float DeltaSeconds) override;
private:
    bool bIntroInitialized = false;
    bool bCampaignStarted = false;
    UPROPERTY(Transient)
    TObjectPtr<UBeachLogicCluster> LogicCluster;
    UPROPERTY() TObjectPtr<UBeachPauseWidget> PauseWidget;
    void ApplyCombatStartPresentation();
    void HandleEnemySpawnRequestedEvent(FGuid RequestId,EBeachEnemyKind Kind);
    void HandleAreaSkillRequestedEvent(EBeachSupply Supply);
    void HandleEnemyWebCastRequestedEvent(FGuid EnemyGuid);
    void HandleStageLandingRequestedEvent();
    void HandleStageFlightRequestedEvent(int32 NextStation);
    void HandleMatchEndedEvent(bool bVictory);
    bool FindGroundSpawn(const APawn* Pawn,float ForwardDistance,float Lateral,float Radius,float HalfHeight,const AActor* Ignore,FVector& Result) const;
    FDelegateHandle EnemySpawnRequestedHandle;
    FDelegateHandle AreaSkillRequestedHandle;
    FDelegateHandle EnemyWebCastRequestedHandle;
    FDelegateHandle StageLandingRequestedHandle;
    FDelegateHandle StageFlightRequestedHandle;
    FDelegateHandle MatchEndedHandle;
    int32 PresentationSpawnIndex=0;
    float CombatStartTime = 0;
    UPROPERTY() TObjectPtr<class ABeachIntroDirector> IntroDirector;
    void InitializeIntro();
#if !UE_BUILD_SHIPPING
    bool bDemo = false;
    bool bVerifyView = false;
    int32 VerifyShotCount = 0;
    void TickDemo();
    bool bMountCombatCheck = false;
    bool bAirZoneTest = false;
    bool bWaveRecoveryTest = false;
    bool bDisplacedTestAnt = false;
    bool bLostTestAnt = false;
    bool bWebHitTest = false;
    bool bWebHitTestRequested = false;
    bool bTimerPauseTest = false;
    bool bTimerPauseStarted = false;
    bool bTimerPauseResumed = false;
    float TimerPauseElapsed = 0.f;
    TBeachDataHandle<const TBeachTimerData> TimerPauseStopped;
    TBeachDataHandle<const TBeachTimerData> TimerPauseRunning;
    TWeakObjectPtr<ABeachEnemy> RecoveryTestAnt;
    TWeakObjectPtr<ABeachEnemy> CrashObservation;
    float CrashObservedAt=0;
    int32 CrashScreenshots=0;
    TSet<EBeachEnemyKind> CapturedMountKinds;
    TWeakObjectPtr<ABeachEnemy> ObservedMount;
    float MountObservationTime = 0;
    bool bMountPreview = false;
    int32 MountPreviewFrame = 0;
    float MountPreviewAt = 0;
    ABeachEnemy* PreviewMount=nullptr;
    class ACameraActor* PreviewCamera=nullptr;
    void TickMountPreview();
#endif
};

UCLASS()
class ISLAND_API UBeachStatusWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    virtual bool Initialize() override;
    void Reload(UBeachLogicCluster* InLogic,const TBeachCampaignData* InCampaign=nullptr,const TBeachSupplyData* InSupply=nullptr);
    void OnDestroy();
    UFUNCTION(BlueprintCallable) void UpdateScore();
    UFUNCTION(BlueprintCallable) void UpdateIntegrity();
    UFUNCTION(BlueprintCallable) void UpdateSupplies();
    UFUNCTION(BlueprintCallable) void UpdateResult();
    UFUNCTION(BlueprintImplementableEvent) void RefreshStatus();
protected:
    virtual void NativeConstruct() override;
    virtual void NativeTick(const FGeometry& Geometry, float DeltaSeconds) override;
private:
    UFUNCTION() void RestartFromButton();
    UFUNCTION() void MenuFromResult();
    void HandleCampaignChangedEvent();
    void HandleCampaignDestroyedEvent();
    void HandleSupplyChangedEvent();
    void HandleSupplyDestroyedEvent();
    void UnbindStatusEvents();
    void RebindTimerEvents();
    void UnbindTimerEvents();
    void HandleTimerTimeChangedEvent();
    void HandleTimerDestroyedEvent();
    void UpdateBattleStatus();
    void UpdateProfileLabels();
    struct FStatusTimerBinding
    {
        TWeakPtr<const TBeachTimerData> Timer;
        FDelegateHandle TimeChangedHandle;
        FDelegateHandle DestroyedHandle;
    };
    TArray<FStatusTimerBinding> TimerBindings;
    UBeachLogicCluster* Logic=nullptr;
    const TBeachCampaignData* Campaign=nullptr;
    const TBeachSupplyData* SupplyData=nullptr;
    FDelegateHandle CampaignChangedHandle;
    FDelegateHandle CampaignDestroyedHandle;
    FDelegateHandle SupplyChangedHandle;
    FDelegateHandle SupplyDestroyedHandle;
    bool bShowingResult = false;
};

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
