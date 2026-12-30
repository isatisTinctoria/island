#include "Reward/BeachRewardList.h"

#include <algorithm>

void FBeachRewardList::Sort()
{
    std::stable_sort(Rewards.begin(), Rewards.end(), [](const FBeachReward& A, const FBeachReward& B)
    {
        return A.Type < B.Type;
    });
}

bool FBeachRewardList::IsConcrete() const
{
    for (const FBeachReward& Reward : Rewards)
    {
        if (!Reward.IsConcrete())
        {
            return false;
        }
    }
    return true;
}

bool FBeachRewardList::Merge()
{
    if (!IsConcrete())
    {
        return false;
    }
    Sort();
    std::vector<FBeachReward> Merged;
    for (const FBeachReward& Reward : Rewards)
    {
        if (Reward.Count <= 0.0)
        {
            continue;
        }
        if (!Merged.empty() && Merged.back().Type == Reward.Type)
        {
            Merged.back().Count += Reward.Count;
        }
        else
        {
            Merged.push_back(FBeachReward::Fixed(Reward.Type, Reward.Count));
        }
    }
    Rewards = MoveTemp(Merged);
    return true;
}
