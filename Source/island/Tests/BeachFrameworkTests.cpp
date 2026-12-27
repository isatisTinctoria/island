#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Config/BeachEnemyConfig.h"
#include "Data/BeachDataHandler.h"
#include "Data/BeachEnemyDataHandler.h"
#include "Events/BeachEventHub.h"
#include "Misc/AutomationTest.h"

#include <type_traits>

static_assert(std::is_const_v<decltype(FBeachEnemyConfig::MaxHealth)>, "Config values must be const");
static_assert(std::is_pointer_v<decltype(std::declval<FBeachEnemyData&>().config)>, "Data::config must be a raw pointer");
static_assert(std::is_same_v<decltype(FBeachEnemyData::config), const FBeachEnemyConfig*>);

namespace
{
    class FBeachTestSaveData final : public FBeachSaveData
    {
    public:
        float SavedHealth = 0.f;
    };

    class FBeachLifecycleTestData final : public TBeachData<FBeachEnemyConfig>
    {
    public:
        static inline TArray<FString> Trace;
        static inline bool bConfigWasBoundInInitialize = false;
        static inline int32 DestroyCalls = 0;

        float Value = 0.f;

        void Initialize() override
        {
            Trace.Add(TEXT("Initialize"));
            bConfigWasBoundInInitialize = config != nullptr;
        }

        void ReloadDataByConfig() override
        {
            Trace.Add(TEXT("ReloadDataByConfig"));
            Value = config->MaxHealth;
        }

        void ReloadDataByData() override
        {
            Trace.Add(TEXT("ReloadDataByData"));
            if (const FBeachTestSaveData* Saved = static_cast<const FBeachTestSaveData*>(saveData))
            {
                Value = Saved->SavedHealth;
            }
        }

        void UpdateValue() override
        {
            Trace.Add(TEXT("UpdateValue"));
            Value *= 2.f;
        }

