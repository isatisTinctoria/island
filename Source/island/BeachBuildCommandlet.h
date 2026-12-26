#pragma once
#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "BeachBuildCommandlet.generated.h"

UCLASS()
class UBeachBuildCommandlet : public UCommandlet
{
    GENERATED_BODY()
public:
    UBeachBuildCommandlet();
    virtual int32 Main(const FString& Params) override;
};
