#pragma once

#include "CoreMinimal.h"

#include <memory>
#include <cmath>
#include <utility>
#include <vector>

struct FBeachReward;

struct FBeachLuckyReward
{
    FBeachLuckyReward() = default;
    FBeachLuckyReward(const std::shared_ptr<const FBeachReward>& InReward, double InWeight);

    std::shared_ptr<const FBeachReward> Reward;
    double Weight = 0.0;
};

/** 固定、随机范围或加权幸运奖励模板。 */
struct FBeachReward
{
    int Type = 0;
    double Count = 0.0;
    std::pair<double, double> RandomBox{0.0, 0.0};
    std::vector<FBeachLuckyReward> LuckyBox;

    static FBeachReward Fixed(int InType, double InCount);
    static FBeachReward Random(int InType, double MinCount, double MaxCount);

    bool HasRandomBox() const { return RandomBox.second > 0.0; }
    /** 不存在待展开模板时为 true，具体零奖励也视为已展开。 */
    bool IsConcrete() const { return !HasRandomBox() && LuckyBox.empty() && std::isfinite(Count) && Count >= 0.0; }
};
