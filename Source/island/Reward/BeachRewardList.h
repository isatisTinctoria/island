#pragma once

#include "CoreMinimal.h"
#include "Reward/BeachReward.h"

#include <vector>

/** 有序奖励集合；排序/合并只处理具体奖励。 */
class FBeachRewardList
{
public:
    void Add(FBeachReward Reward) { Rewards.push_back(MoveTemp(Reward)); }
    void Sort();
    /** 仍含模板或负数奖励时返回 false；失败时保持列表不变。 */
    bool Merge();
    bool IsConcrete() const;
    bool IsEmpty() const { return Rewards.empty(); }
    const std::vector<FBeachReward>& GetRewards() const { return Rewards; }
    std::vector<FBeachReward>& GetMutableRewards() { return Rewards; }

private:
    std::vector<FBeachReward> Rewards;
};
