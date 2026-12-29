#pragma once

#include "CoreMinimal.h"
#include "Time/BeachTimeProvider.h"

/**
 * Startup-anchored local clock. It samples system UTC once, then advances the
 * anchor by monotonic elapsed time. No network or NTP code is involved.
 */
class FBeachSessionClock final : public IBeachTimeProvider
{
public:
    FBeachSessionClock();
    FBeachSessionClock(const FBeachDateTime& InUtcAnchor, double InMonotonicStartSeconds);

    virtual FBeachDateTime Now() const override;
    FBeachDateTime NowAtMonotonicSeconds(double MonotonicSeconds) const;

    /** Future NTP synchronization can replace the UTC anchor without touching timer APIs. */
    void ResetAnchor(const FBeachDateTime& NewUtcAnchor);

    FBeachDateTime GetAnchorUtc() const { return AnchorUtc; }
    double GetMonotonicStartSeconds() const { return MonotonicStartSeconds; }

private:
    FBeachDateTime AnchorUtc;
    double MonotonicStartSeconds = 0.0;
};
