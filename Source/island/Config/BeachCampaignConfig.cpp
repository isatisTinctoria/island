#include "Config/BeachCampaignConfig.h"

#include "Config/BeachConfigIds.h"

FBeachCampaignConfig::FBeachCampaignConfig(
    FName InConfigId,
    float InMaxBaseHealth,
    float InCombatStartDelay,
    float InWaveIntermissionDelay,
    float InAirPhaseRepair,
    int32 InInitialGroundWaves,
    int32 InFirstAirWaves,
    int32 InLaterAirWaves,
    int32 InFinalGroundWaves)
    : FBeachConfig(InConfigId)
    , MaxBaseHealth(InMaxBaseHealth)
    , CombatStartDelay(InCombatStartDelay)
    , WaveIntermissionDelay(InWaveIntermissionDelay)
    , AirPhaseRepair(InAirPhaseRepair)
    , InitialGroundWaves(InInitialGroundWaves)
    , FirstAirWaves(InFirstAirWaves)
    , LaterAirWaves(InLaterAirWaves)
    , FinalGroundWaves(InFinalGroundWaves)
{
}

TUniquePtr<FBeachCampaignConfig> FBeachCampaignConfig::CreateDefaultConfig()
{
    return MakeUnique<FBeachCampaignConfig>(
        BeachConfigIds::CampaignDefault,
        100.f,
        3.f,
        3.5f,
        18.f,
        2,
        1,
        2,
        3);
}
