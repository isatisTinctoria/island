# 海岛防御架构基础层

当前分支 `dev-0.1.0` 的状态是“基础框架完成，玩法迁移尚未开始”。旧的
GameMode、敌人 Actor、UI 和蓝图生成逻辑仍在驱动现有游戏；新框架只在
会话启动时创建配置、注册处理器和逻辑入口，不改变旧玩法的数值。

## 分层与命名

| 层 | 形式 | 职责 |
|---|---|---|
| Config | 纯 C++ `FXXXConfig` | 不可变配置，值由构造函数初始化 |
| Data | 纯 C++ 模板 `TXXXData<TConfig>` | 一个实体的可变运行时状态 |
| Handler | 纯 C++ 模板 `TBeachDataHandler<TData>` | 查找配置、创建 Data、调用生命周期 |
| Object | `UCLASS`，后续以 `XXXObject` 命名 | 持有 Data，负责场景表现和引擎交互 |
| Logic | `UBeachLogicCluster` | 后续承载跨模块玩法流程 |
| Host | `UBeachDataSubsystem` | GameInstance 级宿主，拥有 Config/Handler/EventHub |

Config 字段声明为 `const`，Config 之间的引用也只能是指向其他 Config 的
`const` 裸指针。Data 的 `config` 是基类 `TBeachData<TConfig>` 中的强类型
裸指针，不需要转换，也不参与 UObject GC。

## 文件

```text
Source/island/Config/
    BeachConfig.h                 FBeachConfig 基类
    BeachEnemyConfig.h/.cpp       五类敌人的不可变配置
Source/island/Data/
    BeachSaveData.h               Data 读取的纯 C++ 存档负载基类
    BeachData.h                   TBeachData<TConfig> 基类
    BeachDataHandler.h            TBeachDataHandler<TData>
    BeachEnemyData.h              敌人运行时数据模板
    BeachEnemyDataHandler.h       敌人 Data 的处理器别名
Source/island/Events/
    BeachEventHub.h               强类型事件中心，目前包含 HealthChanged
Source/island/Logic/
    BeachLogicCluster.h/.cpp       逻辑层入口骨架
Source/island/System/
    BeachDataSubsystem.h/.cpp     GameInstance 级宿主
Source/island/Tests/
    BeachFrameworkTests.cpp       框架自动化测试
```

## Data 的固定生命周期

`TBeachData<TConfig>` 只定义五个纯虚函数：

1. `Initialize()`：创建对象内部的容器、辅助对象和指针。
2. `ReloadDataByConfig()`：从 `config` 读取基础值，重置为干净的运行状态。
3. `ReloadDataByData()`：仅在提供了 `FBeachSaveData` 时调用，覆盖存档字段。
4. `UpdateValue()`：在配置和存档全部加载后计算最终值、重建派生关系。
5. `OnDestroy()`：解除关联，随后 Handler 释放对象。

Data 不依赖 World、Actor、Widget 或 UObject 反射。Data 不订阅 UI 事件，
也不在加载阶段广播事件。

Handler 创建 Data 的顺序固定为：

```text
MakeUnique<TData>()
    -> data->config = Config
    -> data->eventHub = EventHub
    -> data->saveData = SaveData
    -> data->RuntimeId = ++NextRuntimeId
    -> Initialize()
    -> ReloadDataByConfig()
    -> [ReloadDataByData()]
    -> UpdateValue()
```

`TBeachDataHandler<TData>::DestroyData` 先调用 `OnDestroy()`，再 `Reset()`。
Handler 不拥有 Config，也不拥有实体 Data；后续实体 Data 由 Object 的
`TUniquePtr<TData>` 持有。

## 启动与关闭

```text
GameInstance 启动
    -> UBeachDataSubsystem::Initialize()
    -> 创建 5 个 FBeachEnemyConfig
    -> 创建并初始化 TBeachEnemyDataHandler
    -> 创建 FBeachEventHub
-> GameMode::BeginPlay()
    -> 创建 UBeachLogicCluster，注入 DataSubsystem 与 EventHub
```

关闭顺序：

```text
GameMode::EndPlay()
    -> LogicCluster::Shutdown()
-> UBeachDataSubsystem::Deinitialize()
    -> 释放 Handler / 清空事件订阅 / 销毁 EventHub
    -> 最后销毁 Config
```

裸 `config` 指针能安全存在的前提是 Config 从 GameInstance 启动到销毁一直
存活。任何由实体 Object 持有的 Data 必须在 Object 销毁时调用
`Handler.DestroyData`，不能晚于 Config 销毁。

## 已接入

- 五个现有敌人被定义为不可变 `FBeachEnemyConfig`，数值与原表一致。
- `TBeachEnemyData<FBeachEnemyConfig>` 实现完整生命周期，包含
  `hp/maxHp/runtimeSpeed/contactDamage/bDead` 和 `ApplyDamage()`。
- `ApplyDamage()` 提交血量后发布 `FBeachHealthChangedEvent`；这是后续 UI
  订阅的第一条数据事件。
- `UBeachDataSubsystem` 在游戏实例启动时自动创建配置和处理器。
- `ABeachGameMode::BeginPlay()` 创建 `UBeachLogicCluster`，并在 `EndPlay`
  关闭它。

## 尚未迁移

- `ABeachEnemy` 仍使用原有生命/速度字段和静态表；新敌人 Data 尚未挂到它上面。
- 炮台、炮弹、波次、战役状态、玩家、经济、序章和存档仍走旧逻辑。
- UI 仍然在 Tick 中拉取旧状态，尚未订阅新事件中心。
- `UBeachLogicCluster` 目前只有生命周期入口，尚无战斗、波次、经济子模块。
- `BeachBuildCommandlet` 与旧蓝图仍引用旧 Actor 和字段。

下一步应按纵向切片迁移：先让一个敌人 Object 持有 `TBeachEnemyData`，所有
读写经由 Handler/LogicCluster，再把 `HealthChanged` 接到 HUD，最后将五类
敌人及波次逻辑迁入新框架。
