#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

struct FBeachCacheValue;

using FBeachCacheArray = std::vector<FBeachCacheValue>;
using FBeachCacheMap = std::unordered_map<std::string, FBeachCacheValue>;

/** 缓存中的一个显式类型值。值类型集合有意保持封闭，持久化只需编码这些分支；嵌套数组和映射用于表达复合值，不保存任意 C++ 对象或运行时指针。 */
struct FBeachCacheValue
{
    using Storage = std::variant<
        std::monostate,
        bool,
        char,
        std::int32_t,
        std::int64_t,
        float,
        double,
        std::string,
        FBeachCacheArray,
        FBeachCacheMap>;

    Storage Value;

    FBeachCacheValue();
    FBeachCacheValue(bool InValue);
    FBeachCacheValue(char InValue);
    FBeachCacheValue(std::int32_t InValue);
    FBeachCacheValue(std::int64_t InValue);
    FBeachCacheValue(float InValue);
    FBeachCacheValue(double InValue);
    FBeachCacheValue(std::string InValue);
    FBeachCacheValue(FBeachCacheArray InValue);
    FBeachCacheValue(FBeachCacheMap InValue);
};

/** 只用于数据加载/导出暂存的有类型值存储。运行时字段始终以所属 Data 对象为准。缺失键和错误类型不抛异常：检查式读取报告失败，便捷读取返回指定默认值。 */
class FBeachCacheData
{
public:
    FBeachCacheData() = default;
    FBeachCacheData(const FBeachCacheData&) = default;
    FBeachCacheData(FBeachCacheData&&) noexcept = default;
    FBeachCacheData& operator=(const FBeachCacheData&) = default;
    FBeachCacheData& operator=(FBeachCacheData&&) noexcept = default;

    void clear();
    bool contains(const std::string& Key) const;
    bool remove(const std::string& Key);
    int size() const;
    bool isEmpty() const;

    void setBool(const std::string& Key, bool Value);
    void setChar(const std::string& Key, char Value);
    void setInt(const std::string& Key, std::int32_t Value);
    void setLongLong(const std::string& Key, std::int64_t Value);
    void setFloat(const std::string& Key, float Value);
    void setDouble(const std::string& Key, double Value);
    void setString(const std::string& Key, const std::string& Value);

    bool getBool(const std::string& Key, bool DefaultValue = false) const;
    char getChar(const std::string& Key, char DefaultValue = 0) const;
    std::int32_t getInt(const std::string& Key, std::int32_t DefaultValue = 0) const;
    std::int64_t getLongLong(const std::string& Key, std::int64_t DefaultValue = 0) const;
    float getFloat(const std::string& Key, float DefaultValue = 0.f) const;
    double getDouble(const std::string& Key, double DefaultValue = 0.0) const;
    std::string getString(const std::string& Key, const std::string& DefaultValue = {}) const;

    bool tryGetBool(const std::string& Key, bool& OutValue) const;
    bool tryGetChar(const std::string& Key, char& OutValue) const;
    bool tryGetInt(const std::string& Key, std::int32_t& OutValue) const;
    bool tryGetLongLong(const std::string& Key, std::int64_t& OutValue) const;
    bool tryGetFloat(const std::string& Key, float& OutValue) const;
    bool tryGetDouble(const std::string& Key, double& OutValue) const;
    bool tryGetString(const std::string& Key, std::string& OutValue) const;

    void setArray(const std::string& Key, FBeachCacheArray Value);
    void setMap(const std::string& Key, FBeachCacheMap Value);

    std::optional<FBeachCacheArray> getArray(const std::string& Key) const;
    std::optional<FBeachCacheMap> getMap(const std::string& Key) const;

    bool tryGetArray(const std::string& Key, FBeachCacheArray& OutValue) const;
    bool tryGetMap(const std::string& Key, FBeachCacheMap& OutValue) const;

    void setValue(const std::string& Key, FBeachCacheValue Value);
    const FBeachCacheValue* findValue(const std::string& Key) const;
    FBeachCacheValue* findValue(const std::string& Key);

    template <class T>
    bool tryGetValue(const std::string& Key, T& OutValue) const
    {
        const auto It = Values.find(Key);
        if (It == Values.end())
        {
            return false;
        }

        const T* Found = std::get_if<T>(&It->second.Value);
        if (Found == nullptr)
        {
            return false;
        }

        OutValue = *Found;
        return true;
    }

    template <class T>
    std::optional<T> getValue(const std::string& Key) const
    {
        T Result{};
        if (tryGetValue(Key, Result))
        {
            return Result;
        }

        return std::nullopt;
    }

    template <class T>
    void setVector(const std::string& Key, const std::vector<T>& InValues)
    {
        FBeachCacheArray Result;
        Result.reserve(InValues.size());
        for (const T& Value : InValues)
        {
            Result.emplace_back(Value);
        }

        setArray(Key, std::move(Result));
    }

    template <class T>
    std::optional<std::vector<T>> getVector(const std::string& Key) const
    {
        const std::optional<FBeachCacheArray> Array = getArray(Key);
        if (!Array.has_value())
        {
            return std::nullopt;
        }

        std::vector<T> Result;
        Result.reserve(Array->size());
        for (const FBeachCacheValue& Element : *Array)
        {
            const T* Found = std::get_if<T>(&Element.Value);
            if (Found == nullptr)
            {
                return std::nullopt;
            }
            Result.push_back(*Found);
        }

        return Result;
    }

private:
    std::unordered_map<std::string, FBeachCacheValue> Values;
};
