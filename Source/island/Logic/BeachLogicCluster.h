#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "BeachCampaign.h"
#include "Data/BeachCampaignData.h"
#include "Data/BeachCampaignDataHandler.h"
#include "Data/BeachEnemyData.h"
#include "Data/BeachEnemyDataHandler.h"
#include "Data/BeachProjectileData.h"
#include "Data/BeachProjectileDataHandler.h"
#include "Data/BeachSupplyData.h"
#include "Data/BeachSupplyDataHandler.h"
#include "Data/BeachTimerDataHandler.h"
#include "Data/BeachTurretData.h"
#include "Data/BeachTurretDataHandler.h"
#include "Storage/BeachStorageManager.h"
#include "BeachLogicCluster.generated.h"

class ABeachEnemy;
class ABeachGameMode;
class UBeachDataSubsystem;

DECLARE_MULTICAST_DELEGATE_TwoParams(FBeachEnemySpawnRequestedEvent, FGuid RequestId, EBeachEnemyKind Kind);
DECLARE_MULTICAST_DELEGATE_OneParam(FBeachEnemyWebCastRequestedEvent, FGuid EnemyGuid);
DECLARE_MULTICAST_DELEGATE_OneParam(FBeachAreaSkillRequestedEvent, EBeachSupply Supply);
DECLARE_MULTICAST_DELEGATE(FBeachStageLandingRequestedEvent);
DECLARE_MULTICAST_DELEGATE_OneParam(FBeachStageFlightRequestedEvent, int32 NextStation);
DECLARE_MULTICAST_DELEGATE_OneParam(FBeachMatchEndedEvent, bool bVictory);

struct FBeachPendingEnemySpawn
{
    EBeachEnemyKind Kind = EBeachEnemyKind::Soldier;
    float HealthScale = 1.f;
    float SpeedScale = 1.f;
    float DamageScale = 1.f;
    FBeachDateTime SpawnInterval = FBeachDateTime::FromMilliseconds(1000);
    bool bReplacement = false;
};

/** 跨模块玩法逻辑的单一编排入口，也是各模块 DataHandler 的唯一强拥有者。表现层持有弱数据句柄，并通过本对象的命令修改状态。 */
UCLASS()
class ISLAND_API UBeachLogicCluster : public UObject
{
    GENERATED_BODY()

public:
    void Initialize(UBeachDataSubsystem* InDataSubsystem);
    void Shutdown();

    bool IsInitialized() const
    {
        return bInitialized;
    }

    UBeachDataSubsystem* GetDataSubsystem() const;

    const TBeachCampaignData* GetCampaignData() const;

    const TBeachSupplyData* GetSupplyData() const;

    FBeachStorageManager* GetStorageManager() const
    {
        return StorageManager.Get();
    }

    void BeginCombatPhase();
    void BeginAirCombatPhase();
    void EndCombatPhase();

    /** 敌人生命变化的中心战斗入口；奖励与波次推进等跨模块后果使用下方结算方法。 */
    bool ApplyEnemyDamage(const TBeachDataHandle<const TBeachEnemyData>& EnemyData, float Damage);

    /** 结算一发玩家炮弹对一个敌人数据的伤害；仅当伤害确实改变目标时返回 true。 */
    bool ApplyProjectileDamage(
        const TBeachDataHandle<const TBeachProjectileData>& ProjectileData,
        const TBeachDataHandle<const TBeachEnemyData>& EnemyData);

    /** 通过 Handler 创建玩家炮台 Data；Actor 只持有弱句柄。 */
    TBeachDataHandle<const TBeachTurretData> RequestPlayerTurretData();
    bool SetTurretSensitivity(const TBeachDataHandle<const TBeachTurretData>& TurretData, float InSensitivity);
    bool SetTurretZoom(const TBeachDataHandle<const TBeachTurretData>& TurretData, bool bZoom);
    bool NotifyTurretShot(const TBeachDataHandle<const TBeachTurretData>& TurretData, float IntervalScale);

    /** 为一次表现炮弹创建单发炮弹 Data 对象。 */
    TBeachDataHandle<const TBeachProjectileData> CreatePlayerProjectileData(float DamageScale);
    bool TryResolveProjectile(const TBeachDataHandle<const TBeachProjectileData>& ProjectileData);
    bool ReleaseProjectileData(const TBeachDataHandle<const TBeachProjectileData>& ProjectileData);

