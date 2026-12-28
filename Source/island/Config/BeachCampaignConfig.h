#pragma once

#include "CoreMinimal.h"
#include "Config/BeachConfig.h"

/**
 * Immutable base rules for one in-level defence run.
 * Encounter rosters remain staged in LogicCluster for now.
 */
class FBeachCampaignConfig : public FBeachConfig
{
public:
    FBeachCampaignConfig(
        FName InConfigId,
        float InMaxBaseHealth,
        float InCombatStartDelay,
        float InWaveIntermissionDelay,
        float InAirPhaseRepair,
        int32 InInitialGroundWaves,
        int32 InFirstAirWaves,
        int32 InLaterAirWaves,
        int32 InFinalGroundWaves);

    const float MaxBaseHealth;
    const float CombatStartDelay;
    const float WaveIntermissionDelay;
    const float AirPhaseRepair;
    const int32 InitialGroundWaves;
    const int32 FirstAirWaves;
    const int32 LaterAirWaves;
    const int32 FinalGroundWaves;

    static TUniquePtr<FBeachCampaignConfig> CreateDefaultConfig();
};
