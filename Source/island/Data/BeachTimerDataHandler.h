#pragma once

#include "Config/BeachConfigIds.h"
#include "Data/BeachDataHandler.h"
#include "Data/BeachTimerData.h"
#include "Time/BeachTimeProvider.h"

/** 运行时计时器的强拥有者和唯一生命周期驱动者。每帧把引擎 Delta 转换为整毫秒（保留小数进位以免重复舍入累计漂移），推进全部计时器，再在遍历后销毁已标记集合。 */
class TBeachTimerDataHandler final : public TBeachDataHandler<TBeachTimerData>
{
public:
    void SetTimeProvider(const IBeachTimeProvider* InTimeProvider)
    {
        TimeProvider = InTimeProvider;
    }

    TBeachDataHandle<TBeachTimerData> CreateTimer(
        const FBeachDateTime& TotalDuration,
        bool bContinueDuringPause = false)
    {
        if (!TimeProvider)
        {
            return {};
        }
        const FBeachDateTime Now = TimeProvider->Now();
        TBeachDataHandle<TBeachTimerData> Created = CreateData(BeachConfigIds::TimerRuntime);
        if (const TSharedPtr<TBeachTimerData> Timer = Created.Pin())
        {
            Timer->InitializeTimer(Now, TotalDuration, bContinueDuringPause);
        }
        return Created;
    }

    int32 Tick(float DeltaSeconds, bool bGamePaused)
    {
        if (DeltaSeconds > 0.f)
        {
            DeltaCarryMilliseconds += static_cast<double>(DeltaSeconds) * 1000.0;
        }
        const int64 WholeMilliseconds = static_cast<int64>(FMath::FloorToDouble(DeltaCarryMilliseconds));
        if (WholeMilliseconds <= 0)
        {
            return 0;
        }
        DeltaCarryMilliseconds -= static_cast<double>(WholeMilliseconds);
        const FBeachDateTime Delta = FBeachDateTime::FromMilliseconds(WholeMilliseconds);

        TArray<FGuid> MarkedForDestroy;
        for (const FGuid& Guid : GetActiveGuids())
        {
            const TSharedPtr<TBeachTimerData> Timer = FindMutableData(Guid);
            if (!Timer.IsValid())
            {
                continue;
            }
            Timer->Advance(Delta, bGamePaused);
            if (Timer->IsMarkedForDestroy())
            {
                MarkedForDestroy.Add(Guid);
            }
        }

        int32 DestroyedCount = 0;
        for (const FGuid& Guid : MarkedForDestroy)
        {
            DestroyedCount += DestroyData(Guid) ? 1 : 0;
        }
        return DestroyedCount;
    }

    void ResetDeltaCarry()
    {
        DeltaCarryMilliseconds = 0.0;
    }

private:
    const IBeachTimeProvider* TimeProvider = nullptr;
    double DeltaCarryMilliseconds = 0.0;
};
