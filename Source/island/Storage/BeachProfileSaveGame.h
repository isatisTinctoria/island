#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "BeachProfileSaveGame.generated.h"

/** 版本 1 的局外存档；旧 UBeachProfileSave 文件会被有意忽略。 */
UCLASS()
class ISLAND_API UBeachProfileSaveGame : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY() int32 Version = 1;
    UPROPERTY() TArray<FString> RecordLines;
};
