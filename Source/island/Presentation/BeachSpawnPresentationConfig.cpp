#include "Presentation/BeachSpawnPresentationConfig.h"

FBeachSpawnPresentationConfig FBeachSpawnPresentationConfig::CreateDefault()
{
    return FBeachSpawnPresentationConfig(
        1000.f, 0.4f, 1.35f, 200.f,
        550.f, 3000.f, 1200.f, 1800.f, 0.60f, 480.f, 8.f,
        650.f, 1700.f, 300.f, 420.f,
        1.f, 100.f, 5.f, 4500.f, 750.f,
        125.f, 88.f, 75.f, 35.f, 3,
        {0.f, -220.f, 220.f, -420.f, 420.f},
        {0.f, -280.f, 280.f, -560.f, 560.f, -840.f, 840.f},
        {0.f, -220.f, 220.f, -440.f, 440.f, -660.f, 660.f});
}
