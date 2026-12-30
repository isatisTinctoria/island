#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Config/BeachEnemyConfig.h"
#include "Config/BeachConfigIds.h"
#include "Config/BeachCampaignConfig.h"
#include "Config/BeachProjectileConfig.h"
#include "Config/BeachSupplyConfig.h"
#include "Config/BeachTurretConfig.h"
#include "Config/BeachTimerConfig.h"
#include "Config/BeachProfileDefaultsConfig.h"
#include "Config/BeachResourceConfig.h"
#include "Config/BeachVanityConfig.h"
#include "Config/BeachBestiaryConfig.h"
#include "Config/BeachShopConfig.h"
#include "Data/BeachCacheData.h"
#include "Data/BeachCampaignDataHandler.h"
#include "Data/BeachDataHandler.h"
#include "Data/BeachEnemyDataHandler.h"
#include "Data/BeachProjectileDataHandler.h"
#include "Data/BeachSupplyDataHandler.h"
#include "Data/BeachTurretDataHandler.h"
#include "Data/BeachTimerDataHandler.h"
#include "Data/BeachResourceDataHandler.h"
#include "Data/BeachVanityDataHandler.h"
#include "Data/BeachBestiaryDataHandler.h"
#include "Data/BeachShopDataHandler.h"
#include "Misc/AutomationTest.h"
#include "Presentation/BeachSpawnPresentationConfig.h"
#include "Presentation/BeachSupplyPresentationConfig.h"
#include "Presentation/BeachEnemyPresentationConfig.h"
#include "Reward/BeachRewardService.h"
#include "Resource/BeachTaskStatistics.h"
#include "Logic/BeachBestiaryLogic.h"
#include "Logic/BeachShopLogic.h"
#include "Storage/BeachStorageManager.h"
#include "Storage/BeachSaveGameBackend.h"
#include "Storage/BeachProfileSaveGame.h"
#include "System/BeachOutGameSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "Time/BeachDateTime.h"
#include "Time/BeachSessionClock.h"

#include <type_traits>

static_assert(std::is_const_v<decltype(FBeachEnemyConfig::MaxHealth)>, "Config values must be const");
static_assert(std::is_pointer_v<decltype(std::declval<TBeachEnemyData&>().config)>, "Data::config must be a raw pointer");
static_assert(std::is_same_v<decltype(TBeachEnemyData::config), const FBeachEnemyConfig*>);
static_assert(std::is_same_v<TBeachEnemyData::ConfigType, FBeachEnemyConfig>);

namespace
{
    class FBeachLifecycleTestData final : public TBeachData<FBeachEnemyConfig>
    {
        using Base = TBeachData<FBeachEnemyConfig>;

    public:
        static inline TArray<FString> Trace;
        static inline bool bConfigWasBoundInInitialize = false;
        static inline int32 DestroyCalls = 0;

        float Value = 0.f;
        float BuiltValue = 0.f;

        void Initialize() override
        {
            Base::Initialize();
            Trace.Add(TEXT("Initialize"));
            bConfigWasBoundInInitialize = config != nullptr;
        }

        FBeachCacheData ToCacheData() override
        {
            cacheData.clear();
            cacheData.setDouble("Value", static_cast<double>(Value));
            return Base::ToCacheData();
        }

        void OnDestroy() override
        {
            Trace.Add(TEXT("OnDestroy"));
            ++DestroyCalls;
            Base::OnDestroy();
        }

    protected:
        void ReloadDataByConfig() override
        {
            Base::ReloadDataByConfig();
            Trace.Add(TEXT("ReloadDataByConfig"));
            Value = config->MaxHealth;
        }

        void ReloadDataByData(const FBeachCacheData& InData) override
        {
            Base::ReloadDataByData(InData);
            Trace.Add(TEXT("ReloadDataByData"));
            Value = static_cast<float>(cacheData.getDouble("Value", static_cast<double>(Value)));
        }

        void UpdateValue() override
        {
            Trace.Add(TEXT("UpdateValue"));
            // Non-persistent derived view, rebuilt only after loading finishes.
            BuiltValue = Value * 2.f;
        }
    };

    class FBeachTestStorageBackend final : public IBeachStorageBackend
    {
    public:
        TArray<FBeachStorageRecord> StoredRecords;
        int32 LoadCalls = 0;
        int32 SaveCalls = 0;
        bool bFailLoad = false;
        bool bFailSave = false;

        bool Load(TArray<FBeachStorageRecord>& OutRecords) override
        {
            ++LoadCalls;
            if (bFailLoad)
            {
                return false;
            }
            OutRecords = StoredRecords;
            return true;
        }

        bool Save(const TArray<FBeachStorageRecord>& Records) override
        {
            ++SaveCalls;
            if (bFailSave)
            {
                return false;
            }
            StoredRecords = Records;
            return true;
        }
    };

    TArray<const FBeachEnemyConfig*> MakeConfigPointers(const TArray<TUniquePtr<FBeachEnemyConfig>>& Configs)
    {
        TArray<const FBeachEnemyConfig*> Result;
        Result.Reserve(Configs.Num());
        for (const TUniquePtr<FBeachEnemyConfig>& Config : Configs)
        {
            Result.Add(Config.Get());
        }
        return Result;
    }

    FBeachStorageRecord MakeStorageRecord(const FGuid& Guid, int32 Value)
    {
        FBeachStorageRecord Record;
        Record.Guid = Guid;
        Record.Domain = FName(TEXT("Test"));
        Record.ConfigId = FName(TEXT("Test.Record"));
        Record.CacheData.setInt("value", Value);
        return Record;
    }