    /** 创建并按参数缩放一个敌人 Data 对象；表现层只获得弱句柄。 */
    TBeachDataHandle<const TBeachEnemyData> CreateEnemyData(EBeachEnemyKind Kind, float HealthScale, float SpeedScale, float DamageScale);
    /** 表现层为 SpawnRequested 事件确定世界变换后调用此方法。 */
    TBeachDataHandle<const TBeachEnemyData> CreateEnemyDataForRequest(const FGuid& RequestId);
    void RejectEnemySpawnRequest(const FGuid& RequestId, float RetryDelay);
    /** 表现层完成空间瞄准/特效后，在此上报选中的敌人 GUID。 */
    int32 ApplyAreaSkillTargets(EBeachSupply Supply, const TArray<FGuid>& TargetGuids);
    TBeachDataHandle<const TBeachTimerData> CreateTimer(const FBeachDateTime& TotalDuration, bool bContinueDuringPause = false);
    void TickTimers(float DeltaSeconds, bool bGamePaused);
#if !UE_BUILD_SHIPPING
    /** 运行时验证钩子：强制下一次普通刷怪请求生成一次蜘蛛。 */
    void ForceNextSpawnSpiderForTest() { bForceNextSpawnSpiderForTest = true; }
#endif
    /** 表现层确认蜘蛛已找到目标并生成蛛网弹，或拒绝本次尝试。 */
    bool ConfirmEnemyWebCast(const FGuid& EnemyGuid);
    bool DeferEnemyWebCast(const FGuid& EnemyGuid);

    /** 从名册移除已终态敌人，应用奖励或基地伤害，更新波次门条件，并在基地生命归零时结束对局。 */
    void ResolveWaveEnemy(const TBeachDataHandle<const TBeachEnemyData>& EnemyData, bool bKilled);
    void ReportLostEnemy(const TBeachDataHandle<const TBeachEnemyData>& EnemyData);
    bool IsEnemyLive(const ABeachEnemy* Enemy) const;
    void UpdateWaves();
    void EndMatchResult(bool bWon);
    void ApplyWebDebuff();
    void UseSupply(EBeachSupply Supply);
    float GetFireIntervalScale() const;
    float GetRoundDamageScale() const;

private:
    EBeachEnemyKind ChooseEnemyKind(const FBeachWaveConfig& WaveConfig, int32 SpawnOffset) const;
    void RefreshLiveEnemies();
    void StartNextSegment();
    void SetSupplyMessage(const FString& Text);
    TSharedPtr<TBeachEnemyData> FindMutableEnemy(const TBeachDataHandle<const TBeachEnemyData>& EnemyData) const;
    TSharedPtr<TBeachProjectileData> FindMutableProjectile(const TBeachDataHandle<const TBeachProjectileData>& ProjectileData) const;
    TSharedPtr<TBeachTurretData> FindMutableTurret(const TBeachDataHandle<const TBeachTurretData>& InTurretData) const;

    TWeakObjectPtr<ABeachGameMode> OwnerGameMode;
    TWeakObjectPtr<UBeachDataSubsystem> DataSubsystem;
    TWeakObjectPtr<class UBeachOutGameSubsystem> OutGameSubsystem;
    TUniquePtr<FBeachStorageManager> StorageManager;
    TUniquePtr<TBeachEnemyDataHandler> EnemyHandler;
    TUniquePtr<TBeachTurretDataHandler> TurretHandler;
    TUniquePtr<TBeachProjectileDataHandler> ProjectileHandler;
    TUniquePtr<TBeachCampaignDataHandler> CampaignHandler;
    TUniquePtr<TBeachSupplyDataHandler> SupplyHandler;
    TUniquePtr<TBeachTimerDataHandler> TimerHandler;
    TBeachDataHandle<TBeachCampaignData> CampaignData;
    TBeachDataHandle<TBeachSupplyData> SupplyData;
    TBeachDataHandle<TBeachTurretData> TurretData;
    TMap<FGuid, EBeachEnemyKind> LiveEnemies;
    TArray<EBeachEnemyKind> RequeuedKinds;
    TBeachDataHandle<const TBeachTimerData> NextSpawnTimer;
    int32 WaveSpawnCursor = 0;
    TMap<FGuid, FBeachPendingEnemySpawn> PendingSpawnRequests;
    void ClearSpawnTimer();
    void ScheduleSpawnTimer(const FBeachDateTime& Duration);
    void ScheduleSpawnTimer(float Seconds);
#if !UE_BUILD_SHIPPING
    bool bForceNextSpawnSpiderForTest = false;
#endif
    bool bInitialized = false;

public:
    /** 零所有权请求事实。表现层计算世界变换后调用 CreateEnemyDataForRequest。 */
    mutable FBeachEnemySpawnRequestedEvent OnEnemySpawnRequestedEvent;
    mutable FBeachEnemyWebCastRequestedEvent OnEnemyWebCastRequestedEvent;
    mutable FBeachAreaSkillRequestedEvent OnAreaSkillRequestedEvent;
    mutable FBeachStageLandingRequestedEvent OnStageLandingRequestedEvent;
    mutable FBeachStageFlightRequestedEvent OnStageFlightRequestedEvent;
    mutable FBeachMatchEndedEvent OnMatchEndedEvent;
};
