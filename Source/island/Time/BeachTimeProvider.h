#pragma once

#include "CoreMinimal.h"
#include "Time/BeachDateTime.h"

/** 可替换的时钟抽象。正式实现使用本地锚定会话时钟；未来 NTP 也可实现此接口。 */
class IBeachTimeProvider
{
public:
    virtual ~IBeachTimeProvider() = default;
    virtual FBeachDateTime Now() const = 0;
};
