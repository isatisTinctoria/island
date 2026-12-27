#pragma once

#include "CoreMinimal.h"

/**
 * Base for immutable, native C++ gameplay configuration.
 *
 * Config objects are created by UBeachDataSubsystem when the game instance
 * starts and live for its entire lifetime. Derived configs expose their
 * values as const members initialized by their constructors.
 */
class FBeachConfig
{
public:
    explicit FBeachConfig(FName InConfigId)
        : ConfigId(InConfigId)
    {
    }

    virtual ~FBeachConfig() = default;

    FBeachConfig(const FBeachConfig&) = delete;
    FBeachConfig& operator=(const FBeachConfig&) = delete;

    FName GetConfigId() const
    {
        return ConfigId;
    }

private:
    const FName ConfigId;
};
