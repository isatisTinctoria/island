# 海岛防御架构基础层

当前分支 `dev-0.1.0` 的状态是“基础框架完成，敌人数据迁移试点完成”。
敌人 Actor 已持有并驱动 `TBeachEnemyData`，世界生成、波次推进、奖励和
其余 UI 仍由旧 GameMode/Widget 驱动；炮台、炮弹、经济与序章尚未迁移。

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

- 五个现有敌人被定义为不可变 `FBeachEnemyConfig`，旧的 `FBeachEnemySpec`
  静态表已删除，运行时奖励、图鉴、速度和伤害均从 Config/Data 读取。
- `TBeachEnemyData<FBeachEnemyConfig>` 实现完整生命周期，包含
  `hp/maxHp/runtimeSpeed/contactDamage/bDead/bResolved`、`ApplyDamage()`、
  `ConfigureRuntimeStats()` 和 `MarkResolved()`。
- `ApplyDamage()` 提交血量后发布 `FBeachHealthChangedEvent`；这是后续 UI
  订阅的第一条数据事件。`ABeachHUD` 已通过该事件更新命中反馈，不再由
  炮台/炮弹直接写 HUD 字段。
- `ABeachEnemy` 公共成员 `data` 持有 `TUniquePtr<TBeachEnemyData<FBeachEnemyConfig>>`。
  `ConfigureKind()` 通过 `UBeachDataSubsystem` 的 Handler 创建并绑定 Data，
  `BeginPlay()` 读取 `data->runtimeSpeed`，`EndPlay()` 调用 Handler 销毁。
- 旧组件的 `Health`、`Speed`、`MaxHealth`、`ContactDamage` 字段已从
  `ABeachEnemy` 删除；只有 Blueprint 兼容用的 `GetHealth()`/`GetMaxHealth()`
  只读 getter。`BP_Enemy` 的 `ReceiveShot -> ReduceHealth -> Die` 接口保持可用。
- `UBeachLogicCluster::ApplyEnemyDamage()` 是敌人伤害的逻辑层入口；
  `ReduceHealth()` 优先通过它写入 Data。当前它只负责调用 Data 的扣血方法，
  击杀奖励和波次推进仍在 GameMode，下一步继续迁移。
- `UBeachDataSubsystem` 在游戏实例启动时自动创建配置和处理器。
- `ABeachGameMode::BeginPlay()` 创建 `UBeachLogicCluster`，并在 `EndPlay`
  关闭它。

## 尚未迁移

- 炮台、炮弹的伤害/命中规则仍在旧 Actor 中；`ABeachEnemy` 死亡表现与
  `ABeachGameMode::ResolveWaveEnemy` 的奖励、扣血、波次推进还未搬到 Logic。
- 玩家、商店、图鉴解锁、序章和存档仍走旧逻辑（奖励金额与图鉴展示已读 Config）。
- `UBeachStatusWidget` 仍然在 Tick 中拉取旧 GameMode/Profile 状态；目前只有
  Canvas HUD 的命中反馈改成了事件订阅。
- `UBeachLogicCluster` 只有生命周期和敌人扣血入口，尚无波次、经济和流程子模块。
- `BeachBuildCommandlet` 已不再写入旧敌人数值字段，图标来源也改为新 Config；
  但 Blueprint Actor 类名、生成入口和运行时表现对象命名仍保持旧结构。

下一步应迁移炮台与炮弹（使用 Config/Data/Logic 的命中结算），随后将
`ResolveWaveEnemy` 的奖励、基地扣血、波次推进迁入 LogicCluster，最后
把 `UBeachStatusWidget` 与菜单改成事件订阅，并迁移玩家/经济数据。
