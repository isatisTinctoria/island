#pragma once

#include "CoreMinimal.h"
#include "Config/BeachSupplyConfig.h"
#include "Data/BeachData.h"
#include "Data/BeachTimerData.h"

DECLARE_MULTICAST_DELEGATE(FBeachSupplyChangedEvent);

/**
 * In-level supply/buff state. Durations are owned by TimerDataHandler; this
 * object only stores non-owning timer handles and the transient message text.
 * Inventory counts and saves remain in UBeachTravelSession.
 */
class TBeachSupplyData final : public TBeachData<FBeachSupplyConfig>
{
    using Base = TBeachData<FBeachSupplyConfig>;

public:
    TBeachDataHandle<const TBeachTimerData> GetWebTimer() const { return webTimer; }
    TBeachDataHandle<const TBeachTimerData> GetFrenzyTimer() const { return frenzyTimer; }
    TBeachDataHandle<const TBeachTimerData> GetMessageTimer() const { return messageTimer; }
    bool IsWebActive() const { return webTimer.IsValid(); }
    bool IsFrenzyActive() const { return frenzyTimer.IsValid(); }
    bool HasMessage() const { return messageTimer.IsValid() && !supplyMessage.IsEmpty(); }
    const FString& GetSupplyMessage() const { return supplyMessage; }

    float GetFireIntervalScale() const
    {
        return (IsWebActive() ? config->WebFireIntervalMultiplier : 1.f)
            * (IsFrenzyActive() ? config->FrenzyFireIntervalMultiplier : 1.f);
    }

    float GetRoundDamageScale() const
    {
        return IsFrenzyActive() ? config->FrenzyDamageMultiplier : 1.f;
    }

    void SetWebTimer(const TBeachDataHandle<const TBeachTimerData>& InTimer)
    {
        webTimer = InTimer;
        NotifyChanged();
    }
    void SetFrenzyTimer(const TBeachDataHandle<const TBeachTimerData>& InTimer)
    {
        frenzyTimer = InTimer;
        NotifyChanged();
    }
    void SetMessage(const FString& Text, const TBeachDataHandle<const TBeachTimerData>& InTimer)
    {
        supplyMessage = Text;
        messageTimer = InTimer;
        NotifyChanged();
    }

    float GetWineHeal() const { return config->WineHeal; }
    FBeachDateTime GetFrenzyDuration() const { return config->FrenzyDuration; }

    void Initialize() override { Base::Initialize(); }

    FBeachCacheData ToCacheData() override
    {
        cacheData.clear();
        return Base::ToCacheData();
    }

    void OnDestroy() override
    {
        webTimer.Reset();
        frenzyTimer.Reset();
        messageTimer.Reset();
        supplyMessage.Empty();
        Base::OnDestroy();
    }

protected:
    void ReloadDataByConfig() override
    {
        Base::ReloadDataByConfig();
        check(config != nullptr);
        webTimer.Reset();
        frenzyTimer.Reset();
        messageTimer.Reset();
        supplyMessage.Empty();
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
    void NotifyChanged() const
    {
        OnChangedEvent.Broadcast();
    }

    TBeachDataHandle<const TBeachTimerData> webTimer;
    TBeachDataHandle<const TBeachTimerData> frenzyTimer;
    TBeachDataHandle<const TBeachTimerData> messageTimer;
    FString supplyMessage;

public:
    mutable FBeachSupplyChangedEvent OnChangedEvent;
};
