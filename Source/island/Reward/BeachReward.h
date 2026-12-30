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

/** A fixed, random-range or weighted-lucky reward template. */
struct FBeachReward
{
    int Type = 0;
    double Count = 0.0;
    std::pair<double, double> RandomBox{0.0, 0.0};
    std::vector<FBeachLuckyReward> LuckyBox;

    static FBeachReward Fixed(int InType, double InCount);
    static FBeachReward Random(int InType, double MinCount, double MaxCount);

    bool HasRandomBox() const { return RandomBox.second > 0.0; }
    /** True when no template expansion remains, including a concrete zero reward. */
    bool IsConcrete() const { return !HasRandomBox() && LuckyBox.empty() && std::isfinite(Count) && Count >= 0.0; }
};
