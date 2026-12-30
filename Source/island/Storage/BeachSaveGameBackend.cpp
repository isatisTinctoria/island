#include "Storage/BeachSaveGameBackend.h"
#include "Storage/BeachProfileSaveGame.h"
#include "Kismet/GameplayStatics.h"

namespace
{
    const TCHAR* MapKeys[] = {TEXT("values"), TEXT("statuses"), TEXT("purchase_counts"), TEXT("kills")};

    using FTopMaps = std::unordered_map<std::string, FBeachCacheMap>;
}

bool FBeachSaveGameBackend::Load(TArray<FBeachStorageRecord>& OutRecords)
{
    OutRecords.Reset();
    if (!UGameplayStatics::DoesSaveGameExist(SlotName, 0))
    {
        return true;
    }
    SaveObject.Reset(Cast<UBeachProfileSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, 0)));
    if (!SaveObject.IsValid() || SaveObject->Version != 1)
    {
        return true;
    }
    TMap<FString, int32> ByGuid;
    TArray<FTopMaps> MapsByRecord;
    for (const FString& Line : SaveObject->RecordLines)
    {
        TArray<FString> Parts;
        Line.ParseIntoArray(Parts, TEXT("|"), false);
        if (Parts.Num() >= 5 && Parts[0] == TEXT("R"))
        {
            FBeachStorageRecord Record;
            FGuid::Parse(Parts[1], Record.Guid);
            Record.Domain = FName(*Parts[2]);
            Record.ConfigId = FName(*Parts[3]);
            Record.SchemaVersion = FCString::Atoi(*Parts[4]);
            if (!Record.Guid.IsValid()) continue;
            ByGuid.Add(Parts[1], OutRecords.Num());
            OutRecords.Add(MoveTemp(Record));
            MapsByRecord.AddDefaulted();
        }
        else if (Parts.Num() >= 6 && Parts[0] == TEXT("M"))
        {
            const int32* Index = ByGuid.Find(Parts[1]);
            if (!Index) continue;
            FBeachCacheMap& Values = MapsByRecord[*Index][std::string(TCHAR_TO_UTF8(*Parts[2]))];
            std::string EntryKey(TCHAR_TO_UTF8(*Parts[3]));
            if (Parts[4] == TEXT("d"))
                Values[EntryKey] = FBeachCacheValue(FCString::Atod(*Parts[5]));
            else if (Parts[4] == TEXT("i"))
                Values[EntryKey] = FBeachCacheValue(static_cast<int32>(FCString::Atoi(*Parts[5])));
            else if (Parts[4] == TEXT("l"))
                Values[EntryKey] = FBeachCacheValue(FCString::Atoi64(*Parts[5]));
        }
    }
    for (int32 Index = 0; Index < OutRecords.Num(); ++Index)
    {
        for (const auto& Pair : MapsByRecord[Index])
        {
            OutRecords[Index].CacheData.setMap(Pair.first, Pair.second);
        }
    }
    return true;
}

bool FBeachSaveGameBackend::Save(const TArray<FBeachStorageRecord>& Records)
{
    SaveObject.Reset(NewObject<UBeachProfileSaveGame>());
    SaveObject->Version = 1;
    for (const FBeachStorageRecord& Record : Records)
    {
        const FString Guid = Record.Guid.ToString();
        SaveObject->RecordLines.Add(FString::Printf(TEXT("R|%s|%s|%s|%d"), *Guid, *Record.Domain.ToString(), *Record.ConfigId.ToString(), Record.SchemaVersion));
        for (const TCHAR* MapKey : MapKeys)
        {
            FBeachCacheMap Map;
            const std::string Key(TCHAR_TO_UTF8(MapKey));
            if (!Record.CacheData.tryGetMap(Key, Map)) continue;
            for (const auto& Pair : Map)
            {
                if (const double* D = std::get_if<double>(&Pair.second.Value))
                    SaveObject->RecordLines.Add(FString::Printf(TEXT("M|%s|%s|%s|d|%.17g"), *Guid, MapKey, UTF8_TO_TCHAR(Pair.first.c_str()), *D));
                else if (const int32* I = std::get_if<int32>(&Pair.second.Value))
                    SaveObject->RecordLines.Add(FString::Printf(TEXT("M|%s|%s|%s|i|%d"), *Guid, MapKey, UTF8_TO_TCHAR(Pair.first.c_str()), *I));
                else if (const int64* L = std::get_if<int64>(&Pair.second.Value))
                    SaveObject->RecordLines.Add(FString::Printf(TEXT("M|%s|%s|%s|l|%lld"), *Guid, MapKey, UTF8_TO_TCHAR(Pair.first.c_str()), *L));
            }
        }
    }
    return UGameplayStatics::SaveGameToSlot(SaveObject.Get(), SlotName, 0);
}
