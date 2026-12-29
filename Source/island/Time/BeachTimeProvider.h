#pragma once

#include "CoreMinimal.h"
#include "Time/BeachDateTime.h"

/** Replaceable clock abstraction. Production uses the local anchored session clock; future NTP can implement this too. */
class IBeachTimeProvider
{
public:
    virtual ~IBeachTimeProvider() = default;
    virtual FBeachDateTime Now() const = 0;
};
