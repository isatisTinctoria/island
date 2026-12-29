#include "Config/BeachTimerConfig.h"

#include "Config/BeachConfigIds.h"

TUniquePtr<FBeachTimerConfig> FBeachTimerConfig::CreateDefaultConfig()
{
    return MakeUnique<FBeachTimerConfig>(BeachConfigIds::TimerRuntime);
}
