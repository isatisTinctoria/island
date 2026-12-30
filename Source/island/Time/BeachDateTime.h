#pragma once

#include "CoreMinimal.h"

/** 纯 C++ 时间值：以年为最高日历分量、毫秒精度。同一类型既保存 UTC 绝对时间戳，也保存带符号时长；算术采用线性流逝时间。规范值为自 0001-01-01 00:00:00 起的毫秒数。 */
struct FBeachDateTime
{
public:
    FBeachDateTime() = default;

    static FBeachDateTime FromMilliseconds(int64 InMilliseconds);
    static FBeachDateTime FromSeconds(double InSeconds);
    static FBeachDateTime FromCalendar(
        int32 InYear,
        int32 InMonth,
        int32 InDay,
        int32 InHour = 0,
        int32 InMinute = 0,
        int32 InSecond = 0,
        int32 InMillisecond = 0);
    static FBeachDateTime FromUnixMilliseconds(int64 UnixMilliseconds);
    static FBeachDateTime NowUtc();

    int64 toInt() const { return Milliseconds; }
    int64 toMillisecond() const { return Milliseconds; }
    int64 toSecond() const { return Milliseconds / 1000; }
    double toDouble() const { return static_cast<double>(Milliseconds) / 1000.0; }

    /** 供 UI 使用的中文时长文本，例如“1时02分03.456秒”。 */
    FString toString() const;
    /** 绝对 UTC 时间戳的日历显示文本。 */
    FString toDateTimeString() const;

    /** 日历时间戳为 true；时长值也可由各分量检查。 */
    bool IsValidCalendarTime() const { return Milliseconds >= 0; }
    int32 GetYear() const;
    int32 GetMonth() const;
    int32 GetDay() const;
    int32 GetHour() const;
    int32 GetMinute() const;
    int32 GetSecond() const;
    int32 GetMillisecond() const;

    bool IsZero() const { return Milliseconds == 0; }
    bool IsNegative() const { return Milliseconds < 0; }

    FBeachDateTime operator+(const FBeachDateTime& Other) const
    {
        return FromMilliseconds(Milliseconds + Other.Milliseconds);
    }
    FBeachDateTime operator-(const FBeachDateTime& Other) const
    {
        return FromMilliseconds(Milliseconds - Other.Milliseconds);
    }
    FBeachDateTime& operator+=(const FBeachDateTime& Other)
    {
        Milliseconds += Other.Milliseconds;
        return *this;
    }
    FBeachDateTime& operator-=(const FBeachDateTime& Other)
    {
        Milliseconds -= Other.Milliseconds;
        return *this;
    }
    FBeachDateTime operator-() const
    {
        return FromMilliseconds(-Milliseconds);
    }
    FBeachDateTime operator*(double Scale) const
    {
        return FromMilliseconds(static_cast<int64>(FMath::RoundToDouble(static_cast<double>(Milliseconds) * Scale)));
    }
    FBeachDateTime operator*(int64 Scale) const
    {
        return FromMilliseconds(Milliseconds * Scale);
    }
    FBeachDateTime operator*(int32 Scale) const
    {
        return *this * static_cast<int64>(Scale);
    }
    FBeachDateTime operator/(double Scale) const
    {
        return Scale == 0.0 ? FBeachDateTime() : FromMilliseconds(static_cast<int64>(FMath::RoundToDouble(static_cast<double>(Milliseconds) / Scale)));
    }
    FBeachDateTime operator/(int64 Scale) const
    {
        return Scale == 0 ? FBeachDateTime() : FromMilliseconds(Milliseconds / Scale);
    }
    FBeachDateTime operator/(int32 Scale) const
    {
        return *this / static_cast<int64>(Scale);
    }
    double operator/(const FBeachDateTime& Other) const
    {
        return Other.Milliseconds == 0 ? 0.0 : static_cast<double>(Milliseconds) / static_cast<double>(Other.Milliseconds);
    }
    FBeachDateTime& operator++()
    {
        ++Milliseconds;
        return *this;
    }
    FBeachDateTime operator++(int)
    {
        const FBeachDateTime Previous = *this;
        ++Milliseconds;
        return Previous;
    }
    FBeachDateTime& operator--()
    {
        --Milliseconds;
        return *this;
    }
    FBeachDateTime operator--(int)
    {
        const FBeachDateTime Previous = *this;
        --Milliseconds;
        return Previous;
    }

    friend FBeachDateTime operator*(double Scale, const FBeachDateTime& Time) { return Time * Scale; }
    friend FBeachDateTime operator*(int64 Scale, const FBeachDateTime& Time) { return Time * Scale; }
    friend FBeachDateTime operator*(int32 Scale, const FBeachDateTime& Time) { return Time * Scale; }

    bool operator==(const FBeachDateTime& Other) const { return Milliseconds == Other.Milliseconds; }
    bool operator!=(const FBeachDateTime& Other) const { return Milliseconds != Other.Milliseconds; }
    bool operator<(const FBeachDateTime& Other) const { return Milliseconds < Other.Milliseconds; }
    bool operator<=(const FBeachDateTime& Other) const { return Milliseconds <= Other.Milliseconds; }
    bool operator>(const FBeachDateTime& Other) const { return Milliseconds > Other.Milliseconds; }
    bool operator>=(const FBeachDateTime& Other) const { return Milliseconds >= Other.Milliseconds; }

private:
    explicit FBeachDateTime(int64 InMilliseconds, bool) : Milliseconds(InMilliseconds) {}

    int64 Milliseconds = 0;
};
