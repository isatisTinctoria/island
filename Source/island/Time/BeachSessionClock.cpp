#include "Time/BeachSessionClock.h"

#include "HAL/PlatformTime.h"

FBeachSessionClock::FBeachSessionClock()
    : AnchorUtc(FBeachDateTime::NowUtc())
    , MonotonicStartSeconds(FPlatformTime::Seconds())
{
}

FBeachSessionClock::FBeachSessionClock(const FBeachDateTime& InUtcAnchor, double InMonotonicStartSeconds)
    : AnchorUtc(InUtcAnchor)
    , MonotonicStartSeconds(InMonotonicStartSeconds)
{
}

FBeachDateTime FBeachSessionClock::Now() const
{
    return NowAtMonotonicSeconds(FPlatformTime::Seconds());
}

FBeachDateTime FBeachSessionClock::NowAtMonotonicSeconds(double MonotonicSeconds) const
{
    const double ElapsedSeconds = FMath::Max(0.0, MonotonicSeconds - MonotonicStartSeconds);
    return AnchorUtc + FBeachDateTime::FromSeconds(ElapsedSeconds);
}

void FBeachSessionClock::ResetAnchor(const FBeachDateTime& NewUtcAnchor)
{
    AnchorUtc = NewUtcAnchor;
    MonotonicStartSeconds = FPlatformTime::Seconds();
}
