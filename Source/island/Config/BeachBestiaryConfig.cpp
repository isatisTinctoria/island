#include "Config/BeachBestiaryConfig.h"
#include "BeachCampaign.h"
#include "Config/BeachConfigIds.h"

#include <algorithm>

FBeachBestiaryConfig::FBeachBestiaryConfig(FName InConfigId, std::vector<FBeachBestiaryEntryConfig> InEntries)
    : FBeachConfig(InConfigId)
    , Entries(MoveTemp(InEntries))
{
}

TUniquePtr<FBeachBestiaryConfig> FBeachBestiaryConfig::CreateDefaultConfig(const TArray<const FBeachEnemyConfig*>& EnemyConfigs)
{
    std::vector<FBeachBestiaryEntryConfig> Entries;
    for (const FBeachEnemyConfig* Enemy : EnemyConfigs)
    {
        if (!Enemy)
        {
            continue;
        }
        FBeachBestiaryEntryConfig Entry;
        Entry.EnemyKind = static_cast<int32>(EBeachEnemyKind::Count);
        for (int32 Kind = 0; Kind < static_cast<int32>(EBeachEnemyKind::Count); ++Kind)
        {
            if (BeachEnemyConfigId(static_cast<EBeachEnemyKind>(Kind)) == Enemy->GetConfigId())
            {
                Entry.EnemyKind = Kind;
                break;
            }
        }
        if (Entry.EnemyKind == static_cast<int32>(EBeachEnemyKind::Count))
        {
            continue;
        }
        Entry.SortOrder = Entry.EnemyKind;
        Entry.Name = Enemy->DisplayName;
        Entry.Description = Enemy->Description;
        Entry.IconName = Enemy->IconName;
        Entries.push_back(MoveTemp(Entry));
    }
    std::sort(Entries.begin(), Entries.end(), [](const FBeachBestiaryEntryConfig& A, const FBeachBestiaryEntryConfig& B)
    {
        return A.SortOrder < B.SortOrder;
    });
    return MakeUnique<FBeachBestiaryConfig>(BeachConfigIds::BestiaryDefault, MoveTemp(Entries));
}
