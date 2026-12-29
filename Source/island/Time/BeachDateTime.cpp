#include "Time/BeachDateTime.h"

namespace
{
    FString SecondsComponent(int64 SecondsWhole, int64 MillisecondPart)
    {
        if (MillisecondPart == 0)
        {
            return FString::Printf(TEXT("%lld秒"), SecondsWhole);
        }
        FString Fraction = FString::Printf(TEXT("%03lld"), MillisecondPart);
        while (Fraction.EndsWith(TEXT("0")))
        {
            Fraction = Fraction.LeftChop(1);
        }
        return FString::Printf(TEXT("%lld.%s秒"), SecondsWhole, *Fraction);
    }
}

FBeachDateTime FBeachDateTime::FromMilliseconds(int64 InMilliseconds)
{
    return FBeachDateTime(InMilliseconds, true);
}

FBeachDateTime FBeachDateTime::FromSeconds(double InSeconds)
{
    return FromMilliseconds(static_cast<int64>(FMath::RoundToDouble(InSeconds * 1000.0)));
}

FBeachDateTime FBeachDateTime::FromCalendar(
    int32 InYear,
    int32 InMonth,
    int32 InDay,
    int32 InHour,
    int32 InMinute,
    int32 InSecond,
    int32 InMillisecond)
{
    const FDateTime Value(InYear, InMonth, InDay, InHour, InMinute, InSecond, InMillisecond);
    return FromMilliseconds(Value.GetTicks() / ETimespan::TicksPerMillisecond);
}

FBeachDateTime FBeachDateTime::FromUnixMilliseconds(int64 UnixMilliseconds)
{
    const FDateTime UnixEpoch(1970, 1, 1);
    return FromMilliseconds(UnixEpoch.GetTicks() / ETimespan::TicksPerMillisecond + UnixMilliseconds);
}

FBeachDateTime FBeachDateTime::NowUtc()
{
    return FromMilliseconds(FDateTime::UtcNow().GetTicks() / ETimespan::TicksPerMillisecond);
}

int32 FBeachDateTime::GetYear() const
{
    return IsValidCalendarTime() ? FDateTime(Milliseconds * ETimespan::TicksPerMillisecond).GetYear() : 0;
}

int32 FBeachDateTime::GetMonth() const
{
    return IsValidCalendarTime() ? FDateTime(Milliseconds * ETimespan::TicksPerMillisecond).GetMonth() : 0;
}

int32 FBeachDateTime::GetDay() const
{
    return IsValidCalendarTime() ? FDateTime(Milliseconds * ETimespan::TicksPerMillisecond).GetDay() : 0;
}

int32 FBeachDateTime::GetHour() const
{
    return IsValidCalendarTime() ? FDateTime(Milliseconds * ETimespan::TicksPerMillisecond).GetHour() : 0;
}

int32 FBeachDateTime::GetMinute() const
{
    return IsValidCalendarTime() ? FDateTime(Milliseconds * ETimespan::TicksPerMillisecond).GetMinute() : 0;
}

int32 FBeachDateTime::GetSecond() const
{
    return IsValidCalendarTime() ? FDateTime(Milliseconds * ETimespan::TicksPerMillisecond).GetSecond() : 0;
}

int32 FBeachDateTime::GetMillisecond() const
{
    if (Milliseconds >= 0)
    {
        return static_cast<int32>(Milliseconds % 1000);
    }
    return static_cast<int32>((Milliseconds % 1000 + 1000) % 1000);
}

FString FBeachDateTime::toString() const
{
    const bool bNegative = Milliseconds < 0;
    const uint64 Absolute = bNegative
        ? static_cast<uint64>(-(Milliseconds + 1)) + 1
        : static_cast<uint64>(Milliseconds);
    if (Absolute < 1000)
    {
        return FString::Printf(TEXT("%s%llu毫秒"), bNegative ? TEXT("-") : TEXT(""), Absolute);
    }

    const int64 TotalSeconds = static_cast<int64>(Absolute / 1000);
    const int64 Hours = TotalSeconds / 3600;
    const int64 Minutes = (TotalSeconds % 3600) / 60;
    const int64 Seconds = TotalSeconds % 60;
    const int64 Millis = static_cast<int64>(Absolute % 1000);
    const FString Sign = bNegative ? TEXT("-") : TEXT("");
    if (Hours > 0)
    {
        FString Sec = SecondsComponent(Seconds, Millis);
        if (Seconds < 10)
        {
            Sec = FString::Printf(TEXT("0%s"), *Sec);
        }
        return FString::Printf(TEXT("%s%lld时%02lld分%s"), *Sign, Hours, Minutes, *Sec);
    }
    if (Minutes > 0)
    {
        FString Sec = SecondsComponent(Seconds, Millis);
        if (Seconds < 10)
        {
            Sec = FString::Printf(TEXT("0%s"), *Sec);
        }
        return FString::Printf(TEXT("%s%lld分%s"), *Sign, Minutes, *Sec);
    }
    if (Millis == 0)
    {
        return FString::Printf(TEXT("%s%lld秒"), *Sign, Seconds);
    }
    return FString::Printf(TEXT("%s%s"), *Sign, *SecondsComponent(Seconds, Millis));
}

FString FBeachDateTime::toDateTimeString() const
{
    if (!IsValidCalendarTime())
    {
        return FString::Printf(TEXT("Invalid(%lldms)"), Milliseconds);
    }
    return FString::Printf(
        TEXT("%04d年%02d月%02d日 %02d时%02d分%02d秒.%03d"),
        GetYear(), GetMonth(), GetDay(), GetHour(), GetMinute(), GetSecond(), GetMillisecond());
}
