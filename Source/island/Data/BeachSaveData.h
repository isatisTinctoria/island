#pragma once

#include "CoreMinimal.h"

/**
 * Base for pure C++ save payloads consumed by runtime Data.
 *
 * This is deliberately not a UObject. The existing USaveGame adapter will
 * only be responsible for persistence and will convert to these payloads.
 */
class FBeachSaveData
{
public:
    virtual ~FBeachSaveData() = default;
};
