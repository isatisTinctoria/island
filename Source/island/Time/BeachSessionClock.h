#pragma once

#include "CoreMinimal.h"
#include "Time/BeachTimeProvider.h"

/** 启动锚定的本地时钟：仅采样一次系统 UTC，之后按单调流逝时间推进锚点，不涉及网络或 NTP。 */
class FBeachSessionClock final : public IBeachTimeProvider
{
public:
    FBeachSessionClock();
    FBeachSessionClock(const FBeachDateTime& InUtcAnchor, double InMonotonicStartSeconds);

    virtual FBeachDateTime Now() const override;
    FBeachDateTime NowAtMonotonicSeconds(double MonotonicSeconds) const;

    /** 未来进行 NTP 同步时可以在不修改计时器 API 的情况下替换 UTC 锚点。 */
    void ResetAnchor(const FBeachDateTime& NewUtcAnchor);

    FBeachDateTime GetAnchorUtc() const { return AnchorUtc; }
    double GetMonotonicStartSeconds() const { return MonotonicStartSeconds; }

private:
    FBeachDateTime AnchorUtc;
    double MonotonicStartSeconds = 0.0;
};