        void OnDestroy() override
        {
            Trace.Add(TEXT("OnDestroy"));
            ++DestroyCalls;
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
    FBeachEventHub Hub;

    TestTrue(TEXT("Handler initializes"), Handler.Initialize(ConfigPointers, &Hub));
    TestEqual(TEXT("Registered config count"), Handler.NumConfigs(), 5);
    TestNull(TEXT("Unknown config returns no data"), Handler.CreateData(FName(TEXT("Enemy.Unknown"))).Get());

    FBeachLifecycleTestData::Trace.Reset();
    FBeachLifecycleTestData::bConfigWasBoundInInitialize = false;
    FBeachLifecycleTestData::DestroyCalls = 0;

    TUniquePtr<FBeachLifecycleTestData> Data = Handler.CreateData(FName(TEXT("Enemy.Soldier")));
    TestTrue(TEXT("Valid config creates data"), Data.IsValid());
    TestTrue(TEXT("Config is bound before Initialize"), FBeachLifecycleTestData::bConfigWasBoundInInitialize);
    TestEqual(TEXT("Initialize uses the typed config"), Data->config, ConfigPointers[0]);
    TestEqual(TEXT("First runtime id"), Data->GetRuntimeId(), static_cast<uint64>(1));
    TestEqual(TEXT("No-save initialization order"), FString::Join(FBeachLifecycleTestData::Trace, TEXT(",")), FString(TEXT("Initialize,ReloadDataByConfig,UpdateValue")));
    TestTrue(TEXT("Config values loaded before UpdateValue"), FMath::IsNearlyEqual(Data->Value, Data->config->MaxHealth * 2.f));

    FBeachLifecycleTestData::Trace.Reset();
    const FBeachTestSaveData SaveData{};
    TestTrue(TEXT("Reload with saved data succeeds"), Handler.ReloadData(Data, &SaveData));
    TestEqual(TEXT("Reload order skips Initialize and includes save overlay"), FString::Join(FBeachLifecycleTestData::Trace, TEXT(",")), FString(TEXT("ReloadDataByConfig,ReloadDataByData,UpdateValue")));

    FBeachLifecycleTestData::Trace.Reset();
    TestTrue(TEXT("Destroy succeeds"), (Handler.DestroyData(Data), !Data.IsValid()));
    TestEqual(TEXT("Destroy calls OnDestroy exactly once"), FBeachLifecycleTestData::DestroyCalls, 1);
    TestEqual(TEXT("Destroy trace"), FString::Join(FBeachLifecycleTestData::Trace, TEXT(",")), FString(TEXT("OnDestroy")));
    Handler.DestroyData(Data);
    TestEqual(TEXT("Second destroy is a no-op"), FBeachLifecycleTestData::DestroyCalls, 1);

    Handler.Deinitialize();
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

    FBeachEventHub Hub;
    TBeachEnemyDataHandler Handler;
    TestTrue(TEXT("Enemy handler initializes"), Handler.Initialize(ConfigPointers, &Hub));

    TUniquePtr<FBeachEnemyData> Enemy = Handler.CreateData(FName(TEXT("Enemy.Soldier")));
    TestTrue(TEXT("Enemy data is created"), Enemy.IsValid());
    TestTrue(TEXT("Base health comes from Config"), FMath::IsNearlyEqual(Enemy->hp, 68.f));
    TestTrue(TEXT("Base speed comes from Config"), FMath::IsNearlyEqual(Enemy->runtimeSpeed, 215.f));

    int32 EventCount = 0;
    FBeachHealthChangedEvent LastEvent;
    const FDelegateHandle Handle = Hub.OnHealthChanged.AddLambda(
        [&EventCount, &LastEvent](const FBeachHealthChangedEvent& Event)
        {
            ++EventCount;
            LastEvent = Event;
        });

    TestFalse(TEXT("Non-lethal damage leaves enemy alive"), Enemy->ApplyDamage(18.f));
    TestEqual(TEXT("One health event after damage"), EventCount, 1);
    TestEqual(TEXT("Event runtime id is preserved"), LastEvent.RuntimeId, Enemy->GetRuntimeId());
    TestTrue(TEXT("Event old health is correct"), FMath::IsNearlyEqual(LastEvent.OldHealth, 68.f));
    TestTrue(TEXT("Event new health is correct"), FMath::IsNearlyEqual(LastEvent.NewHealth, 50.f));
    TestFalse(TEXT("Damage event is not a death"), LastEvent.bDead);

    Hub.OnHealthChanged.Remove(Handle);
    TestTrue(TEXT("Lethal damage reports death"), Enemy->ApplyDamage(50.f));
    TestEqual(TEXT("Unsubscribed listener receives nothing"), EventCount, 1);
    TestTrue(TEXT("Health never drops below zero"), FMath::IsNearlyZero(Enemy->hp));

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

    TUniquePtr<FBeachEnemyData> Enemy = Handler.CreateData(FName(TEXT("Enemy.Dragonfly")));
    TestTrue(TEXT("Dragonfly data is created"), Enemy.IsValid());

    Enemy->ConfigureRuntimeStats(135.f, 385.f, 19.f);
    TestTrue(TEXT("Scaled max health is applied"), FMath::IsNearlyEqual(Enemy->maxHp, 135.f));
    TestTrue(TEXT("Scaled health starts full"), FMath::IsNearlyEqual(Enemy->hp, 135.f));
    TestTrue(TEXT("Scaled speed is applied"), FMath::IsNearlyEqual(Enemy->runtimeSpeed, 385.f));
    TestTrue(TEXT("Scaled damage is applied"), FMath::IsNearlyEqual(Enemy->contactDamage, 19.f));

    Enemy->MarkResolved(false);
    TestTrue(TEXT("Arrival resolution is recorded"), Enemy->bResolved);
    TestFalse(TEXT("An arrived enemy was not killed"), Enemy->bDead);
    TestFalse(TEXT("Resolved data ignores further damage"), Enemy->ApplyDamage(50.f));
    TestTrue(TEXT("Ignored damage leaves health unchanged"), FMath::IsNearlyEqual(Enemy->hp, 135.f));

    Enemy->ConfigureRuntimeStats(115.f, 340.f, 17.f);
    TestFalse(TEXT("New encounter snapshot resets resolved state"), Enemy->bResolved);
    Enemy->MarkResolved(true);
    TestTrue(TEXT("Kill resolution forces zero health"), FMath::IsNearlyZero(Enemy->hp));
    TestTrue(TEXT("Kill resolution marks dead"), Enemy->bDead);

    Handler.DestroyData(Enemy);
    return true;
}

#endif
