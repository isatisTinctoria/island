#pragma once

#include "CoreMinimal.h"
#include "Data/BeachResourceData.h"
#include "Data/BeachVanityData.h"
#include "Reward/BeachRewardList.h"

struct FBeachRewardInstantiateResult
{
    bool bSuccess = false;
    FBeachRewardList Rewards;
    FString Error;
};

struct FBeachRewardClaimResult
{
    bool bSuccess = false;
    FBeachRewardList Granted;
    FBeachRewardList Capped;
    FString Error;
};

class TBeachRewardService final
{
public:
    void Bind(TBeachResourceData* InResource, TBeachVanityData* InVanity)
    {
        Resource = InResource;
        Vanity = InVanity;
    }

    FBeachRewardInstantiateResult InstantiateRewards(const FBeachRewardList& Template, FRandomStream& Random, int32 MaxDepth = 16) const;
    bool ValidateClaim(FBeachRewardList Rewards, FString* OutError = nullptr) const;
    FBeachRewardClaimResult ClaimRewards(FBeachRewardList Rewards);

private:
    bool InstantiateOne(const FBeachReward& Template, FRandomStream& Random, int32 Depth, int32 MaxDepth, FBeachReward& OutReward, FString& OutError) const;

    TBeachResourceData* Resource = nullptr;
    TBeachVanityData* Vanity = nullptr;
};
