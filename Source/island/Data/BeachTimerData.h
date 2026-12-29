#pragma once

#include "CoreMinimal.h"
#include "Config/BeachTimerConfig.h"
#include "Data/BeachData.h"
#include "Data/BeachDataHandle.h"
#include "Time/BeachDateTime.h"

DECLARE_MULTICAST_DELEGATE(FBeachTimerTimeChangedEvent);

/**
 * One running duration. Only the DataHandler updates it and decides when it is
 * destroyed; this object merely exposes derived time values and broadcasts the
 * inherited OnDestroyedEvent from OnDestroy().
 */
class TBeachTimerData final : public TBeachData<FBeachTimerConfig>
{
    using Base = TBeachData<FBeachTimerConfig>;

public:
    void InitializeTimer(const FBeachDateTime& InNow, const FBeachDateTime& TotalDuration, bool bInContinueDuringPause)
    {
        beginTime = InNow;
        currentTime = InNow;
        endTime = InNow + (TotalDuration.IsNegative() ? FBeachDateTime() : TotalDuration);
        totalPausedTime = FBeachDateTime();
        bContinueDuringPause = bInContinueDuringPause;
        bMarkedForDestroy = false;
    }

    void Advance(const FBeachDateTime& DeltaTime, bool bGamePaused)
    {
        if (DeltaTime.IsNegative())
        {
            return;
        }
        currentTime += DeltaTime;
        if (bGamePaused && !bContinueDuringPause)
        {
            beginTime += DeltaTime;
            endTime += DeltaTime;
            totalPausedTime += DeltaTime;
        }
        if (IsExpired())
        {
            bMarkedForDestroy = true;
        }
        OnTimeChangedEvent.Broadcast();
    }

    bool Extend(const FBeachDateTime& DeltaTime)
    {
        if (DeltaTime.IsNegative() || bMarkedForDestroy || IsExpired())
        {
            return false;
        }
        endTime += DeltaTime;
        return true;
    }

    FBeachDateTime GetBeginTime() const { return beginTime; }
    FBeachDateTime GetEndTime() const { return endTime; }
    FBeachDateTime GetOriginalBeginTime() const { return beginTime - totalPausedTime; }
    FBeachDateTime GetOriginalEndTime() const { return endTime - totalPausedTime; }
    FBeachDateTime GetCurrentTime() const { return currentTime; }
    FBeachDateTime GetPausedTime() const { return totalPausedTime; }

    FBeachDateTime GetTotalTime() const
    {
        const FBeachDateTime Total = endTime - beginTime;
        return Total.IsNegative() ? FBeachDateTime() : Total;
    }
    FBeachDateTime GetElapsedTime() const
    {
        const FBeachDateTime Elapsed = currentTime - beginTime;
        if (Elapsed.IsNegative()) return FBeachDateTime();
        const FBeachDateTime Total = GetTotalTime();
        return Elapsed > Total ? Total : Elapsed;
    }
    FBeachDateTime GetRemainingTime() const
    {
        const FBeachDateTime Remaining = endTime - currentTime;
        return Remaining.IsNegative() ? FBeachDateTime() : Remaining;
    }
    /** Wall-clock span since original begin, including pauses and excluding extensions' pause shifts. */
    FBeachDateTime GetWallElapsedTime() const
    {
        const FBeachDateTime Elapsed = currentTime - GetOriginalBeginTime();
        return Elapsed.IsNegative() ? FBeachDateTime() : Elapsed;
    }

    bool IsExpired() const { return currentTime >= endTime; }
    bool IsMarkedForDestroy() const { return bMarkedForDestroy; }
    bool ContinuesDuringPause() const { return bContinueDuringPause; }

    void Initialize() override { Base::Initialize(); }

    FBeachCacheData ToCacheData() override
    {
        cacheData.clear();
        return Base::ToCacheData();
    }

    void OnDestroy() override
    {
        bMarkedForDestroy = true;
        Base::OnDestroy();
    }

protected:
    void ReloadDataByConfig() override
    {
        Base::ReloadDataByConfig();
        beginTime = FBeachDateTime();
        endTime = FBeachDateTime();
        currentTime = FBeachDateTime();
        totalPausedTime = FBeachDateTime();
        bContinueDuringPause = false;
        bMarkedForDestroy = false;
    }

    void ReloadDataByData(const FBeachCacheData& InData) override
    {
        Base::ReloadDataByData(InData);
        ReloadDataByConfig();
    }

    void UpdateValue() override
    {
    }

private:
    FBeachDateTime beginTime;
    FBeachDateTime endTime;
    FBeachDateTime currentTime;
    FBeachDateTime totalPausedTime;
    bool bContinueDuringPause = false;
    bool bMarkedForDestroy = false;

public:
    mutable FBeachTimerTimeChangedEvent OnTimeChangedEvent;
};
