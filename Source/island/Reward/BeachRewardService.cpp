#include "Reward/BeachRewardService.h"

#include <cmath>

namespace
{
    bool IsIntegerResource(int32 Type)
    {
        return BeachResourceKey::IsKnownNumeric(Type) || BeachResourceKey::IsKnownVanity(Type);
    }
}

bool TBeachRewardService::InstantiateOne(
    const FBeachReward& Template,
    FRandomStream& Random,
    int32 Depth,
    int32 MaxDepth,
    FBeachReward& OutReward,
    FString& OutError) const
{
    if (Depth > MaxDepth)
    {
        OutError = TEXT("reward recursion depth exceeded");
        return false;
    }
    if (!std::isfinite(Template.Count) || Template.Count < 0.0 || !std::isfinite(Template.RandomBox.first) || !std::isfinite(Template.RandomBox.second))
    {
        OutError = TEXT("invalid reward count");
        return false;
    }
    if (Template.Count > 0.0)
    {
        OutReward = FBeachReward::Fixed(Template.Type, Template.Count);
        return true;
    }
    if (Template.HasRandomBox())
    {
        const double Min = Template.RandomBox.first;
        const double Max = Template.RandomBox.second;
        if (Min < 0.0 || Max < Min)
        {
            OutError = TEXT("invalid random range");
            return false;
        }
        double Count = 0.0;
        if (IsIntegerResource(Template.Type))
        {
            const int32 Low = static_cast<int32>(std::ceil(Min - 1.e-9));
            const int32 High = static_cast<int32>(std::floor(Max + 1.e-9));
            if (High < Low)
            {
                OutError = TEXT("random range contains no integer");
                return false;
            }
            Count = static_cast<double>(Random.RandRange(Low, High));
        }
        else
        {
            Count = Random.FRandRange(Min, Max);
        }
        OutReward = FBeachReward::Fixed(Template.Type, Count);
        return true;
    }
    if (!Template.LuckyBox.empty())
    {
        double TotalWeight = 0.0;
        for (const FBeachLuckyReward& Entry : Template.LuckyBox)
        {
            if (!Entry.Reward || !std::isfinite(Entry.Weight) || Entry.Weight < 0.0)
            {
                OutError = TEXT("invalid lucky-box entry");
                return false;
            }
            TotalWeight += Entry.Weight;
        }
        if (!std::isfinite(TotalWeight) || TotalWeight <= 0.0)
        {
            OutError = TEXT("lucky-box total weight must be positive");
            return false;
        }
        const double Roll = Random.FRand() * TotalWeight;
        double Cursor = 0.0;
        for (const FBeachLuckyReward& Entry : Template.LuckyBox)
        {
            Cursor += Entry.Weight;
            if (Entry.Weight > 0.0 && Roll <= Cursor)
            {
                return InstantiateOne(*Entry.Reward, Random, Depth + 1, MaxDepth, OutReward, OutError);
            }
        }
        OutError = TEXT("lucky-box selection failed");
        return false;
    }
    if (Template.Count == 0.0)
    {
        OutReward = FBeachReward::Fixed(Template.Type, 0.0);
        return true;
    }
    OutError = TEXT("uninstantiated reward");
    return false;
}

FBeachRewardInstantiateResult TBeachRewardService::InstantiateRewards(const FBeachRewardList& Template, FRandomStream& Random, int32 MaxDepth) const
{
    FBeachRewardInstantiateResult Result;
    for (const FBeachReward& Reward : Template.GetRewards())
    {
        FBeachReward Concrete;
        if (!InstantiateOne(Reward, Random, 0, MaxDepth, Concrete, Result.Error))
        {
            Result.bSuccess = false;
            Result.Rewards = FBeachRewardList();
            return Result;
        }
        if (Concrete.Count > 0.0)
        {
            Result.Rewards.Add(MoveTemp(Concrete));
        }
    }
    Result.bSuccess = Result.Rewards.Merge();
    if (!Result.bSuccess)
    {
        Result.Error = TEXT("instantiated rewards are not concrete");
    }
    return Result;
}

bool TBeachRewardService::ValidateClaim(FBeachRewardList Rewards, FString* OutError) const
{
    if (!Resource || !Vanity)
    {
        if (OutError) *OutError = TEXT("reward service is not bound");
        return false;
    }
    if (!Rewards.Merge())
    {
        if (OutError) *OutError = TEXT("reward template must be instantiated before claim");
        return false;
    }
    for (const FBeachReward& Reward : Rewards.GetRewards())
    {
        if (!std::isfinite(Reward.Count) || Reward.Count <= 0.0)
        {
            if (OutError) *OutError = TEXT("invalid concrete reward count");
            return false;
        }
        if (BeachResourceKey::IsVanity(Reward.Type))
        {
            if (!BeachResourceKey::IsKnownVanity(Reward.Type))
            {
                if (OutError) *OutError = TEXT("unknown vanity key");
                return false;
            }
        }
        else
        {
            if (!BeachResourceKey::IsKnownNumeric(Reward.Type)
                || !FMath::IsNearlyEqual(Reward.Count, FMath::RoundToDouble(Reward.Count), 1.e-9))
            {
                if (OutError) *OutError = TEXT("unknown resource key or fractional integer reward");
                return false;
            }
        }
    }
    return true;
}

FBeachRewardClaimResult TBeachRewardService::ClaimRewards(FBeachRewardList Rewards)
{
    FBeachRewardClaimResult Result;
    if (!ValidateClaim(Rewards, &Result.Error))
    {
        return Result;
    }
    Rewards.Merge();
    for (const FBeachReward& Reward : Rewards.GetRewards())
    {
        if (BeachResourceKey::IsVanity(Reward.Type))
        {
            if (Vanity->Grant(Reward.Type, Reward.Count))
            {
                Result.Granted.Add(FBeachReward::Fixed(Reward.Type, 1.0));
            }
            else
            {
                Result.Capped.Add(FBeachReward::Fixed(Reward.Type, 1.0));
            }
            continue;
        }
        if (!Resource->TryAdd(Reward.Type, Reward.Count))
        {
            Result.Error = TEXT("resource add failed");
            Result.bSuccess = false;
            return Result;
        }
        Result.Granted.Add(Reward);
    }
    Result.bSuccess = true;
    return Result;
}
