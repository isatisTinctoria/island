#include "Reward/BeachReward.h"

FBeachLuckyReward::FBeachLuckyReward(const std::shared_ptr<const FBeachReward>& InReward, double InWeight)
    : Reward(InReward)
    , Weight(InWeight)
{
}

FBeachReward FBeachReward::Fixed(int InType, double InCount)
{
    FBeachReward Result;
    Result.Type = InType;
    Result.Count = InCount;
    return Result;
}

FBeachReward FBeachReward::Random(int InType, double MinCount, double MaxCount)
{
    FBeachReward Result;
    Result.Type = InType;
    Result.RandomBox = {MinCount, MaxCount};
    return Result;
}
