#pragma once

#include "CoreMinimal.h"

/** 不可变原生 C++ 玩法配置的基类。Config 对象在 GameInstance 启动时由 UBeachDataSubsystem 创建，并在其整个生命周期内存在；派生配置通过构造函数初始化的 const 成员暴露数值。 */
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
