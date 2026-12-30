#pragma once

#include "Config/BeachConfig.h"
#include "Config/BeachEnemyConfig.h"

#include <vector>

struct FBeachBestiaryEntryConfig
{
    int32 EnemyKind = 0;
    int32 SortOrder = 0;
    FString Name;
    FString Description;
    FString IconName;
};

class FBeachBestiaryConfig final : public FBeachConfig
{
public:
    explicit FBeachBestiaryConfig(FName InConfigId, std::vector<FBeachBestiaryEntryConfig> InEntries);
    const std::vector<FBeachBestiaryEntryConfig>& GetEntries() const { return Entries; }
    static TUniquePtr<FBeachBestiaryConfig> CreateDefaultConfig(const TArray<const FBeachEnemyConfig*>& EnemyConfigs);

private:
    const std::vector<FBeachBestiaryEntryConfig> Entries;
};