    class FBeachFakeTimeProvider final : public IBeachTimeProvider
    {
    public:
        FBeachDateTime Current;
        virtual FBeachDateTime Now() const override { return Current; }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBeachCacheDataTest,
    "Beach.Framework.CacheData",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FBeachCacheDataTest::RunTest(const FString& Parameters)
{
    FBeachCacheData Cache;
    TestTrue(TEXT("New cache is empty"), Cache.isEmpty());

    Cache.setBool("bool", true);
    Cache.setChar("char", 'Q');
    Cache.setInt("int", 17);
    Cache.setLongLong("long", INT64_C(9876543210));
    Cache.setFloat("float", 1.5f);
    Cache.setDouble("double", 2.25);
    Cache.setString("string", "island");
    Cache.setVector<std::int32_t>("ints", {3, 5, 8});
    Cache.setVector<std::string>("strings", {"alpha", "beta"});

    TestTrue(TEXT("Bool round-trip"), Cache.getBool("bool"));
    TestEqual(TEXT("Char round-trip"), Cache.getChar("char"), 'Q');
    TestEqual(TEXT("Int round-trip"), Cache.getInt("int"), 17);
    TestEqual(TEXT("Long long round-trip"), Cache.getLongLong("long"), INT64_C(9876543210));
    TestTrue(TEXT("Float round-trip"), FMath::IsNearlyEqual(Cache.getFloat("float"), 1.5f));
    TestTrue(TEXT("Double round-trip"), FMath::IsNearlyEqual(Cache.getDouble("double"), 2.25));
    TestEqual(TEXT("String round-trip"), FString(Cache.getString("string").c_str()), FString(TEXT("island")));
    TestEqual(TEXT("Cache size"), Cache.size(), 9);

    const std::optional<std::vector<std::int32_t>> Ints = Cache.getVector<std::int32_t>("ints");
    TestTrue(TEXT("Int vector exists"), Ints.has_value());
    TestEqual(TEXT("Int vector length"), static_cast<int32>(Ints->size()), 3);
    TestEqual(TEXT("Int vector content"), (*Ints)[2], 8);
    TestFalse(TEXT("Wrong typed vector getter fails"), Cache.getVector<std::string>("ints").has_value());

    TestEqual(TEXT("Missing int uses default"), Cache.getInt("missing", 42), 42);
    std::int32_t OutInt = 0;
    TestFalse(TEXT("tryGet reports missing key"), Cache.tryGetInt("missing", OutInt));
    TestFalse(TEXT("tryGet reports wrong type without throwing"), Cache.tryGetInt("bool", OutInt));

    FBeachCacheArray Mixed;
    Mixed.emplace_back(std::int32_t(7));
    Mixed.emplace_back(std::string("mixed"));
    Cache.setArray("mixed", Mixed);

    FBeachCacheMap NestedMap;
    FBeachCacheArray NestedValues;
    NestedValues.emplace_back(1.25);
    NestedValues.emplace_back(9);
    NestedMap.emplace("values", FBeachCacheValue(NestedValues));
    NestedMap.emplace("enabled", FBeachCacheValue(true));
    Cache.setMap("nested", NestedMap);

    const std::optional<FBeachCacheMap> ReadMap = Cache.getMap("nested");
    TestTrue(TEXT("Nested map exists"), ReadMap.has_value());
    TestTrue(TEXT("Nested bool survives"), std::get<bool>(ReadMap->at("enabled").Value));
    const auto& ReadValues = std::get<FBeachCacheArray>(ReadMap->at("values").Value);
    TestEqual(TEXT("Nested vector length"), static_cast<int32>(ReadValues.size()), 2);
    TestTrue(TEXT("Nested double survives"), FMath::IsNearlyEqual(std::get<double>(ReadValues[0].Value), 1.25));
    TestEqual(TEXT("Nested int survives"), std::get<std::int32_t>(ReadValues[1].Value), 9);

    FBeachCacheData Copy = Cache;
    Copy.setInt("int", 99);
    TestEqual(TEXT("Copy owns independent value"), Cache.getInt("int"), 17);
    TestEqual(TEXT("Copy changed"), Copy.getInt("int"), 99);

    TestTrue(TEXT("Remove existing key"), Copy.remove("int"));
    TestFalse(TEXT("Removed key is gone"), Copy.contains("int"));
    TestFalse(TEXT("Removing absent key fails"), Copy.remove("int"));

    Copy.clear();
    TestTrue(TEXT("Clear empties cache"), Copy.isEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBeachDataLifecycleTest,
    "Beach.Framework.DataLifecycle",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FBeachDataLifecycleTest::RunTest(const FString& Parameters)
{
    TArray<TUniquePtr<FBeachEnemyConfig>> ConfigObjects = FBeachEnemyConfig::CreateDefaultConfigs();
    TestEqual(TEXT("Default enemy config count"), ConfigObjects.Num(), 5);

    TArray<const FBeachEnemyConfig*> ConfigPointers = MakeConfigPointers(ConfigObjects);
    TBeachDataHandler<FBeachLifecycleTestData> Handler;
    TestTrue(TEXT("Handler initializes"), Handler.Initialize(ConfigPointers));
    TestEqual(TEXT("Registered config count"), Handler.NumConfigs(), 5);
    TestNull(TEXT("Unknown config returns no data"), Handler.CreateData(FName(TEXT("Enemy.Unknown"))).Pin().Get());

    FBeachLifecycleTestData::Trace.Reset();
    FBeachLifecycleTestData::bConfigWasBoundInInitialize = false;
    FBeachLifecycleTestData::DestroyCalls = 0;

    TBeachDataHandle<FBeachLifecycleTestData> Data = Handler.CreateData(FName(TEXT("Enemy.Soldier")));
    TestTrue(TEXT("Valid config creates data"), Data.IsValid());
    TestTrue(TEXT("Config is bound before Initialize"), FBeachLifecycleTestData::bConfigWasBoundInInitialize);
    TestTrue(TEXT("Initialize uses the typed config"), Data->config == ConfigPointers[0]);
    TestEqual(TEXT("First runtime id"), Data->GetId(), 1);
    TestTrue(TEXT("New data receives a stable GUID"), Data->GetGuid().IsValid());
    TestEqual(TEXT("Empty-cache load order"), FString::Join(FBeachLifecycleTestData::Trace, TEXT(",")), FString(TEXT("Initialize,ReloadDataByConfig,UpdateValue")));
    TestTrue(TEXT("Config values loaded before UpdateValue"), FMath::IsNearlyEqual(Data->Value, Data->config->MaxHealth));
    TestTrue(TEXT("Derived structure rebuilt after load"), FMath::IsNearlyEqual(Data->BuiltValue, Data->Value * 2.f));
    int32 DestroyedEventCount = 0;
    bool bWeakValidDuringDestroyEvent = false;
    Data->OnDestroyedEvent.AddLambda([&DestroyedEventCount, &bWeakValidDuringDestroyEvent, &Data]
    {
        ++DestroyedEventCount;
        bWeakValidDuringDestroyEvent = Data.IsValid();
    });

    const FBeachCacheData SavedCache = Data->ToCacheData();
    TestTrue(TEXT("Exported cache has Value"), SavedCache.contains("Value"));
    TestTrue(TEXT("Exported cache value"), FMath::IsNearlyEqual(SavedCache.getDouble("Value"), 68.0));

    FBeachLifecycleTestData::Trace.Reset();
    const FGuid RestoredGuid = FGuid::NewGuid();
    FBeachCacheData SavedWithValue = SavedCache;
    SavedWithValue.setDouble("Value", 12.5);
    TBeachDataHandle<FBeachLifecycleTestData> Restored = Handler.CreateData(FName(TEXT("Enemy.Runner")), RestoredGuid, &SavedWithValue);
    TestTrue(TEXT("Saved data is restored"), Restored.IsValid());
    TestTrue(TEXT("Restored guid is preserved"), Restored->GetGuid() == RestoredGuid);
    TestEqual(TEXT("Restored runtime id is new"), Restored->GetId(), 2);
    TestEqual(TEXT("Saved-cache load order"), FString::Join(FBeachLifecycleTestData::Trace, TEXT(",")), FString(TEXT("Initialize,ReloadDataByConfig,ReloadDataByData,UpdateValue")));
    TestTrue(TEXT("Saved value overrides config default"), FMath::IsNearlyEqual(Restored->Value, 12.5f));
    TestTrue(TEXT("Derived structure uses restored value"), FMath::IsNearlyEqual(Restored->BuiltValue, 25.f));

    TestNull(TEXT("Duplicate active GUID is rejected"), Handler.CreateData(FName(TEXT("Enemy.Soldier")), RestoredGuid, &SavedWithValue).Pin().Get());

    FBeachLifecycleTestData::Trace.Reset();
    TestTrue(TEXT("Handler reload via public entry succeeds"), Handler.ReloadData(Restored, SavedCache));
    TestEqual(TEXT("Handler reload does not call Initialize"), FString::Join(FBeachLifecycleTestData::Trace, TEXT(",")), FString(TEXT("ReloadDataByConfig,ReloadDataByData,UpdateValue")));
    TestTrue(TEXT("Reload restores exported value"), FMath::IsNearlyEqual(Restored->Value, 68.f));

    FBeachLifecycleTestData::Trace.Reset();
    Handler.DestroyData(Restored);
    TestFalse(TEXT("Destroy releases restored data"), Restored.IsValid());
    TestEqual(TEXT("Destroy calls OnDestroy exactly once"), FBeachLifecycleTestData::DestroyCalls, 1);
    TestEqual(TEXT("Destroy trace"), FString::Join(FBeachLifecycleTestData::Trace, TEXT(",")), FString(TEXT("OnDestroy")));
    TestEqual(TEXT("Destroyed GUID is released"), Handler.NumActiveData(), 1);
    Handler.DestroyData(Restored);
    TestEqual(TEXT("Second destroy is a no-op"), FBeachLifecycleTestData::DestroyCalls, 1);

    TBeachDataHandle<FBeachLifecycleTestData> ReusedGuid = Handler.CreateData(FName(TEXT("Enemy.Ant")), RestoredGuid);
    TestTrue(TEXT("Released GUID can be restored again"), ReusedGuid.IsValid());
    TestEqual(TEXT("Three total ids were assigned"), ReusedGuid->GetId(), 3);

    FGuid OutlivingExternalHandleGuid;
    {
        const TBeachDataHandle<FBeachLifecycleTestData> Scoped = Handler.CreateData(FName(TEXT("Enemy.Spider")));
        OutlivingExternalHandleGuid = Scoped->GetGuid();
        TestTrue(TEXT("Caller receives a valid weak handle"), Scoped.IsValid());
    }
    TestTrue(TEXT("Handler keeps data alive after external handle leaves scope"), Handler.FindData(OutlivingExternalHandleGuid).IsValid());
    TestTrue(TEXT("Handler owns data lookup after weak handle reset"), Handler.DestroyData(OutlivingExternalHandleGuid));
    TestFalse(TEXT("External weak handle expires after handler destroys data"), Handler.FindData(OutlivingExternalHandleGuid).IsValid());

    TestFalse(TEXT("Handler refuses deinitialize while data is active"), Handler.Deinitialize());
    TestTrue(TEXT("Failed deinitialize keeps handler usable"), Handler.IsInitialized());
    Handler.DestroyData(ReusedGuid);
    Handler.DestroyData(Data);
    TestEqual(TEXT("OnDestroy broadcasts the destroyed event once"), DestroyedEventCount, 1);
    TestTrue(TEXT("Weak handle stays valid while OnDestroy listeners run"), bWeakValidDuringDestroyEvent);
    TestFalse(TEXT("External weak handle expires after handler releases the object"), Data.IsValid());
    TestTrue(TEXT("Handler deinitializes after all data is emptied"), Handler.Deinitialize());
    TestFalse(TEXT("Handler stops accepting data after deinitialize"), Handler.IsInitialized());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBeachEnemyDataEventTest,
    "Beach.Framework.EnemyDataEvent",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FBeachEnemyDataEventTest::RunTest(const FString& Parameters)
{
    TArray<TUniquePtr<FBeachEnemyConfig>> ConfigObjects = FBeachEnemyConfig::CreateDefaultConfigs();
    TArray<const FBeachEnemyConfig*> ConfigPointers = MakeConfigPointers(ConfigObjects);

    TBeachEnemyDataHandler Handler;
    TestTrue(TEXT("Enemy handler initializes"), Handler.Initialize(ConfigPointers));

    TBeachDataHandle<TBeachEnemyData> Enemy = Handler.CreateData(FName(TEXT("Enemy.Soldier")));
    TestTrue(TEXT("Enemy data is created"), Enemy.IsValid());
    TestTrue(TEXT("Base health comes from Config"), FMath::IsNearlyEqual(Enemy->GetHp(), 68.f));
    TestTrue(TEXT("Base speed comes from Config"), FMath::IsNearlyEqual(Enemy->GetRuntimeSpeed(), 215.f));

    int32 EventCount = 0;
    float LastOldHealth = 0.f;
    float LastNewHealth = 0.f;
    const FDelegateHandle Handle = Enemy->OnHealthChangedEvent.AddLambda(
        [&EventCount, &LastOldHealth, &LastNewHealth](float OldHealth, float NewHealth)
        {
            ++EventCount;
            LastOldHealth = OldHealth;
            LastNewHealth = NewHealth;
        });

    TestFalse(TEXT("Non-lethal damage leaves enemy alive"), Enemy->ApplyDamage(18.f));
    TestEqual(TEXT("One health event after damage"), EventCount, 1);
    TestTrue(TEXT("Event old health is correct"), FMath::IsNearlyEqual(LastOldHealth, 68.f));
    TestTrue(TEXT("Event new health is correct"), FMath::IsNearlyEqual(LastNewHealth, 50.f));
    TestFalse(TEXT("Damage event is not a death"), Enemy->IsDead());

    Enemy->OnHealthChangedEvent.Remove(Handle);
    TestTrue(TEXT("Lethal damage reports death"), Enemy->ApplyDamage(50.f));
    TestEqual(TEXT("Unsubscribed listener receives nothing"), EventCount, 1);
    TestTrue(TEXT("Health never drops below zero"), FMath::IsNearlyZero(Enemy->GetHp()));
    TestTrue(TEXT("Regular enemy cache export is empty"), Enemy->ToCacheData().isEmpty());

    Handler.DestroyData(Enemy);
    TestFalse(TEXT("Enemy data is released"), Enemy.IsValid());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBeachEnemyDataResolutionTest,
    "Beach.Framework.EnemyDataResolution",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FBeachEnemyDataResolutionTest::RunTest(const FString& Parameters)
{
    TArray<TUniquePtr<FBeachEnemyConfig>> ConfigObjects = FBeachEnemyConfig::CreateDefaultConfigs();
    TArray<const FBeachEnemyConfig*> ConfigPointers = MakeConfigPointers(ConfigObjects);
    TBeachEnemyDataHandler Handler;
    TestTrue(TEXT("Enemy handler initializes"), Handler.Initialize(ConfigPointers));

    TBeachDataHandle<TBeachEnemyData> Enemy = Handler.CreateData(FName(TEXT("Enemy.Dragonfly")));
    TestTrue(TEXT("Dragonfly data is created"), Enemy.IsValid());

    Enemy->ConfigureRuntimeStats(135.f, 385.f, 19.f);
    TestTrue(TEXT("Scaled max health is applied"), FMath::IsNearlyEqual(Enemy->GetMaxHp(), 135.f));
    TestTrue(TEXT("Scaled health starts full"), FMath::IsNearlyEqual(Enemy->GetHp(), 135.f));
    TestTrue(TEXT("Scaled speed is applied"), FMath::IsNearlyEqual(Enemy->GetRuntimeSpeed(), 385.f));
    TestTrue(TEXT("Scaled damage is applied"), FMath::IsNearlyEqual(Enemy->GetContactDamage(), 19.f));

    FBeachTimerConfig WebTimerConfig(BeachConfigIds::TimerRuntime);
    TBeachTimerDataHandler WebTimers;
    TestTrue(TEXT("Web cooldown timer handler initializes"), WebTimers.Initialize({&WebTimerConfig}));
    FBeachFakeTimeProvider WebClock;
    WebClock.Current = FBeachDateTime::FromMilliseconds(10000);
    WebTimers.SetTimeProvider(&WebClock);
    Enemy->SetWebCooldownTimer(WebTimers.CreateTimer(FBeachDateTime::FromSeconds(2.7f), false));
    TestTrue(TEXT("Web cooldown timer is stored in enemy data"), Enemy->HasActiveWebCooldown());
    TestFalse(TEXT("Web request is rejected while cooldown timer lives"), Enemy->TryBeginWebRequest());
    WebTimers.Tick(3.f, false);
    TestFalse(TEXT("Expired cooldown timer handle is released"), Enemy->HasActiveWebCooldown());
    TestTrue(TEXT("Web request is allowed after timer expiry"), Enemy->TryBeginWebRequest());
    TestTrue(TEXT("Web request is marked pending"), Enemy->IsWebRequestPending());
    TestFalse(TEXT("Duplicate web request is rejected while pending"), Enemy->TryBeginWebRequest());
    Enemy->SetWebCooldownTimer(WebTimers.CreateTimer(FBeachDateTime::FromSeconds(3.5f), false));
    TestFalse(TEXT("Confirmed web cast clears pending state"), Enemy->IsWebRequestPending());
    TestTrue(TEXT("Confirmed web cast schedules next cooldown timer"), Enemy->HasActiveWebCooldown());
    WebTimers.Tick(3.6f, false);
    TestTrue(TEXT("Web can request again after confirmed cooldown"), Enemy->TryBeginWebRequest());
    Enemy->ClearPendingWebRequest();
    TestFalse(TEXT("Declined web cast clears pending state"), Enemy->IsWebRequestPending());

    Enemy->MarkResolved(false);
    TestTrue(TEXT("Arrival resolution is recorded"), Enemy->IsResolved());
    TestFalse(TEXT("An arrived enemy was not killed"), Enemy->IsDead());
    TestFalse(TEXT("Resolved data ignores further damage"), Enemy->ApplyDamage(50.f));
    TestTrue(TEXT("Ignored damage leaves health unchanged"), FMath::IsNearlyEqual(Enemy->GetHp(), 135.f));

    Enemy->ConfigureRuntimeStats(115.f, 340.f, 17.f);
    TestFalse(TEXT("New encounter snapshot resets resolved state"), Enemy->IsResolved());
    Enemy->MarkResolved(true);
    TestTrue(TEXT("Kill resolution forces zero health"), FMath::IsNearlyZero(Enemy->GetHp()));
    TestTrue(TEXT("Kill resolution marks dead"), Enemy->IsDead());

    Handler.DestroyData(Enemy);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBeachStorageManagerTest,
    "Beach.Framework.StorageManager",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FBeachStorageManagerTest::RunTest(const FString& Parameters)
{
    FBeachTestStorageBackend Backend;
    FBeachStorageManager Manager;
    TestTrue(TEXT("Storage manager initializes"), Manager.Initialize(&Backend));
    TestEqual(TEXT("Load is attempted once"), Backend.LoadCalls, 1);

    const FGuid GuidA = FGuid::NewGuid();
    const FGuid GuidB = FGuid::NewGuid();
    TestTrue(TEXT("Queue first A"), Manager.QueueSave(MakeStorageRecord(GuidA, 10)));
    TestTrue(TEXT("Queue second A"), Manager.QueueSave(MakeStorageRecord(GuidA, 20)));
    TestTrue(TEXT("Queue B"), Manager.QueueSave(MakeStorageRecord(GuidB, 30)));
    TestTrue(TEXT("Delete B later in same frame"), Manager.QueueDelete(GuidB));
    TestEqual(TEXT("Pending is deduplicated by GUID"), Manager.NumPendingChanges(), 2);
    TestNull(TEXT("Shadow is unchanged before EndFrame"), Manager.FindSaved(GuidA));
    TestEqual(TEXT("No disk write before EndFrame"), Backend.SaveCalls, 0);

    Manager.EndFrame();
    TestEqual(TEXT("Pending is consumed by EndFrame"), Manager.NumPendingChanges(), 0);
    TestEqual(TEXT("One frame commit occurred"), Manager.GetCommitCount(), 1);
    TestEqual(TEXT("Memory commit does not write disk"), Backend.SaveCalls, 0);
    TestTrue(TEXT("Dirty for disk after memory commit"), Manager.IsDirtyForDisk());
    const FBeachStorageRecord* SavedA = Manager.FindSaved(GuidA);
    TestTrue(TEXT("A is committed in memory"), SavedA != nullptr);
    TestEqual(TEXT("Last queued snapshot wins"), SavedA != nullptr ? SavedA->CacheData.getInt("value") : -1, 20);
    TestNull(TEXT("Deleted pending B never enters shadow"), Manager.FindSaved(GuidB));

    TestTrue(TEXT("Flush succeeds"), Manager.FlushToDisk());
    TestEqual(TEXT("Disk write occurs once"), Backend.SaveCalls, 1);
    TestFalse(TEXT("Successful flush clears dirty"), Manager.IsDirtyForDisk());
    TestEqual(TEXT("Backend contains committed A only"), Backend.StoredRecords.Num(), 1);
    TestTrue(TEXT("Flush without changes skips backend"), Manager.FlushToDisk());
    TestEqual(TEXT("Second flush does not write"), Backend.SaveCalls, 1);

    TestTrue(TEXT("Delete existing A"), Manager.QueueDelete(GuidA));
    Manager.EndFrame();
    TestNull(TEXT("Delete removes A from memory"), Manager.FindSaved(GuidA));
    TestTrue(TEXT("Dirty after delete"), Manager.IsDirtyForDisk());
    TestTrue(TEXT("Delete flush succeeds"), Manager.FlushToDisk());
    TestEqual(TEXT("Backend record removed"), Backend.StoredRecords.Num(), 0);
    TestEqual(TEXT("Second disk write occurred"), Backend.SaveCalls, 2);

    const FGuid GuidC = FGuid::NewGuid();
    TestTrue(TEXT("Queue C"), Manager.QueueSave(MakeStorageRecord(GuidC, 40)));
    Manager.EndFrame();
    Backend.bFailSave = true;
    TestFalse(TEXT("Failed disk flush returns false"), Manager.FlushToDisk());
    TestTrue(TEXT("Failed flush remains dirty"), Manager.IsDirtyForDisk());
    TestTrue(TEXT("Memory shadow survives failed disk write"), Manager.FindSaved(GuidC) != nullptr);
    Backend.bFailSave = false;
    TestTrue(TEXT("Retry succeeds"), Manager.FlushToDisk());
    TestFalse(TEXT("Successful retry clears dirty"), Manager.IsDirtyForDisk());
    TestEqual(TEXT("Backend has C after retry"), Backend.StoredRecords.Num(), 1);

    FBeachStorageManager LoadedManager;
    TestTrue(TEXT("Manager can load backend records"), LoadedManager.Initialize(&Backend));
    TestTrue(TEXT("Loaded record is found"), LoadedManager.FindSaved(GuidC) != nullptr);
    FBeachCacheData LoadedCache;
    TestTrue(TEXT("Loaded cache can be read"), LoadedManager.TryGetCache(GuidC, LoadedCache));
    TestEqual(TEXT("Loaded cache value"), LoadedCache.getInt("value"), 40);
    TestFalse(TEXT("Loaded manager starts clean"), LoadedManager.IsDirtyForDisk());

    Backend.bFailLoad = true;
    FBeachStorageManager FailedLoadManager;
    TestFalse(TEXT("Failed backend load fails initialization"), FailedLoadManager.Initialize(&Backend));
    TestFalse(TEXT("Failed manager is not usable"), FailedLoadManager.IsInitialized());

    TArray<TUniquePtr<FBeachEnemyConfig>> ConfigObjects = FBeachEnemyConfig::CreateDefaultConfigs();
    TArray<const FBeachEnemyConfig*> ConfigPointers = MakeConfigPointers(ConfigObjects);
    TBeachEnemyDataHandler DataHandler;
    TestTrue(TEXT("Data handler initializes"), DataHandler.Initialize(ConfigPointers));
    TBeachDataHandle<TBeachEnemyData> Enemy = DataHandler.CreateData(FName(TEXT("Enemy.Soldier")));
    TestTrue(TEXT("Data queues through template wrapper"), Manager.QueueData(FName(TEXT("Enemy")), *Enemy.Pin()));
    Manager.EndFrame();
    const FBeachStorageRecord* EnemyRecord = Manager.FindSaved(Enemy->GetGuid());
    TestTrue(TEXT("Queued data is found by its stable GUID"), EnemyRecord != nullptr);
    TestTrue(TEXT("Queued config id is recorded"), EnemyRecord != nullptr && EnemyRecord->ConfigId == FName(TEXT("Enemy.Soldier")));
    DataHandler.DestroyData(Enemy);

    Manager.Shutdown();
    TestFalse(TEXT("Manager can be shut down"), Manager.IsInitialized());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBeachCombatDataTest,
    "Beach.Framework.CombatData",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FBeachCombatDataTest::RunTest(const FString& Parameters)
{
    TUniquePtr<FBeachProjectileConfig> ProjectileConfigObject = FBeachProjectileConfig::CreateDefaultConfig();
    TUniquePtr<FBeachTurretConfig> TurretConfigObject = FBeachTurretConfig::CreateDefaultConfig(ProjectileConfigObject.Get());
    TestTrue(TEXT("Turret config references projectile config"), TurretConfigObject->ProjectileConfig == ProjectileConfigObject.Get());
    TestTrue(TEXT("Projectile pointer is const config only"), std::is_const_v<std::remove_pointer_t<decltype(FBeachTurretConfig::ProjectileConfig)>>);

    TBeachProjectileDataHandler ProjectileHandler;
    const TArray<const FBeachProjectileConfig*> ProjectileConfigs{ProjectileConfigObject.Get()};
    TestTrue(TEXT("Projectile handler initializes"), ProjectileHandler.Initialize(ProjectileConfigs));
    TBeachDataHandle<TBeachProjectileData> Projectile = ProjectileHandler.CreateData(BeachConfigIds::ProjectilePlayerCannon);
    TestTrue(TEXT("Projectile data is created"), Projectile.IsValid());
    TestTrue(TEXT("Projectile base damage is loaded"), FMath::IsNearlyEqual(Projectile->GetDamage(), 34.f));
    TestFalse(TEXT("New projectile is unresolved"), Projectile->IsResolved());
    Projectile->ScaleDamage(1.5f);
    TestTrue(TEXT("Damage multiplier is applied in Data"), FMath::IsNearlyEqual(Projectile->GetDamage(), 51.f));
    Projectile->MarkResolved();
    TestTrue(TEXT("Projectile resolution is stored in Data"), Projectile->IsResolved());
    TestTrue(TEXT("Projectile cache export is empty"), Projectile->ToCacheData().isEmpty());
    ProjectileHandler.DestroyData(Projectile);
    TestFalse(TEXT("Projectile data is released"), Projectile.IsValid());

    TBeachTurretDataHandler TurretHandler;
    const TArray<const FBeachTurretConfig*> TurretConfigs{TurretConfigObject.Get()};
    TestTrue(TEXT("Turret handler initializes"), TurretHandler.Initialize(TurretConfigs));
    TBeachDataHandle<TBeachTurretData> Turret = TurretHandler.CreateData(BeachConfigIds::TurretPlayer);
    TestTrue(TEXT("Turret data is created"), Turret.IsValid());
    TestTrue(TEXT("Default sensitivity comes from config"), FMath::IsNearlyEqual(Turret->GetSensitivity(), 0.55f));
    TestTrue(TEXT("Initial shot is ready"), Turret->IsShotReady());
    FBeachTimerConfig TimerConfig(BeachConfigIds::TimerRuntime);
    FBeachFakeTimeProvider CooldownClock;
    CooldownClock.Current = FBeachDateTime::FromMilliseconds(10000);
    TBeachTimerDataHandler CooldownHandler;
    TestTrue(TEXT("Cooldown timer handler initializes"), CooldownHandler.Initialize({&TimerConfig}));
    CooldownHandler.SetTimeProvider(&CooldownClock);
    const TBeachDataHandle<TBeachTimerData> Cooldown = CooldownHandler.CreateTimer(Turret->config->FireInterval, false);
    Turret->SetFireCooldownTimer(Cooldown);
    TestFalse(TEXT("Shot cooldown timer blocks fire"), Turret->IsShotReady());
    CooldownHandler.Tick(0.1f, false);
    TestFalse(TEXT("Cooldown still blocks before expiry"), Turret->IsShotReady());
    CooldownHandler.Tick(0.1f, false);
    TestTrue(TEXT("Cooldown timer expiry releases shot"), Turret->IsShotReady());

    Turret->SetSensitivity(0.9f);
    Turret->SetZoom(true);
    const FVector2D ZoomedGroundAim = Turret->ApplyAimDelta(FVector2D(1000.f, 1000.f), 80.f, 25.f, false);
    TestTrue(TEXT("Ground yaw limit is enforced"), FMath::IsNearlyEqual(ZoomedGroundAim.X, 85.f));
    TestTrue(TEXT("Ground pitch limit is enforced"), FMath::IsNearlyEqual(ZoomedGroundAim.Y, 30.f));
    Turret->SetZoom(false);
    Turret->SetSensitivity(5.f);
    TestTrue(TEXT("Sensitivity upper bound is enforced"), FMath::IsNearlyEqual(Turret->GetSensitivity(), 1.2f));
    const FVector2D AirAim = Turret->ApplyAimDelta(FVector2D(0.f, 100.f), 0.f, 70.f, true);
    TestTrue(TEXT("Air pitch limit is enforced"), FMath::IsNearlyEqual(AirAim.Y, 75.f));

    TestTrue(TEXT("Turret cache export is empty"), Turret->ToCacheData().isEmpty());
    TurretHandler.DestroyData(Turret);
    TestFalse(TEXT("Turret data is released"), Turret.IsValid());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBeachCampaignDataTest,
    "Beach.Framework.CampaignData",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FBeachCampaignDataTest::RunTest(const FString& Parameters)
{
    TArray<TUniquePtr<FBeachEnemyConfig>> EnemyConfigObjects = FBeachEnemyConfig::CreateDefaultConfigs();
    TArray<const FBeachEnemyConfig*> EnemyConfigs;
    for (const TUniquePtr<FBeachEnemyConfig>& Enemy : EnemyConfigObjects)
    {
        EnemyConfigs.Add(Enemy.Get());
    }
    TUniquePtr<FBeachCampaignConfig> ConfigObject = FBeachCampaignConfig::CreateDefaultConfig(EnemyConfigs);
    TestTrue(TEXT("Default campaign config builds from enemy configs"), ConfigObject.IsValid());
    TestEqual(TEXT("Campaign defines three stages"), ConfigObject->Stages.Num(), 3);
    const FBeachStageConfig* StageOne = ConfigObject->GetStage(1);
    const FBeachStageConfig* StageTwo = ConfigObject->GetStage(2);
    const FBeachStageConfig* StageThree = ConfigObject->GetStage(3);
    TestTrue(TEXT("Stages are addressable by number"), StageOne && StageTwo && StageThree);
    TestEqual(TEXT("Stage one has two ground waves"), StageOne->GroundWaves.Num(), 2);
    TestEqual(TEXT("Stage one ground wave one count"), StageOne->GroundWaves[0].GetEnemyCount(), 6);
    TestEqual(TEXT("Stage one ground wave two count"), StageOne->GroundWaves[1].GetEnemyCount(), 7);
    TestEqual(TEXT("Stage one air wave count"), StageOne->AirWaves.Num(), 1);
    TestEqual(TEXT("Stage two air waves"), StageTwo->AirWaves.Num(), 2);
    TestEqual(TEXT("Stage two second air wave recipe count"), StageTwo->AirWaves[1].GetEnemyCount(), 8);
    TestEqual(TEXT("Stage three ground waves"), StageThree->GroundWaves.Num(), 3);
    TestEqual(TEXT("Stage three last ground wave count"), StageThree->GroundWaves[2].GetEnemyCount(), 12);
    int32 TotalEnemies = 0;
    for (const FBeachStageConfig& Stage : ConfigObject->Stages)
    {
        for (const FBeachWaveConfig& Wave : Stage.GroundWaves) TotalEnemies += Wave.GetEnemyCount();
        for (const FBeachWaveConfig& Wave : Stage.AirWaves) TotalEnemies += Wave.GetEnemyCount();
    }
    TestEqual(TEXT("Explicit campaign recipe contains all 83 enemies"), TotalEnemies, 83);

    const FBeachEnemyConfig* Dragonfly = nullptr;
    const FBeachEnemyConfig* Spider = nullptr;
    for (const FBeachEnemyConfig* Enemy : EnemyConfigs)
    {
        if (Enemy->GetConfigId() == FName(TEXT("Enemy.Dragonfly"))) Dragonfly = Enemy;
        if (Enemy->GetConfigId() == FName(TEXT("Enemy.Spider"))) Spider = Enemy;
    }
    TestTrue(TEXT("Dragonfly config exists"), Dragonfly != nullptr);
    TestTrue(TEXT("Air wave scales health from config"), FMath::IsNearlyEqual(Dragonfly->MaxHealth * StageTwo->AirWaves[0].HealthMultiplier, 115.f));
    TestTrue(TEXT("Air wave scales speed from config"), FMath::IsNearlyEqual(Dragonfly->MoveSpeed * StageTwo->AirWaves[0].SpeedMultiplier, 340.f));
    TestTrue(TEXT("Air wave scales damage from config"), FMath::IsNearlyEqual(Dragonfly->ContactDamage * StageTwo->AirWaves[0].DamageMultiplier, 17.f));
    TestTrue(TEXT("Spider web cooldown lives on enemy config"), Spider && Spider->WebInterval == FBeachDateTime::FromMilliseconds(3500) && Spider->WebRetryDelay == FBeachDateTime::FromMilliseconds(100));
    const FBeachEnemyPresentationConfig EnemyPresentation;
    TestTrue(TEXT("Spider webshot flight tuning lives on presentation config"),
        FMath::IsNearlyEqual(EnemyPresentation.WebRange, 2100.f)
        && FMath::IsNearlyEqual(EnemyPresentation.WebProjectileSpeed, 680.f)
        && FMath::IsNearlyEqual(EnemyPresentation.WebImpactMargin, 110.f));
    TestTrue(TEXT("Ground wave interval comes from wave config"), StageOne->GroundWaves[0].SpawnInterval == FBeachDateTime::FromMilliseconds(1520));
    TestTrue(TEXT("Air wave interval comes from wave config"), StageOne->AirWaves[0].SpawnInterval == FBeachDateTime::FromMilliseconds(2150));
    const FBeachSpawnPresentationConfig SpawnConfig = FBeachSpawnPresentationConfig::CreateDefault();
    TestEqual(TEXT("Spawn lane table is presentation-config-owned"), SpawnConfig.LaneOffsets.Num(), 5);
    TestTrue(TEXT("Recovery tuning is presentation-config-owned"), FMath::IsNearlyEqual(SpawnConfig.RecoverMinDistance, 650.f));
    const FBeachWavePresentationConfig* GroundLayout = SpawnConfig.GetWaveLayout(1, false, 1);
    const FBeachWavePresentationConfig* AirLayout = SpawnConfig.GetWaveLayout(2, true, 2);
    TestTrue(TEXT("Ground wave layout comes from presentation config"),
        GroundLayout && FMath::IsNearlyEqual(GroundLayout->SpawnDistance, 2200.f));
    TestTrue(TEXT("Air wave layout comes from presentation config"),
        AirLayout && FMath::IsNearlyEqual(AirLayout->SpawnDistance, 3100.f)
        && FMath::IsNearlyEqual(AirLayout->HeightSpread, 220.f)
        && FMath::IsNearlyEqual(AirLayout->LaneScale, 1.9f));

    TBeachCampaignDataHandler Handler;
    const TArray<const FBeachCampaignConfig*> Configs{ConfigObject.Get()};
    TestTrue(TEXT("Campaign handler initializes"), Handler.Initialize(Configs));

    TBeachDataHandle<TBeachCampaignData> Data = Handler.CreateData(BeachConfigIds::CampaignDefault);
    TestTrue(TEXT("Campaign data is created"), Data.IsValid());
    int32 CampaignChangedEvents = 0;
    int32 CampaignDestroyedEvents = 0;
    Data->OnChangedEvent.AddLambda([&CampaignChangedEvents] { ++CampaignChangedEvents; });
    Data->OnDestroyedEvent.AddLambda([&CampaignDestroyedEvents] { ++CampaignDestroyedEvents; });
    TestTrue(TEXT("Campaign starts at full base health"), FMath::IsNearlyEqual(Data->GetHealth(), 100.f));
    TestEqual(TEXT("Campaign starts with zero kills"), Data->GetKills(), 0);
    TestEqual(TEXT("Campaign starts at stage one"), Data->GetStage(), 1);
    TestEqual(TEXT("Campaign starts with two ground waves"), Data->GetTotalWaves(), 2);
    TestFalse(TEXT("Campaign starts inactive"), Data->IsCombatActive());
    TestFalse(TEXT("Campaign starts in ground mode"), Data->IsAirCombat());

    FBeachTimerConfig WaveTimerConfig(BeachConfigIds::TimerRuntime);
    FBeachFakeTimeProvider WaveClock;
    WaveClock.Current = FBeachDateTime::FromMilliseconds(10000);
    TBeachTimerDataHandler WaveTimers;
    TestTrue(TEXT("Wave timer handler initializes"), WaveTimers.Initialize({&WaveTimerConfig}));
    WaveTimers.SetTimeProvider(&WaveClock);
    Data->StartCombat();
    TestTrue(TEXT("StartCombat activates combat"), Data->IsCombatActive());
    Data->SetWaveTimer(WaveTimers.CreateTimer(ConfigObject->CombatStartDelay, false));
    TestTrue(TEXT("Combat start delay becomes a timer"),
        Data->HasWaveTimer() && Data->GetWaveTimer().Pin()->GetTotalTime() == FBeachDateTime::FromMilliseconds(3000));
    Data->StartNextWave(6);
    TestEqual(TEXT("Wave counter advances"), Data->GetWave(), 1);
    TestEqual(TEXT("Wave remaining count is set"), Data->GetRemaining(), 6);
    TestTrue(TEXT("Current stage resolves to its config"), Data->GetStageConfig() == StageOne);
    TestTrue(TEXT("Current wave resolves to its configured recipe"), Data->GetWaveConfig() == &StageOne->GroundWaves[0]);
    Data->RegisterSpawnedEnemy();
    TestEqual(TEXT("Spawn increments active count"), Data->GetActiveEnemies(), 1);
    TestEqual(TEXT("Spawn decrements remaining count"), Data->GetRemaining(), 5);
    Data->RegisterLostEnemy();
    TestEqual(TEXT("Lost enemy returns to remaining"), Data->GetRemaining(), 6);
    TestEqual(TEXT("Lost enemy leaves active roster"), Data->GetActiveEnemies(), 0);

    Data->SetEnemyCounts(1, 0);
    Data->RecordResolvedEnemy(false, 30.f);
    TestTrue(TEXT("Arriving enemy damages base"), FMath::IsNearlyEqual(Data->GetHealth(), 70.f));
    TestEqual(TEXT("Arrival does not count as a kill"), Data->GetKills(), 0);
    Data->RecordResolvedEnemy(true, 0.f);
    TestEqual(TEXT("Killed enemy increments kill count"), Data->GetKills(), 1);
    Data->ScheduleNextWave();
    Data->SetWaveTimer(WaveTimers.CreateTimer(ConfigObject->WaveIntermissionDelay, false));
    TestTrue(TEXT("Wave intermission becomes a timer"),
        Data->HasWaveTimer() && Data->GetWaveTimer().Pin()->GetTotalTime() == FBeachDateTime::FromMilliseconds(3500));
    Data->Heal(50.f);
    TestTrue(TEXT("Heal is clamped to max health"), FMath::IsNearlyEqual(Data->GetHealth(), 100.f));
    Data->SetEnemyCounts(1, 0);
    Data->RecordResolvedEnemy(false, 30.f);
    TestTrue(TEXT("Base can be damaged down before air phase"), FMath::IsNearlyEqual(Data->GetHealth(), 70.f));

    Data->EndCombat();
    TestFalse(TEXT("EndCombat deactivates combat"), Data->IsCombatActive());
    Data->BeginAirPhase();
    Data->SetWaveTimer(WaveTimers.CreateTimer(ConfigObject->CombatStartDelay, false));
    TestTrue(TEXT("Air phase activates air combat"), Data->IsAirCombat() && Data->IsCombatActive());
    TestEqual(TEXT("First air phase has one wave"), Data->GetTotalWaves(), 1);
    TestEqual(TEXT("Air phase resets wave counter"), Data->GetWave(), 0);
    TestTrue(TEXT("Air phase resets wave countdown"),
        Data->HasWaveTimer() && Data->GetWaveTimer().Pin()->GetTotalTime() == FBeachDateTime::FromMilliseconds(3000));
    TestEqual(TEXT("Kills survive phase transition"), Data->GetKills(), 1);

    Data->AdvanceAfterAirPhase();
    TestFalse(TEXT("After air phase returns to ground"), Data->IsAirCombat());
    TestEqual(TEXT("Air clear advances the stage"), Data->GetStage(), 2);
    TestEqual(TEXT("Stage two has two ground waves"), Data->GetTotalWaves(), 2);
    TestFalse(TEXT("Landing waits for combat activation"), Data->IsCombatActive());
    TestTrue(TEXT("Air clear repairs hull from config"), FMath::IsNearlyEqual(Data->GetHealth(), 88.f));
    Data->BeginAirPhase();
    TestEqual(TEXT("Second air phase has two waves"), Data->GetTotalWaves(), 2);
    Data->AdvanceAfterAirPhase();
    TestEqual(TEXT("Second air clear advances to stage three"), Data->GetStage(), 3);
    TestEqual(TEXT("Final stage has three ground waves"), Data->GetTotalWaves(), 3);

    Data->MarkFinished(false);
    TestTrue(TEXT("Defeat marks match finished"), Data->IsFinished());
    TestFalse(TEXT("Defeat is not victory"), Data->IsVictory());
    TestFalse(TEXT("Finished match is inactive"), Data->IsCombatActive());
    TestTrue(TEXT("Campaign cache export is empty"), Data->ToCacheData().isEmpty());
    TestTrue(TEXT("Campaign state changes publish its concrete event"), CampaignChangedEvents > 0);

    Handler.DestroyData(Data);
    TestEqual(TEXT("Campaign destroyed event published once"), CampaignDestroyedEvents, 1);
    WaveTimers.DestroyAllData();
    TestTrue(TEXT("Wave timers can deinitialize after cleanup"), WaveTimers.Deinitialize());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBeachSupplyDataTest,
    "Beach.Framework.SupplyData",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FBeachSupplyDataTest::RunTest(const FString& Parameters)
{
    TUniquePtr<FBeachSupplyConfig> ConfigObject = FBeachSupplyConfig::CreateDefaultConfig();
    TBeachSupplyDataHandler Handler;
    const TArray<const FBeachSupplyConfig*> Configs{ConfigObject.Get()};
    TestTrue(TEXT("Supply handler initializes"), Handler.Initialize(Configs));

    TBeachDataHandle<TBeachSupplyData> Data = Handler.CreateData(BeachConfigIds::SupplyBattleBuffs);
    TestTrue(TEXT("Supply data is created"), Data.IsValid());
    int32 SupplyChangedEvents = 0;
    int32 SupplyDestroyedEvents = 0;
    Data->OnChangedEvent.AddLambda([&SupplyChangedEvents] { ++SupplyChangedEvents; });
    Data->OnDestroyedEvent.AddLambda([&SupplyDestroyedEvents] { ++SupplyDestroyedEvents; });
    TestFalse(TEXT("No web debuff initially"), Data->IsWebActive());
    TestFalse(TEXT("No frenzy initially"), Data->IsFrenzyActive());
    TestTrue(TEXT("Neutral fire interval scale"), FMath::IsNearlyEqual(Data->GetFireIntervalScale(), 1.f));
    TestTrue(TEXT("Neutral damage scale"), FMath::IsNearlyEqual(Data->GetRoundDamageScale(), 1.f));

    FBeachTimerConfig SupplyTimerConfig(BeachConfigIds::TimerRuntime);
    FBeachFakeTimeProvider SupplyClock;
    SupplyClock.Current = FBeachDateTime::FromMilliseconds(10000);
    TBeachTimerDataHandler SupplyTimers;
    TestTrue(TEXT("Supply timer handler initializes"), SupplyTimers.Initialize({&SupplyTimerConfig}));
    SupplyTimers.SetTimeProvider(&SupplyClock);
    Data->SetWebTimer(SupplyTimers.CreateTimer(ConfigObject->WebDuration, false));
    TestTrue(TEXT("Web timer comes from supply config duration"),
        Data->GetWebTimer().IsValid()
        && Data->GetWebTimer().Pin()->GetTotalTime() == FBeachDateTime::FromMilliseconds(4000));
    SupplyTimers.Tick(3.f, false);
    TestTrue(TEXT("Web active before timer expiry"), Data->IsWebActive());
    TestTrue(TEXT("Web slows fire interval"), FMath::IsNearlyEqual(Data->GetFireIntervalScale(), 2.4f));
    TestTrue(TEXT("Web does not change damage"), FMath::IsNearlyEqual(Data->GetRoundDamageScale(), 1.f));

    SupplyClock.Current += FBeachDateTime::FromMilliseconds(3000);
    Data->SetMessage(TEXT("蛛网命中"), SupplyTimers.CreateTimer(ConfigObject->MessageDuration, false));
    SupplyTimers.Tick(2.5f, false);
    TestFalse(TEXT("Web weak handle expires when timer data is destroyed"), Data->IsWebActive());
    TestEqual(TEXT("Message remains before its timer expires"), Data->GetSupplyMessage(), FString(TEXT("蛛网命中")));
    TestTrue(TEXT("Message timer still active before expiry"), Data->HasMessage());
    SupplyTimers.Tick(0.2f, false);
    TestFalse(TEXT("Message clears after its timer expires"), Data->HasMessage());

    SupplyClock.Current += FBeachDateTime::FromMilliseconds(2700);
    Data->SetFrenzyTimer(SupplyTimers.CreateTimer(ConfigObject->FrenzyDuration, false));
    TestTrue(TEXT("Frenzy duration comes from config"),
        Data->GetFrenzyTimer().Pin()->GetTotalTime() == FBeachDateTime::FromMilliseconds(10000));
    TestTrue(TEXT("Frenzy speeds fire interval"), FMath::IsNearlyEqual(Data->GetFireIntervalScale(), 0.46f));
    TestTrue(TEXT("Frenzy raises damage"), FMath::IsNearlyEqual(Data->GetRoundDamageScale(), 1.5f));

    Data->SetWebTimer(SupplyTimers.CreateTimer(ConfigObject->WebDuration, false));
    TestTrue(TEXT("Fire scaling composes web and frenzy"), FMath::IsNearlyEqual(Data->GetFireIntervalScale(), 2.4f * 0.46f));
    SupplyTimers.DestroyData(Data->GetWebTimer().GetGuid());
    Data->SetWebTimer({});
    TestFalse(TEXT("Wine-equivalent clear removes web"), Data->IsWebActive());
    TestTrue(TEXT("Clearing web keeps frenzy active"), Data->IsFrenzyActive());
    TestTrue(TEXT("Wine heal value comes from config"), FMath::IsNearlyEqual(Data->GetWineHeal(), 35.f));
    TestTrue(TEXT("Firestorm damage comes from supply config"), FMath::IsNearlyEqual(ConfigObject->FirestormDamage, 190.f));
    TestTrue(TEXT("Bird strike damage comes from supply config"), FMath::IsNearlyEqual(ConfigObject->BirdStrikeDamage, 190.f));
    const FBeachSupplyPresentationConfig SupplyPresentation;
    TestTrue(TEXT("Firestorm radius comes from presentation config"), FMath::IsNearlyEqual(SupplyPresentation.FirestormTargetRadius, 780.f));
    TestTrue(TEXT("Firestorm aim bounds come from presentation config"),
        FMath::IsNearlyEqual(SupplyPresentation.FirestormAimMinDistance, 300.f)
        && FMath::IsNearlyEqual(SupplyPresentation.FirestormAimMaxDistance, 2400.f));
    TestTrue(TEXT("Bird strike radius comes from presentation config"), FMath::IsNearlyEqual(SupplyPresentation.BirdStrikeSearchRadius, 4500.f));
    TestTrue(TEXT("Supply cache export is empty"), Data->ToCacheData().isEmpty());
    TestTrue(TEXT("Supply state changes publish its concrete event"), SupplyChangedEvents > 0);

    Handler.DestroyData(Data);
    TestEqual(TEXT("Supply destroyed event published once"), SupplyDestroyedEvents, 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBeachDateTimeTest,
    "Beach.Framework.DateTime",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FBeachDateTimeTest::RunTest(const FString& Parameters)
{
    const FBeachDateTime Leap = FBeachDateTime::FromCalendar(2024, 2, 29, 23, 59, 59, 999);
    TestEqual(TEXT("Year is the highest calendar component"), Leap.GetYear(), 2024);
    TestEqual(TEXT("Month is preserved"), Leap.GetMonth(), 2);
    TestEqual(TEXT("Day is preserved"), Leap.GetDay(), 29);
    TestEqual(TEXT("Hour is preserved"), Leap.GetHour(), 23);
    TestEqual(TEXT("Minute is preserved"), Leap.GetMinute(), 59);
    TestEqual(TEXT("Second is preserved"), Leap.GetSecond(), 59);
    TestEqual(TEXT("Millisecond is preserved"), Leap.GetMillisecond(), 999);

    const FBeachDateTime Next = Leap + FBeachDateTime::FromMilliseconds(1);
    TestEqual(TEXT("Millisecond addition rolls to next year"), Next.GetYear(), 2024);
    TestEqual(TEXT("Millisecond addition rolls to next month"), Next.GetMonth(), 3);
    TestEqual(TEXT("Millisecond addition rolls to next day"), Next.GetDay(), 1);
    TestEqual(TEXT("Millisecond addition rolls to midnight hour"), Next.GetHour(), 0);
    TestEqual(TEXT("Millisecond addition clears minute"), Next.GetMinute(), 0);
    TestEqual(TEXT("Millisecond addition clears second"), Next.GetSecond(), 0);
    TestEqual(TEXT("Millisecond addition clears millisecond"), Next.GetMillisecond(), 0);

    const FBeachDateTime FourSeconds = FBeachDateTime::FromSeconds(4.25);
    TestEqual(TEXT("toMillisecond is exact"), FourSeconds.toMillisecond(), static_cast<int64>(4250));
    TestEqual(TEXT("toSecond returns whole seconds"), FourSeconds.toSecond(), static_cast<int64>(4));
    TestTrue(TEXT("toInt is milliseconds"), FourSeconds.toInt() == 4250);
    TestTrue(TEXT("toDouble returns seconds"), FMath::IsNearlyEqual(FourSeconds.toDouble(), 4.25));
    TestEqual(TEXT("Duration text under a minute"), FourSeconds.toString(), FString(TEXT("4.25秒")));
    TestEqual(TEXT("Duration text trims trailing fractional zeroes"), FBeachDateTime::FromMilliseconds(4200).toString(), FString(TEXT("4.2秒")));
    TestEqual(TEXT("Sub-second duration text uses milliseconds"), FBeachDateTime::FromMilliseconds(850).toString(), FString(TEXT("850毫秒")));
    TestEqual(TEXT("Minute duration text"), FBeachDateTime::FromMilliseconds(83000).toString(), FString(TEXT("1分23秒")));
    TestEqual(TEXT("Hour duration text keeps zero padding"), FBeachDateTime::FromMilliseconds(3723456).toString(), FString(TEXT("1时02分03.456秒")));
    TestEqual(TEXT("Negative duration text"), FBeachDateTime::FromMilliseconds(-850).toString(), FString(TEXT("-850毫秒")));
    TestEqual(TEXT("Calendar text includes year and milliseconds"), Leap.toDateTimeString(), FString(TEXT("2024年02月29日 23时59分59秒.999")));

    const FBeachDateTime A = FBeachDateTime::FromMilliseconds(1000);
    const FBeachDateTime B = FBeachDateTime::FromMilliseconds(500);
    TestTrue(TEXT("Addition operator"), (A + B) == FBeachDateTime::FromMilliseconds(1500));
    TestTrue(TEXT("Subtraction operator"), (A - B) == B);
    TestTrue(TEXT("Unary minus operator"), (-B).toMillisecond() == -500);
    TestTrue(TEXT("Multiply operator"), (B * 2) == A);
    TestTrue(TEXT("Reverse multiply operator"), (2 * B) == A);
    TestTrue(TEXT("Divide operator"), (A / 2) == B);
    TestTrue(TEXT("Ratio divide operator"), FMath::IsNearlyEqual(B / A, 0.5));
    TestTrue(TEXT("Comparison operators"), B < A && B <= A && A > B && A >= B && A != B);
    TestTrue(TEXT("Equality operator"), A == FBeachDateTime::FromMilliseconds(1000));
    FBeachDateTime Accumulator = B;
    Accumulator += B;
    TestTrue(TEXT("Compound addition operator"), Accumulator == A);
    Accumulator -= B;
    TestTrue(TEXT("Compound subtraction operator"), Accumulator == B);
    TestTrue(TEXT("Unix epoch conversion"), FBeachDateTime::FromUnixMilliseconds(0).GetYear() == 1970);

    const FBeachDateTime Anchor = FBeachDateTime::FromCalendar(2026, 1, 1, 0, 0, 0, 0);
    const FBeachSessionClock Clock(Anchor, 100.0);
    const FBeachDateTime Later = Clock.NowAtMonotonicSeconds(102.5);
    TestTrue(TEXT("Anchored session clock advances by monotonic elapsed time"), Later == Anchor + FBeachDateTime::FromMilliseconds(2500));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBeachTimerDataTest,
    "Beach.Framework.TimerData",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FBeachTimerDataTest::RunTest(const FString& Parameters)
{
    FBeachTimerConfig Config(BeachConfigIds::TimerRuntime);
    FBeachFakeTimeProvider Clock;
    Clock.Current = FBeachDateTime::FromCalendar(2026, 12, 29, 20, 0, 0, 0);
    TBeachTimerDataHandler Handler;
    TestTrue(TEXT("Timer handler initializes"), Handler.Initialize({&Config}));
    Handler.SetTimeProvider(&Clock);

    TBeachDataHandle<TBeachTimerData> Timer = Handler.CreateTimer(FBeachDateTime::FromMilliseconds(4000), false);
    TestTrue(TEXT("Timer data is created"), Timer.IsValid());
    TestEqual(TEXT("Generator does not own the timer"), Handler.NumActiveData(), 1);
    TestTrue(TEXT("Timer begins at creation timestamp"), Timer->GetBeginTime() == Clock.Current);
    TestTrue(TEXT("Timer current begins at creation timestamp"), Timer->GetCurrentTime() == Clock.Current);
    TestTrue(TEXT("End is derived from total duration"), Timer->GetEndTime() == Clock.Current + FBeachDateTime::FromMilliseconds(4000));
    TestTrue(TEXT("Total duration is available"), Timer->GetTotalTime() == FBeachDateTime::FromMilliseconds(4000));
    TestTrue(TEXT("Remaining time equals duration initially"), Timer->GetRemainingTime() == FBeachDateTime::FromMilliseconds(4000));
    TestTrue(TEXT("Elapsed time starts at zero"), Timer->GetElapsedTime().IsZero());

    int32 DestroyedEvents = 0;
    Timer->OnDestroyedEvent.AddLambda([&DestroyedEvents] { ++DestroyedEvents; });
    TestEqual(TEXT("One second tick advances timer"), Handler.Tick(1.f, false), 0);
    TestTrue(TEXT("Remaining time decreases by delta"), Timer->GetRemainingTime() == FBeachDateTime::FromMilliseconds(3000));
    TestTrue(TEXT("Elapsed time increases by delta"), Timer->GetElapsedTime() == FBeachDateTime::FromMilliseconds(1000));
    TestFalse(TEXT("Timer is not expired early"), Timer->IsExpired());
    TestTrue(TEXT("Extend increases end time"), Timer->Extend(FBeachDateTime::FromMilliseconds(2000)));
    TestTrue(TEXT("Extend increases total duration"), Timer->GetTotalTime() == FBeachDateTime::FromMilliseconds(6000));
    TestTrue(TEXT("Extend increases remaining time"), Timer->GetRemainingTime() == FBeachDateTime::FromMilliseconds(5000));
    TestEqual(TEXT("Get calls never destroy timer"), Handler.NumActiveData(), 1);

    TestEqual(TEXT("Half-second paused tick does not expire"), Handler.Tick(0.5f, true), 0);
    TestTrue(TEXT("Paused timer current time advances"), Timer->GetCurrentTime() == Clock.Current + FBeachDateTime::FromMilliseconds(1500));
    TestTrue(TEXT("Paused timer begin time shifts"), Timer->GetBeginTime() == Clock.Current + FBeachDateTime::FromMilliseconds(500));
    TestTrue(TEXT("Paused timer end time shifts"), Timer->GetEndTime() == Clock.Current + FBeachDateTime::FromMilliseconds(6500));
    TestTrue(TEXT("Paused timer remaining time is unchanged"), Timer->GetRemainingTime() == FBeachDateTime::FromMilliseconds(5000));
    TestTrue(TEXT("Paused timer elapsed running time is unchanged"), Timer->GetElapsedTime() == FBeachDateTime::FromMilliseconds(1000));
    TestTrue(TEXT("Paused duration accumulates"), Timer->GetPausedTime() == FBeachDateTime::FromMilliseconds(500));
    TestTrue(TEXT("Original begin rolls back paused time"), Timer->GetOriginalBeginTime() == Clock.Current);
    TestTrue(TEXT("Original end rolls back paused time"), Timer->GetOriginalEndTime() == Clock.Current + FBeachDateTime::FromMilliseconds(6000));
    TestTrue(TEXT("Wall elapsed includes paused time"), Timer->GetWallElapsedTime() == FBeachDateTime::FromMilliseconds(1500));

    Clock.Current += FBeachDateTime::FromMilliseconds(1500);
    TBeachDataHandle<TBeachTimerData> Continuing = Handler.CreateTimer(FBeachDateTime::FromMilliseconds(1000), true);
    TestEqual(TEXT("Second timer is independently owned"), Handler.NumActiveData(), 2);
    TestEqual(TEXT("Paused tick expires only continuing timer"), Handler.Tick(2.f, true), 1);
    TestFalse(TEXT("Continuing timer handle expires after handler destruction"), Continuing.IsValid());
    TestTrue(TEXT("Blocked timer survives pause"), Timer.IsValid());
    TestTrue(TEXT("Blocked timer remains unexpired"), Timer->GetRemainingTime() == FBeachDateTime::FromMilliseconds(5000));
    TestEqual(TEXT("Expired timer broadcasts exactly once"), DestroyedEvents, 0);

    TestEqual(TEXT("Unpaused tick expires elapsed timer"), Handler.Tick(5.f, false), 1);
    TestFalse(TEXT("Expired timer handle expires after sweep"), Timer.IsValid());
    TestEqual(TEXT("Destroyed event is broadcast during handler sweeps"), DestroyedEvents, 1);
    TestEqual(TEXT("All timers are released"), Handler.NumActiveData(), 0);
    TestTrue(TEXT("Timer handler can deinitialize after sweep"), Handler.Deinitialize());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBeachResourceSystemTest,
    "Beach.Framework.ResourceSystem",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FBeachResourceSystemTest::RunTest(const FString& Parameters)
{
    const TUniquePtr<FBeachProfileDefaultsConfig> Defaults = FBeachProfileDefaultsConfig::CreateDefaultConfig();
    const TUniquePtr<FBeachResourceConfig> ResourceConfig = FBeachResourceConfig::CreateDefaultConfig();
    const TUniquePtr<FBeachVanityConfig> VanityConfig = FBeachVanityConfig::CreateDefaultConfig();
    TBeachResourceDataHandler ResourceHandler;
    TBeachVanityDataHandler VanityHandler;
    TestTrue(TEXT("Resource handler initializes"), ResourceHandler.Initialize({ResourceConfig.Get()}));
    TestTrue(TEXT("Vanity handler initializes"), VanityHandler.Initialize({VanityConfig.Get()}));
    const TBeachDataHandle<TBeachResourceData> Resource = ResourceHandler.CreateData(BeachConfigIds::ResourcePlayer);
    const TBeachDataHandle<TBeachVanityData> Vanity = VanityHandler.CreateData(BeachConfigIds::VanityPlayer);
    Resource->InitializeFromDefaults(*Defaults);
    Vanity->InitializeFromDefaults(*Defaults);
    TestTrue(TEXT("Default gold is zero"), Resource->Get(BeachResourceKey::Gold) == 0.0);
    TestTrue(TEXT("Default wine is one"), Resource->Get(BeachResourceKey::SupplyRiceWine) == 1.0);
    TestTrue(TEXT("Default noodles is one"), Resource->Get(BeachResourceKey::SupplySpicyNoodles) == 1.0);
    TestTrue(TEXT("Default firestorm is zero"), Resource->Get(BeachResourceKey::SupplyFirestorm) == 0.0);
    int32 ChangedType=0;
    int32 ChangedEvents=0;
    double ChangedCount=-1.0;
    const FDelegateHandle ChangedHandle=Resource->OnChangedEvent.AddLambda([&](int32 Type,double Count)
    {
        ++ChangedEvents; ChangedType=Type; ChangedCount=Count;
    });
    TestTrue(TEXT("Resource event add succeeds"),Resource->TryAdd(BeachResourceKey::NoodleToken,7.0));
    TestEqual(TEXT("Resource event fires once for a value change"),ChangedEvents,1);
    TestEqual(TEXT("Resource event payload carries type"),ChangedType,static_cast<int32>(BeachResourceKey::NoodleToken));
    TestTrue(TEXT("Resource event payload carries the new count"),FMath::IsNearlyEqual(ChangedCount,7.0));
    Resource->OnChangedEvent.Remove(ChangedHandle);
    TestTrue(TEXT("Resource event listener removal succeeds"),Resource->TrySpend(BeachResourceKey::NoodleToken,7.0));
    TestEqual(TEXT("Removed resource listener receives no event"),ChangedEvents,1);
    TestTrue(TEXT("Invalid negative spend is rejected"), !Resource->TrySpend(BeachResourceKey::SupplyRiceWine, -1.0));
    TestTrue(TEXT("Insufficient spend is rejected"), !Resource->TrySpend(BeachResourceKey::Gold, 1.0));
    TestTrue(TEXT("Valid spend removes stock"), Resource->TrySpend(BeachResourceKey::SupplyRiceWine, 1.0));
    TestTrue(TEXT("Spent stock is zero"), Resource->Get(BeachResourceKey::SupplyRiceWine) == 0.0);
    TestTrue(TEXT("Adding gold succeeds"), Resource->TryAdd(BeachResourceKey::Gold, 25.0));
    TestTrue(TEXT("Gold value is stored"), Resource->Get(BeachResourceKey::Gold) == 25.0);
    TestTrue(TEXT("Unknown vanity cannot be added as numeric resource"), !Resource->TryAdd(BeachResourceKey::Vanity201, 1.0));
    const FBeachCacheData ResourceCache = Resource->ToCacheData();
    FBeachCacheMap ResourceMap;
    TestTrue(TEXT("Resource cache has values map"), ResourceCache.tryGetMap("values", ResourceMap));
    TestTrue(TEXT("Resource cache stores gold"), ResourceMap.find("1") != ResourceMap.end());

    TestEqual(TEXT("Default vanity is locked"), Vanity->GetStatus(BeachResourceKey::Vanity201), FBeachVanityStatus::Lock);
    TestTrue(TEXT("Grant unlocks vanity"), Vanity->Grant(BeachResourceKey::Vanity201, 1.0));
    TestEqual(TEXT("Granted vanity is unlocked"), Vanity->GetStatus(BeachResourceKey::Vanity201), FBeachVanityStatus::Unlock);
    TestFalse(TEXT("Duplicate grant does not change owned state"), Vanity->Grant(BeachResourceKey::Vanity201, 5.0));
    TestTrue(TEXT("Equip moves unlocked vanity to dress-on"), Vanity->Equip(BeachResourceKey::Vanity201));
    TestEqual(TEXT("Vanity is dressed"), Vanity->GetStatus(BeachResourceKey::Vanity201), FBeachVanityStatus::DressOn);
    TestTrue(TEXT("Toggle undresses equipped vanity"), Vanity->Toggle(BeachResourceKey::Vanity201));
    TestEqual(TEXT("Toggled vanity is unlocked"), Vanity->GetStatus(BeachResourceKey::Vanity201), FBeachVanityStatus::Unlock);
    TestFalse(TEXT("Locked vanity cannot be equipped"), Vanity->Equip(BeachResourceKey::Vanity201 + 1));

    FBeachRewardList Rewards;
    Rewards.Add(FBeachReward::Fixed(BeachResourceKey::SupplyRiceWine, 2.0));
    Rewards.Add(FBeachReward::Fixed(BeachResourceKey::Gold, 10.0));
    Rewards.Add(FBeachReward::Fixed(BeachResourceKey::Gold, 15.0));
    TestTrue(TEXT("Concrete rewards merge"), Rewards.Merge());
    TestEqual(TEXT("Merged reward count"), static_cast<int32>(Rewards.GetRewards().size()), 2);
    TestTrue(TEXT("Merged reward is sorted"), Rewards.GetRewards()[0].Type == BeachResourceKey::Gold);
    TestTrue(TEXT("Duplicate keys sum"), Rewards.GetRewards()[0].Count == 25.0);

    FBeachRewardList Templates;
    Templates.Add(FBeachReward::Random(BeachResourceKey::Gold, 200.0, 500.0));
    TestFalse(TEXT("Uninstantiated template cannot merge"), Templates.Merge());
    TBeachRewardService RewardService;
    RewardService.Bind(Resource.Get(), Vanity.Get());
    FRandomStream Random(1337);
    bool bAllRandomGoldInRange = true;
    for (int32 Index = 0; Index < 64; ++Index)
    {
        const FBeachRewardInstantiateResult Instantiated = RewardService.InstantiateRewards(Templates, Random);
        bAllRandomGoldInRange &= Instantiated.bSuccess && Instantiated.Rewards.GetRewards().size() == 1
            && Instantiated.Rewards.GetRewards()[0].Type == BeachResourceKey::Gold
            && Instantiated.Rewards.GetRewards()[0].Count >= 200.0
            && Instantiated.Rewards.GetRewards()[0].Count <= 500.0;
    }
    TestTrue(TEXT("Random gold range is inclusive and instantiated to concrete rewards"), bAllRandomGoldInRange);

    FBeachRewardList Nested;
    auto NestedLeaf = std::make_shared<FBeachReward>(FBeachReward::Random(BeachResourceKey::NoodleToken, 1.0, 2.0));
    FBeachReward Lucky;
    Lucky.LuckyBox.emplace_back(NestedLeaf, 1.0);
    Nested.Add(Lucky);
    const FBeachRewardInstantiateResult NestedResult = RewardService.InstantiateRewards(Nested, Random);
    TestTrue(TEXT("Nested lucky reward instantiates recursively"), NestedResult.bSuccess
        && NestedResult.Rewards.GetRewards().size() == 1
        && NestedResult.Rewards.GetRewards()[0].Type == BeachResourceKey::NoodleToken
        && NestedResult.Rewards.GetRewards()[0].Count >= 1.0);

    auto Cycle = std::make_shared<FBeachReward>();
    FBeachReward CycleTemplate;
    CycleTemplate.LuckyBox.emplace_back(Cycle, 1.0);
    *Cycle = CycleTemplate;
    FBeachRewardList Cyclic;
    Cyclic.Add(*Cycle);
    TestFalse(TEXT("Cyclic lucky reward fails at depth limit"), RewardService.InstantiateRewards(Cyclic, Random, 4).bSuccess);

    FBeachRewardList Claim;
    Vanity->InitializeFromDefaults(*Defaults);
    Claim.Add(FBeachReward::Fixed(BeachResourceKey::Gold, 10.0));
    Claim.Add(FBeachReward::Fixed(BeachResourceKey::SupplyRiceWine, 2.0));
    Claim.Add(FBeachReward::Fixed(BeachResourceKey::Vanity201, 1.0));
    const FBeachRewardClaimResult Claimed = RewardService.ClaimRewards(Claim);
    TestTrue(TEXT("Mixed numeric and vanity rewards claim"), Claimed.bSuccess && Claimed.Granted.GetRewards().size() == 3);
    TestTrue(TEXT("Gold reward adds gold"), Resource->Get(BeachResourceKey::Gold) == 35.0);
    TestTrue(TEXT("Supply reward adds stock"), Resource->Get(BeachResourceKey::SupplyRiceWine) == 2.0);
    TestEqual(TEXT("Vanity reward unlocks vanity"), Vanity->GetStatus(BeachResourceKey::Vanity201), FBeachVanityStatus::Unlock);
    const FBeachRewardClaimResult Capped = RewardService.ClaimRewards(Claim);
    TestTrue(TEXT("Already-owned vanity is capped"), Capped.bSuccess && Capped.Capped.GetRewards().size() == 1);
    TestTrue(TEXT("Capped vanity never exceeds one"), Vanity->GetStatus(BeachResourceKey::Vanity201) == FBeachVanityStatus::Unlock);
    FBeachRewardList Invalid;
    Invalid.Add(FBeachReward::Fixed(9999, 1.0));
    const FBeachRewardClaimResult Rejected = RewardService.ClaimRewards(Invalid);
    TestFalse(TEXT("Unknown key rejects whole claim"), Rejected.bSuccess);

    ResourceHandler.DestroyAllData();
    VanityHandler.DestroyAllData();
    TestTrue(TEXT("Resource handler deinitializes"), ResourceHandler.Deinitialize());
    TestTrue(TEXT("Vanity handler deinitializes"), VanityHandler.Deinitialize());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBeachBestiaryStatsTest,
    "Beach.Framework.BestiaryStats",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FBeachBestiaryStatsTest::RunTest(const FString& Parameters)
{
    const TArray<TUniquePtr<FBeachEnemyConfig>> EnemyObjects = FBeachEnemyConfig::CreateDefaultConfigs();
    const TArray<const FBeachEnemyConfig*> EnemyConfigs = MakeConfigPointers(EnemyObjects);
    const TUniquePtr<FBeachBestiaryConfig> Config = FBeachBestiaryConfig::CreateDefaultConfig(EnemyConfigs);
    TBeachBestiaryDataHandler Handler;
    TestTrue(TEXT("Bestiary handler initializes"), Handler.Initialize({Config.Get()}));
    const TBeachDataHandle<TBeachBestiaryData> Data = Handler.CreateData(BeachConfigIds::BestiaryDefault);
    TestTrue(TEXT("Bestiary materializes all enemies"), Data->GetEntries().size() == 5);
    TestFalse(TEXT("Bestiary starts locked"), Data->FindByKind(static_cast<int32>(EBeachEnemyKind::Spider))->bUnlocked);

    TBeachTaskStatisticsService Stats;
    TBeachBestiaryLogic Logic;
    int32 StatEvents = 0;
    Stats.OnStatEvent.AddLambda([&StatEvents](const FBeachStatParameter&) { ++StatEvents; });
    Logic.Bind(Data.Get(), &Stats);
    TestTrue(TEXT("Kill stat is forwarded"), Stats.ReportEnemyKilled(EBeachEnemyKind::Spider, 1.0));
    TestTrue(TEXT("Second spider kill is forwarded"), Stats.ReportEnemyKilled(EBeachEnemyKind::Spider, 1.0));
    TestTrue(TEXT("Runner kill is forwarded"), Stats.ReportEnemyKilled(EBeachEnemyKind::Runner, 1.0));
    TestTrue(TEXT("Resource gain stat is forwarded"), Stats.ReportGainResource(BeachResourceKey::Gold, 10.0));
    TestEqual(TEXT("Relay forwards each parameter once"), StatEvents, 4);
    TestEqual(TEXT("Bestiary accumulates spider kills itself"), Data->FindByKind(static_cast<int32>(EBeachEnemyKind::Spider))->KillCount, static_cast<int64>(2));
    TestTrue(TEXT("Spider bestiary entry unlocks after kills"), Data->FindByKind(static_cast<int32>(EBeachEnemyKind::Spider))->bUnlocked);
    TestEqual(TEXT("Runner kill does not leak into spider"), Data->FindByKind(static_cast<int32>(EBeachEnemyKind::Runner))->KillCount, static_cast<int64>(1));
    TestEqual(TEXT("Unkilled enemy remains locked"), Data->FindByKind(static_cast<int32>(EBeachEnemyKind::Ant))->KillCount, static_cast<int64>(0));
    const FBeachCacheData Cache = Data->ToCacheData();
    const TBeachDataHandle<TBeachBestiaryData> Loaded = Handler.CreateData(BeachConfigIds::BestiaryDefault);
    Loaded->ReloadData(Cache);
    TestEqual(TEXT("Bestiary kill counts survive cache roundtrip"), Loaded->FindByKind(static_cast<int32>(EBeachEnemyKind::Spider))->KillCount, static_cast<int64>(2));
    TestTrue(TEXT("Bestiary unlock survives cache roundtrip"), Loaded->FindByKind(static_cast<int32>(EBeachEnemyKind::Runner))->bUnlocked);
    Logic.Unbind();
    Stats.ReportEnemyKilled(EBeachEnemyKind::Spider, 1.0);
    TestEqual(TEXT("Unbound bestiary ignores later stats"), Data->FindByKind(static_cast<int32>(EBeachEnemyKind::Spider))->KillCount, static_cast<int64>(2));
    Handler.DestroyAllData();
    TestTrue(TEXT("Bestiary handler deinitializes"), Handler.Deinitialize());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBeachShopLogicTest,
    "Beach.Framework.ShopLogic",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FBeachShopLogicTest::RunTest(const FString& Parameters)
{
    const TUniquePtr<FBeachProfileDefaultsConfig> Defaults = FBeachProfileDefaultsConfig::CreateDefaultConfig();
    const TUniquePtr<FBeachResourceConfig> ResourceConfig = FBeachResourceConfig::CreateDefaultConfig();
    const TUniquePtr<FBeachVanityConfig> VanityConfig = FBeachVanityConfig::CreateDefaultConfig();
    const TUniquePtr<FBeachShopConfig> ShopConfig = FBeachShopConfig::CreateDefaultConfig();
    TBeachResourceDataHandler ResourceHandler; TBeachVanityDataHandler VanityHandler; TBeachShopDataHandler ShopHandler;
    TestTrue(TEXT("Shop resource handler initializes"), ResourceHandler.Initialize({ResourceConfig.Get()}));
    TestTrue(TEXT("Shop vanity handler initializes"), VanityHandler.Initialize({VanityConfig.Get()}));
    TestTrue(TEXT("Shop handler initializes"), ShopHandler.Initialize({ShopConfig.Get()}));
    const TBeachDataHandle<TBeachResourceData> Resource = ResourceHandler.CreateData(BeachConfigIds::ResourcePlayer);
    const TBeachDataHandle<TBeachVanityData> Vanity = VanityHandler.CreateData(BeachConfigIds::VanityPlayer);
    const TBeachDataHandle<TBeachShopData> Shop = ShopHandler.CreateData(BeachConfigIds::ShopDefault);
    Resource->InitializeFromDefaults(*Defaults); Vanity->InitializeFromDefaults(*Defaults);
    Resource->TryAdd(BeachResourceKey::Gold, 60.0); Resource->TryAdd(BeachResourceKey::NoodleToken, 1.0);
    TBeachRewardService RewardService; RewardService.Bind(Resource.Get(), Vanity.Get());
    TBeachShopLogic Logic; Logic.Bind(Shop.Get(), Resource.Get(), Vanity.Get(), &RewardService);
    TestTrue(TEXT("Shop materializes five products"), Shop->GetItems().size() == 5);
    const FName Wine(TEXT("Shop.Supply.RiceWine"));
    TestTrue(TEXT("Wine is purchasable"), Shop->Find(Wine)->Action == EBeachShopItemAction::Buy);
    TestTrue(TEXT("Wine purchase succeeds"), Logic.Purchase(Wine).bSuccess);
    TestTrue(TEXT("Wine purchase deducts gold"), Resource->Get(BeachResourceKey::Gold) == 35.0);
    TestTrue(TEXT("Wine purchase adds inventory"), Resource->Get(BeachResourceKey::SupplyRiceWine) == 2.0);
    TestEqual(TEXT("Wine purchase counter increments"), Shop->Find(Wine)->PurchaseCount, 1);
    const FName Skin(TEXT("Shop.Vanity.201"));
    TestTrue(TEXT("Vanity purchase succeeds"), Logic.Purchase(Skin).bSuccess);
    TestTrue(TEXT("Vanity purchase spends noodle token"), Resource->Get(BeachResourceKey::NoodleToken) == 0.0);
    TestTrue(TEXT("Auto equip dresses new vanity"), Vanity->GetStatus(BeachResourceKey::Vanity201) == FBeachVanityStatus::DressOn);
    TestTrue(TEXT("Owned vanity action becomes unequip"), Shop->Find(Skin)->Action == EBeachShopItemAction::Unequip);
    TestTrue(TEXT("Shop action toggles vanity"), Logic.ExecuteAction(Skin));
    TestTrue(TEXT("Vanity toggles to unlocked"), Vanity->GetStatus(BeachResourceKey::Vanity201) == FBeachVanityStatus::Unlock);
    TestTrue(TEXT("Owned vanity action becomes equip"), Shop->Find(Skin)->Action == EBeachShopItemAction::Equip);
    const FBeachCacheData Cache = Shop->ToCacheData();
    const TBeachDataHandle<TBeachShopData> Loaded = ShopHandler.CreateData(BeachConfigIds::ShopDefault);
    Loaded->ReloadData(Cache);
    TestEqual(TEXT("Shop purchase count survives cache roundtrip"), Loaded->Find(Wine)->PurchaseCount, 1);
    ResourceHandler.DestroyAllData(); VanityHandler.DestroyAllData(); ShopHandler.DestroyAllData();
    TestTrue(TEXT("Shop handlers deinitialize"), ResourceHandler.Deinitialize() && VanityHandler.Deinitialize() && ShopHandler.Deinitialize());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBeachSaveGameBackendTest,
    "Beach.Framework.SaveGameBackend",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FBeachSaveGameBackendTest::RunTest(const FString& Parameters)
{
    const FString AliceSlot=UBeachOutGameSubsystem::MakeProfileSlot(TEXT("Alice"));
    TestEqual(TEXT("Profile slot is deterministic for the same username"),UBeachOutGameSubsystem::MakeProfileSlot(TEXT("Alice")),AliceSlot);
    TestNotEqual(TEXT("Different usernames map to different profile slots"),AliceSlot,UBeachOutGameSubsystem::MakeProfileSlot(TEXT("Bob")));
    TestTrue(TEXT("Profile slot has the versioned prefix"),AliceSlot.StartsWith(TEXT("BeachOutGameV1_")));
    const FString Token = FGuid::NewGuid().ToString(EGuidFormats::Digits);
    const FString Slot = FString::Printf(TEXT("BeachAutoTest_%s"), *Token);
    const FString OtherSlot = Slot + TEXT("_Other");
    auto Cleanup = [&Slot, &OtherSlot]()
    {
        UGameplayStatics::DeleteGameInSlot(Slot, 0);
        UGameplayStatics::DeleteGameInSlot(OtherSlot, 0);
    };
    Cleanup();

    FBeachSaveGameBackend EmptyBackend(Slot);
    TArray<FBeachStorageRecord> EmptyRecords;
    TestTrue(TEXT("Missing save slot loads as empty without error"), EmptyBackend.Load(EmptyRecords));
    TestTrue(TEXT("Missing save slot has zero records"), EmptyRecords.IsEmpty());

    const FGuid RecordGuid = FGuid::NewGuid();
    FBeachStorageRecord Record;
    Record.Guid = RecordGuid;
    Record.Domain = FName(TEXT("OutGame.Test"));
    Record.ConfigId = FName(TEXT("AutoTest.Record"));
    Record.SchemaVersion = 7;
    FBeachCacheMap Values;
    Values.emplace("1", FBeachCacheValue(123.5));
    Record.CacheData.setMap("values", Values);
    FBeachCacheMap Statuses;
    Statuses.emplace("201", FBeachCacheValue(static_cast<int32>(2)));
    Record.CacheData.setMap("statuses", Statuses);
    FBeachCacheMap Purchases;
    Purchases.emplace("Shop.Supply.RiceWine", FBeachCacheValue(static_cast<int32>(4)));
    Record.CacheData.setMap("purchase_counts", Purchases);
    FBeachCacheMap Kills;
    Kills.emplace("0", FBeachCacheValue(static_cast<int64>(9000000000LL)));
    Record.CacheData.setMap("kills", Kills);

    {
        FBeachSaveGameBackend WriterBackend(Slot);
        FBeachStorageManager Writer;
        TestTrue(TEXT("Writer StorageManager initializes with empty slot"), Writer.Initialize(&WriterBackend));
        TestTrue(TEXT("Record queues successfully"), Writer.QueueSave(Record));
        Writer.EndFrame();
        TestTrue(TEXT("Record flushes to the USaveGame backend"), Writer.FlushToDisk());
        TestTrue(TEXT("Writer has one persisted record"), Writer.NumSavedRecords() == 1);
        TestFalse(TEXT("Writer is clean after flush"), Writer.IsDirtyForDisk());
        Writer.Shutdown();
    }

    {
        FBeachSaveGameBackend ReaderBackend(Slot);
        FBeachStorageManager Reader;
        TestTrue(TEXT("Reader StorageManager loads persisted slot"), Reader.Initialize(&ReaderBackend));
        TestTrue(TEXT("Reader sees the saved record"), Reader.NumSavedRecords() == 1);
        const FBeachStorageRecord* Loaded = Reader.FindSaved(RecordGuid);
        TestTrue(TEXT("Saved record keeps GUID lookup"), Loaded != nullptr);
        if (Loaded)
        {
            TestTrue(TEXT("Record metadata roundtrips"), Loaded->Domain == Record.Domain && Loaded->ConfigId == Record.ConfigId && Loaded->SchemaVersion == 7);
            FBeachCacheMap Map;
            TestTrue(TEXT("Double map roundtrips"), Loaded->CacheData.tryGetMap("values", Map) && std::get_if<double>(&Map["1"].Value) && *std::get_if<double>(&Map["1"].Value) == 123.5);
            TestTrue(TEXT("Int32 map roundtrips"), Loaded->CacheData.tryGetMap("statuses", Map) && std::get_if<int32>(&Map["201"].Value) && *std::get_if<int32>(&Map["201"].Value) == 2);
            TestTrue(TEXT("String-key int32 map roundtrips"), Loaded->CacheData.tryGetMap("purchase_counts", Map) && std::get_if<int32>(&Map["Shop.Supply.RiceWine"].Value) && *std::get_if<int32>(&Map["Shop.Supply.RiceWine"].Value) == 4);
            TestTrue(TEXT("Int64 map preserves values above int32"), Loaded->CacheData.tryGetMap("kills", Map) && std::get_if<int64>(&Map["0"].Value) && *std::get_if<int64>(&Map["0"].Value) == 9000000000LL);
        }
        Reader.Shutdown();
    }

    FBeachSaveGameBackend IsolatedBackend(OtherSlot);
    FBeachStorageManager Isolated;
    TestTrue(TEXT("Different profile slot initializes"), Isolated.Initialize(&IsolatedBackend));
    TestTrue(TEXT("Different profile slot is isolated"), Isolated.NumSavedRecords() == 0);
    Isolated.Shutdown();

    UBeachProfileSaveGame* FutureVersion = NewObject<UBeachProfileSaveGame>();
    FutureVersion->Version = 2;
    FutureVersion->RecordLines.Add(TEXT("R|anything|future|version|2"));
    TestTrue(TEXT("Future-version save can be written for compatibility test"), UGameplayStatics::SaveGameToSlot(FutureVersion, Slot, 0));
    FBeachSaveGameBackend FutureBackend(Slot);
    TArray<FBeachStorageRecord> FutureRecords;
    TestTrue(TEXT("Unsupported save version is ignored without failing load"), FutureBackend.Load(FutureRecords));
    TestTrue(TEXT("Unsupported save version yields no records"), FutureRecords.IsEmpty());

    Cleanup();
    return true;
}

#endif
