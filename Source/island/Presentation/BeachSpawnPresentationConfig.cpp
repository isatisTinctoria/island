#include "Presentation/BeachSpawnPresentationConfig.h"

FBeachSpawnPresentationConfig FBeachSpawnPresentationConfig::CreateDefault()
{
    auto Ground = [](float Distance = 2200.f) { return FBeachWavePresentationConfig(Distance, 0.f, 0.f, 1.f); };
    auto Air = [](float Distance, float HeightSpread, float LaneScale)
    {
        return FBeachWavePresentationConfig(Distance, 200.f, HeightSpread, LaneScale);
    };
    TArray<FBeachStagePresentationConfig> Stages;
    Stages.Add(FBeachStagePresentationConfig(1, {Ground(), Ground()}, {Air(3200.f, 130.f, 1.35f)}));
    Stages.Add(FBeachStagePresentationConfig(2, {Ground(), Ground()}, {Air(3200.f, 175.f, 1.55f), Air(3100.f, 220.f, 1.9f)}));
    Stages.Add(FBeachStagePresentationConfig(3, {Ground(), Ground(), Ground()}, TArray<FBeachWavePresentationConfig>{}));

    return FBeachSpawnPresentationConfig(
        1000.f, 0.4f, 1.35f, 200.f,
        550.f, 3000.f, 1200.f, 1800.f, 0.60f, 480.f, 8.f,
        650.f, 1700.f, 300.f, 420.f,
        1.f, 100.f, 5.f, 4500.f, 750.f,
        125.f, 88.f, 75.f, 35.f, 3,
        {0.f, -220.f, 220.f, -420.f, 420.f},
        {0.f, -280.f, 280.f, -560.f, 560.f, -840.f, 840.f},
        {0.f, -220.f, 220.f, -440.f, 440.f, -660.f, 660.f},
        MoveTemp(Stages));
}
