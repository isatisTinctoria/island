#pragma once

#include "CoreMinimal.h"
#include "Config/BeachSupplyConfig.h"
#include "Data/BeachData.h"

DECLARE_MULTICAST_DELEGATE(FBeachSupplyChangedEvent);

/**
 * In-level temporary supply/buff state. Inventory counts and save data remain
 * in UBeachTravelSession until the economy/resource modules are migrated.
 */
class TBeachSupplyData final : public TBeachData<FBeachSupplyConfig>
{
    using Base = TBeachData<FBeachSupplyConfig>;

public:
    float GetWebUntil() const { return webUntil; }
    float GetFrenzyUntil() const { return frenzyUntil; }
    const FString& GetSupplyMessage() const { return supplyMessage; }
    float GetMessageUntil() const { return messageUntil; }

    bool IsWebActive(float Now) const
    {
        return Now < webUntil;
    }

    bool IsFrenzyActive(float Now) const
    {
        return Now < frenzyUntil;
    }

    float GetFireIntervalScale(float Now) const
    {
        return (IsWebActive(Now) ? config->WebFireIntervalMultiplier : 1.f)
            * (IsFrenzyActive(Now) ? config->FrenzyFireIntervalMultiplier : 1.f);
    }

    float GetRoundDamageScale(float Now) const
    {
        return IsFrenzyActive(Now) ? config->FrenzyDamageMultiplier : 1.f;
    }

    void ApplyWeb(float Now)
    {
        webUntil = FMath::Max(webUntil, Now + config->WebDuration);
        NotifyChanged();
    }

    void ClearWeb()
    {
        webUntil = 0.f;
        NotifyChanged();
    }

    void StartFrenzy(float Now)
    {
        frenzyUntil = Now + config->FrenzyDuration;
        NotifyChanged();
    }

    void SetMessage(const FString& Text, float Now)
    {
        supplyMessage = Text;
        messageUntil = Now + config->MessageDuration;
        NotifyChanged();
    }

    void ClearExpiredMessage(float Now)
    {
        if (Now > messageUntil && !supplyMessage.IsEmpty())
        {
            supplyMessage.Empty();
            NotifyChanged();
        }
    }

    float GetWineHeal() const
    {
        return config->WineHeal;
    }

    float GetFrenzyDuration() const
    {
        return config->FrenzyDuration;
    }

    void Initialize() override
    {
        Base::Initialize();
    }

    FBeachCacheData ToCacheData() override
    {
        cacheData.clear();
        return Base::ToCacheData();
    }

    void OnDestroy() override
    {
        supplyMessage.Empty();
        Base::OnDestroy();
    }

protected:
    void ReloadDataByConfig() override
    {
        Base::ReloadDataByConfig();
        check(config != nullptr);

        webUntil = 0.f;
        frenzyUntil = 0.f;
        messageUntil = 0.f;
        supplyMessage.Empty();
    }

    void ReloadDataByData(const FBeachCacheData& InData) override
    {
        Base::ReloadDataByData(InData);
    }

    void UpdateValue() override
    {
    }

private:
    void NotifyChanged() const
    {
        OnChangedEvent.Broadcast();
    }

    float webUntil = 0.f;
    float frenzyUntil = 0.f;
    float messageUntil = 0.f;
    FString supplyMessage;

public:
    /** Buff/message state notification; listeners read current values from this Data. */
    mutable FBeachSupplyChangedEvent OnChangedEvent;
};
