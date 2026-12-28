#include "Data/BeachCacheData.h"

FBeachCacheValue::FBeachCacheValue()
    : Value(std::monostate{})
{
}

FBeachCacheValue::FBeachCacheValue(bool InValue)
    : Value(InValue)
{
}

FBeachCacheValue::FBeachCacheValue(char InValue)
    : Value(InValue)
{
}

FBeachCacheValue::FBeachCacheValue(std::int32_t InValue)
    : Value(InValue)
{
}

FBeachCacheValue::FBeachCacheValue(std::int64_t InValue)
    : Value(InValue)
{
}

FBeachCacheValue::FBeachCacheValue(float InValue)
    : Value(InValue)
{
}

FBeachCacheValue::FBeachCacheValue(double InValue)
    : Value(InValue)
{
}

FBeachCacheValue::FBeachCacheValue(std::string InValue)
    : Value(std::move(InValue))
{
}

FBeachCacheValue::FBeachCacheValue(FBeachCacheArray InValue)
    : Value(std::move(InValue))
{
}

FBeachCacheValue::FBeachCacheValue(FBeachCacheMap InValue)
    : Value(std::move(InValue))
{
}

void FBeachCacheData::clear()
{
    Values.clear();
}

bool FBeachCacheData::contains(const std::string& Key) const
{
    return Values.find(Key) != Values.end();
}

bool FBeachCacheData::remove(const std::string& Key)
{
    return Values.erase(Key) > 0;
}

int FBeachCacheData::size() const
{
    return static_cast<int>(Values.size());
}

bool FBeachCacheData::isEmpty() const
{
    return Values.empty();
}

void FBeachCacheData::setBool(const std::string& Key, bool Value)
{
    Values.insert_or_assign(Key, FBeachCacheValue(Value));
}

void FBeachCacheData::setChar(const std::string& Key, char Value)
{
    Values.insert_or_assign(Key, FBeachCacheValue(Value));
}

void FBeachCacheData::setInt(const std::string& Key, std::int32_t Value)
{
    Values.insert_or_assign(Key, FBeachCacheValue(Value));
}

void FBeachCacheData::setLongLong(const std::string& Key, std::int64_t Value)
{
    Values.insert_or_assign(Key, FBeachCacheValue(Value));
}

void FBeachCacheData::setFloat(const std::string& Key, float Value)
{
    Values.insert_or_assign(Key, FBeachCacheValue(Value));
}

void FBeachCacheData::setDouble(const std::string& Key, double Value)
{
    Values.insert_or_assign(Key, FBeachCacheValue(Value));
}

void FBeachCacheData::setString(const std::string& Key, const std::string& Value)
{
    Values.insert_or_assign(Key, FBeachCacheValue(Value));
}

bool FBeachCacheData::getBool(const std::string& Key, bool DefaultValue) const
{
    bool Result = DefaultValue;
    tryGetBool(Key, Result);
    return Result;
}

char FBeachCacheData::getChar(const std::string& Key, char DefaultValue) const
{
    char Result = DefaultValue;
    tryGetChar(Key, Result);
    return Result;
}

std::int32_t FBeachCacheData::getInt(const std::string& Key, std::int32_t DefaultValue) const
{
    std::int32_t Result = DefaultValue;
    tryGetInt(Key, Result);
    return Result;
}

std::int64_t FBeachCacheData::getLongLong(const std::string& Key, std::int64_t DefaultValue) const
{
    std::int64_t Result = DefaultValue;
    tryGetLongLong(Key, Result);
    return Result;
}

float FBeachCacheData::getFloat(const std::string& Key, float DefaultValue) const
{
    float Result = DefaultValue;
    tryGetFloat(Key, Result);
    return Result;
}

double FBeachCacheData::getDouble(const std::string& Key, double DefaultValue) const
{
    double Result = DefaultValue;
    tryGetDouble(Key, Result);
    return Result;
}

std::string FBeachCacheData::getString(const std::string& Key, const std::string& DefaultValue) const
{
    std::string Result = DefaultValue;
    tryGetString(Key, Result);
    return Result;
}

bool FBeachCacheData::tryGetBool(const std::string& Key, bool& OutValue) const
{
    return tryGetValue(Key, OutValue);
}

bool FBeachCacheData::tryGetChar(const std::string& Key, char& OutValue) const
{
    return tryGetValue(Key, OutValue);
}

bool FBeachCacheData::tryGetInt(const std::string& Key, std::int32_t& OutValue) const
{
    return tryGetValue(Key, OutValue);
}

bool FBeachCacheData::tryGetLongLong(const std::string& Key, std::int64_t& OutValue) const
{
    return tryGetValue(Key, OutValue);
}

bool FBeachCacheData::tryGetFloat(const std::string& Key, float& OutValue) const
{
    return tryGetValue(Key, OutValue);
}

bool FBeachCacheData::tryGetDouble(const std::string& Key, double& OutValue) const
{
    return tryGetValue(Key, OutValue);
}

bool FBeachCacheData::tryGetString(const std::string& Key, std::string& OutValue) const
{
    return tryGetValue(Key, OutValue);
}

void FBeachCacheData::setArray(const std::string& Key, FBeachCacheArray Value)
{
    Values.insert_or_assign(Key, FBeachCacheValue(std::move(Value)));
}

void FBeachCacheData::setMap(const std::string& Key, FBeachCacheMap Value)
{
    Values.insert_or_assign(Key, FBeachCacheValue(std::move(Value)));
}

std::optional<FBeachCacheArray> FBeachCacheData::getArray(const std::string& Key) const
{
    FBeachCacheArray Result;
    if (tryGetArray(Key, Result))
    {
        return Result;
    }
    return std::nullopt;
}

std::optional<FBeachCacheMap> FBeachCacheData::getMap(const std::string& Key) const
{
    FBeachCacheMap Result;
    if (tryGetMap(Key, Result))
    {
        return Result;
    }
    return std::nullopt;
}

bool FBeachCacheData::tryGetArray(const std::string& Key, FBeachCacheArray& OutValue) const
{
    return tryGetValue(Key, OutValue);
}

bool FBeachCacheData::tryGetMap(const std::string& Key, FBeachCacheMap& OutValue) const
{
    return tryGetValue(Key, OutValue);
}

void FBeachCacheData::setValue(const std::string& Key, FBeachCacheValue Value)
{
    Values.insert_or_assign(Key, std::move(Value));
}

const FBeachCacheValue* FBeachCacheData::findValue(const std::string& Key) const
{
    const auto It = Values.find(Key);
    return It == Values.end() ? nullptr : &It->second;
}

FBeachCacheValue* FBeachCacheData::findValue(const std::string& Key)
{
    auto It = Values.find(Key);
    return It == Values.end() ? nullptr : &It->second;
}
