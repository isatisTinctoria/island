#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "BeachProfileSaveGame.generated.h"

/** Version-1 out-of-game save. Old UBeachProfileSave files are intentionally ignored. */
UCLASS()
class ISLAND_API UBeachProfileSaveGame : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY() int32 Version = 1;
    UPROPERTY() TArray<FString> RecordLines;
};
