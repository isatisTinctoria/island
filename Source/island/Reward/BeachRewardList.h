#pragma once

#include "CoreMinimal.h"
#include "Reward/BeachReward.h"

#include <vector>

/** Ordered reward collection. Sort/merge operate only on concrete rewards. */
class FBeachRewardList
{
public:
    void Add(FBeachReward Reward) { Rewards.push_back(MoveTemp(Reward)); }
    void Sort();
    /** Returns false when a template/negative reward remains; leaves the list unchanged on failure. */
    bool Merge();
    bool IsConcrete() const;
    bool IsEmpty() const { return Rewards.empty(); }
    const std::vector<FBeachReward>& GetRewards() const { return Rewards; }
    std::vector<FBeachReward>& GetMutableRewards() { return Rewards; }

private:
    std::vector<FBeachReward> Rewards;
};
