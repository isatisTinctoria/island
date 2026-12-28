# 海岛防御架构现状

当前分支 `dev-0.1.0` 已完成“基础框架 + 数据缓存与存储基础层 + 敌人/炮台/炮弹
数据迁移 + 关卡波次与结算逻辑迁移 + 补给/Buff 运行时状态迁移 + 局内战斗数值配置化收尾”。经济、玩家
存档、序章和大部分 UI 仍在旧代码中运行；按约定暂不迁移玩家存档，UI 层暂不重构。

## 分层

| 层 | 形式 | 职责 |
|---|---|---|
| Config | 纯 C++ `FXXXConfig` | 不可变配置；字段 `const`，Config 指针只能指向 Config |
| Data | 纯 C++ `TXXXData : TBeachData<具体Config>` | 运行时状态、受保护加载钩子、内部结构重建 |
| Cache | 纯 C++ `FBeachCacheData` | 加载/导出暂存，封闭 `std::variant` 值集合 |
| Handler | 纯 C++ `TBeachDataHandler<TData>` | 配置查找、创建/销毁、分配运行时 id 与稳定 GUID |
| Storage | 纯 C++ `FBeachStorageManager` | 逻辑层持有，帧内收集、帧末内存提交、显式落盘 |
| Host | `UBeachDataSubsystem` | GameInstance 级宿主，拥有 Config、Handler、EventHub |
| Logic | `UBeachLogicCluster` | 跨模块逻辑入口，持有存储管理器 |
| Object | `ABeachEnemy` 等 `UCLASS` | 表现与引擎交互，经 `TUniquePtr` 持有 Data |
| UI | Widget / Canvas HUD | 只读 Data 或订阅事件进行显示 |

现有类名保持原样，不进行 `XXXObject` 统一改名。新增命名若与旧类冲突，临时
追加 `New` 后缀，最后统一清理。

## 文件

```text
Source/island/Config/
    BeachConfig.h                 不可变配置基类
    BeachConfigIds.h              核心配置 ID
    BeachEnemyConfig.h/.cpp       五类敌人的数值、奖励与蛛网能力配置
    BeachProjectileConfig.h/.cpp  炮弹伤害/飞行速度/寿命配置
    BeachTurretConfig.h/.cpp      炮台射速/视野/俯仰/灵敏度配置
    BeachCampaignConfig.h/.cpp    关卡规则、波次配方、阶段与生成/回收规则
    BeachSupplyConfig.h/.cpp      补给、蛛网/狂暴、喷火/飞鸟范围技能参数
Source/island/Data/
    BeachCacheData.h/.cpp          variant 缓存值与强类型读写
    BeachData.h                    TBeachData<TConfig> 生命周期
    BeachDataHandler.h             TBeachDataHandler<TData>
    BeachEnemyData.h               具体敌人 Data
    BeachEnemyDataHandler.h        敌人 Data 处理器别名
    BeachTurretData.h              炮台冷却/缩放/灵敏度运行时状态
    BeachTurretDataHandler.h       炮台 Data 处理器别名
    BeachProjectileData.h          炮弹伤害/已结算运行时状态
    BeachProjectileDataHandler.h   炮弹 Data 处理器别名
    BeachCampaignData.h            本局基地生命/击杀/波次/阶段运行时状态
    BeachCampaignDataHandler.h     战役 Data 处理器别名
    BeachSupplyData.h              蛛网/狂暴截止时间、提示消息与倍率规则
    BeachSupplyDataHandler.h       补给/Buff Data 处理器别名
Source/island/Events/
    BeachEventHub.h                强类型事件中心
Source/island/Logic/
    BeachLogicCluster.h/.cpp       跨模块逻辑与配置执行入口
Source/island/Storage/
    BeachStorageManager.h/.cpp     存储管理器与后端接口
Source/island/System/
    BeachDataSubsystem.h/.cpp      GameInstance 级宿主
Source/island/Tests/
    BeachFrameworkTests.cpp        自动化测试
```

## Config

- Config 是普通 C++ 类，所有配置值在构造函数中初始化为 `const`。
- Config 中的引用只能指向其他 Config。
- Config 在 GameInstance 启动时创建，保存在 `UBeachDataSubsystem`，整个
  GameInstance 会话内不销毁、不重载。
- 旧的 `FBeachEnemySpec` 运行时静态表已删除；敌人数值、金币奖励、图鉴和
  图标生成改用 `FBeachEnemyConfig`。
- `FBeachTurretConfig` 通过不可变指针引用 `FBeachProjectileConfig`；炮台
  射速、开镜 FOV、缩放灵敏度倍率、地面/空中俯仰限位和辅助瞄准半径均来自
  配置。`ProjectileClass`、网格、材质和声音仍是 Object 的表现层引用。
- `FBeachCampaignConfig` 提供基地最大生命、开战延迟、波间等待、空战后的
  生命修复。`Stages` 显式定义 3 个阶段的 10 个波次与 83 个敌人的完整配方：
  `FBeachStageConfig` 区分地面/空战波次，`FBeachWaveConfig` 持有按顺序执行的
  `FBeachSpawnGroupConfig`（只能引用 `FBeachEnemyConfig`）、生成间隔、距离、
  高度、分路、生命/速度/伤害倍率。`FBeachSpawnRulesConfig` 保存分路表、地面
  探测范围、高度/坡度约束、生成胶囊尺寸、地面回收阈值等放置与回收规则。
- `FBeachSupplyConfig` 提供蛛网持续时间/射速倍率、狂暴持续时间/射速与伤害
  倍率、米酒治疗量、提示消息持续时间，以及喷火/飞鸟伤害、目标半径、施法
  距离与喷火地面探测范围。商店价格与玩家物资数量仍由旧
  `FBeachSupplySpec`/`UBeachTravelSession` 管理。
- `FBeachEnemyConfig` 除基础数值外，也配置冲撞到达距离、蛛网初始/后续冷却、
  射程、弹速、寿命与命中余量。蛛网持续时间/减速倍率仍由 SupplyConfig 持有。

## Data 与 Cache

具体 Data 不再是模板，直接继承固定 Config：

```cpp
class TBeachEnemyData final : public TBeachData<FBeachEnemyConfig>;
```

`TBeachData<TConfig>` 维护：

- `const TConfig* config`：强类型配置裸指针，不参与 GC。
- `int32 id`：Handler 分配的运行时编号。
- `FGuid guid`：稳定持久化标识，用作 StorageManager 的 key。
- `FBeachCacheData cacheData`：加载/导出的暂存区。

公开生命周期：

```text
Initialize()
ReloadData(const FBeachCacheData&)
ToCacheData()
OnDestroy()
```

`ReloadData` 是唯一公开加载入口：

- 缓存为空：调用受保护的 `ReloadDataByConfig()`，再调用 `UpdateValue()`。
- 缓存非空：调用受保护的 `ReloadDataByData()`，再调用 `UpdateValue()`。
- 基类 `ReloadDataByData` 会先执行配置恢复，再保留传入缓存，派生类随后
  覆盖存档字段，确保旧存档缺失的新字段保留配置默认值。

三个钩子 `ReloadDataByConfig`、`ReloadDataByData`、`UpdateValue` 均为
`protected`，对外不暴露，不能由 Handler/UI/Logic 直接调用。

职责：

- `ReloadDataByConfig`：从 Config 重置类型化字段和默认值。
- `ReloadDataByData`：从 `cacheData` 读取并覆盖持久化字段，处理旧版本/缺失值。
- `UpdateValue`：仅在全部加载完成后重建类内结构，例如链表、索引、排序视图；
  不做普通字段 Clamp，也不作为每帧或每次修改后的刷新函数。
- `OnDestroy`：解除自身关联，清理缓存，随后由 Handler 释放对象。

敌人 Data 只有标量状态，因此 `UpdateValue` 为空实现；这些字段和运行时状态
通过 private 字段与只读 getter 暴露。写入通过 `ApplyDamage`、
`ConfigureRuntimeStats`、`MarkResolved` 等命令方法完成。

当前已迁移的具体 Data：

- `TBeachEnemyData`：`hp/maxHp/runtimeSpeed/contactDamage/bDead/bResolved`。
- `TBeachTurretData`：灵敏度、冷却时间、是否开镜；提供瞄准增量计算，组件
  旋转与相机 FOV 的应用仍由 `ABeachTurret` 完成。
- `TBeachProjectileData`：本次伤害（可被倍率缩放）和 `bResolved`。正常
  速度/空战速度/寿命由 `FBeachProjectileConfig` 读取。
- `TBeachCampaignData`：本局基地生命、击杀数、当前波/总波数、活跃/剩余敌人数、
  下一波时间、阶段、空战标记、进行/结束/胜利状态。整局状态不持久化。
- `TBeachSupplyData`：`WebUntil`、`FrenzyUntil`、`SupplyMessage`、消息截止时间
  以及射速/伤害倍率、Buff 到期判断和消息过期清理。整局状态不持久化。

以上运行期 Data 当前都没有持久化字段，`ToCacheData()` 返回空缓存；
`UpdateValue()` 为空。

## FBeachCacheData

缓存值使用封闭的 `std::variant`：

```text
monostate, bool, char, int32, int64, float, double, string,
vector<FBeachCacheValue>, unordered_map<string, FBeachCacheValue>
```

`FBeachCacheData` 提供：

- `setBool/getBool`、`setChar/getChar`、`setInt/getInt`、
  `setLongLong/getLongLong`、`setFloat/getFloat`、`setDouble/getDouble`、
  `setString/getString`，以及 `tryGetXxx`。
- `setArray/getArray`、`setMap/getMap` 和模板化 `setVector<T>/getVector<T>`。
- 缺失 key 或类型不匹配时：`getXxx` 返回默认值，`tryGetXxx` 返回 false，不抛异常。
- 类型严格匹配，不自动将字符串/数字互相转换。
- 不支持任意对象或裸指针原样存入；自定义成员对象通过嵌套 map/array 表达。

Cache 是暂存镜像，不是运行时权威状态；它不提供给 UI 作为普通读取入口。

## Handler 与 GUID

`TBeachDataHandler<TData>` 只调用公共生命周期：

```text
MakeUnique<TData>()
  -> 设置 config / eventHub / id / guid
  -> Initialize()
  -> ReloadData(cache 或空缓存)
  -> 返回 TUniquePtr<TData>
```

- `id` 在每个 Handler 内从 1 递增。
- 未指定 GUID 时生成 `FGuid::NewGuid()`；恢复存档时传入旧 GUID；同一
  Handler 内重复的活动 GUID 被拒绝。
- `ReloadData` 走 Data 的公共入口；`DestroyData` 调 `OnDestroy()` 后释放并
  回收 GUID。
- Handler 不拥有 Config，也不拥有实体 Data。实体 Data 由对应 Actor 持有。
- `UBeachDataSubsystem` 初始化 9 个 Config：5 个敌人、1 个炮弹、1 个炮台、
  1 个战役、1 个补给/Buff，
  并提供对应的 `GetEnemyDataHandler`、`GetProjectileDataHandler`、
  `GetTurretDataHandler`、`GetCampaignDataHandler` 和 `GetSupplyDataHandler`。

## 存储管理器

`UBeachLogicCluster` 持有 `TUniquePtr<FBeachStorageManager>`。管理器的后端
由 `IBeachStorageBackend` 抽象，当前仅实现逻辑流程和测试用后端；具体文件
存档适配器尚未接入。

```text
逻辑修改 Data
  -> LogicCluster 决定需要持久化
  -> Storage.QueueSave(Record) 或 QueueData(Domain, Data)
  -> Pending 内同 GUID 以最后一次操作为准
  -> EndFrame()：只合并到内存 SavedRecords，不写磁盘
  -> FlushToDisk()：由逻辑层在必要时调用，成功才清 dirty
```

记录包含 `Guid / Domain / ConfigId / SchemaVersion / CacheData`。
删除旧记录必须 `QueueDelete(Guid)`，空缓存不隐式表示删除。落盘失败时
内存 shadow 与 dirty 状态保留，可重试。每帧写盘被明确禁止为默认策略：
仅在关键结算、检查点、暂停或退出前等逻辑决定的时点调用 `FlushToDisk()`。

当前 `UBeachTravelSession` 的旧 `USaveGame` 仍直接保存玩家档案；尚未迁移到
`FBeachStorageManager`。

## 事件与逻辑现状

- `FBeachHealthChangedEvent` 携带 `DataId / DataGuid / ConfigId / 新旧生命 / 最大生命 / 是否死亡`。
- `TBeachEnemyData::ApplyDamage` 提交生命后发布事件；`ABeachHUD` 订阅并刷新
  命中反馈。HUD 在 `EndPlay` 退订。
- `UBeachLogicCluster::ApplyEnemyDamage` 是伤害逻辑入口；未初始化时不再写入
  Data，`ABeachEnemy::ReduceHealth` 仅在该入口不可用时回退直接调用 Data。
- `UBeachLogicCluster::ApplyProjectileDamage` 统一处理炮弹命中敌人的伤害
  写入。`ABeachProjectile::DamageEnemy` 不再直接调用 `UGameplayStatics::ApplyDamage`
  或修改敌人生命；命中仍由 `BP_Projectile` 的 `ResolveHit -> DamageEnemy`
  旧接口驱动，因此现有蓝图资产无需重生成。
- `UBeachLogicCluster` 现在持有 `TUniquePtr<TBeachCampaignData>` 和活跃敌人名单，
  接管以下规则：按 WaveConfig 的顺序生成敌人、读取生成间隔/位置/缩放、敌人丢失
  重排、敌人到达基地扣血、击杀计数器、通过旧档案接口发金币/图鉴奖励、
  阶段飞行/降落切换、空战胜利回血、基地生命归零失败、通关奖励与结局触发。
- `ABeachGameMode` 不再保存 Kills/Wave/Health/Stage/NextWaveTime 等玩法状态；
  公共 getter 只读取 LogicCluster 的 CampaignData。GameMode 保留渲染、输入、
  HUD、关卡加载、敌人蓝图类和世界出生点等引擎表现职责。
- `ABeachGameMode::UpdateWaves`、`ResolveWaveEnemy`、`ReportLostEnemy`、
  `RecoverGroundEnemy`、`EndMatchResult` 现为兼容包装，实际逻辑在
  `UBeachLogicCluster`。`BP_DefenceGameMode::WaveTick` 仍可调用原 UFUNCTION。
- `UBeachLogicCluster` 现在持有 `TUniquePtr<TBeachSupplyData>`；蛛网命中、
  四类补给的使用判定/消耗/效果、火鸡面狂暴、米酒清 Web 与回血、喷火/飞鸟
  的范围伤害、射速/伤害倍率和提示消息过期均由 LogicCluster/SupplyData 处理。
- 为遵守“本轮不改 UI”，`ABeachGameMode` 暂时保留 `WebUntil`、`FrenzyUntil`、
  `SupplyMessage` 三个只读镜像字段，原 UI 读取代码未改；LogicCluster 写入
  SupplyData 后由 GameMode 包装同步镜像。镜像不是权威状态，UI 重构时删除。
- `UBeachStatusWidget` 和 `UBeachIntroWidget` 仍在 Tick 中通过 GameMode getter
  读取状态；补给/Buff 相关读取仍使用 GameMode 临时镜像字段。
- 逻辑事件（敌人击杀、波次、结算）尚未实现。

## 已完成与待办

已完成：

- 不可变 Config 基类与五类敌人配置。
- variant Cache、Data 生命周期与公共/受保护边界、稳定 GUID、Handler 适配。
- StorageManager 的帧内收集、帧末内存提交、删除和显式落盘接口及测试。
- 敌人 Data 迁入 Actor；HUD 命中反馈事件化；奖励与图鉴读取新 Config。
- 炮台/炮弹 Config 与私有状态 Data 已接入；冷却、缩放、瞄准角度与伤害
  倍率均通过 Data 处理；命中伤害经过 LogicCluster。
- 关卡运行时数据迁入 `TBeachCampaignData`；死亡奖励、基地扣血、击杀计数、
  波次/阶段推进和最终胜负已由 LogicCluster 处理。
- 补给/Buff 运行时状态迁入 `TBeachSupplyData`；商店/背包数量/玩家存档保持旧实现。
- 波次编排、敌人配方、空战难度表、波次人数公式、生成位置/分路、地面回收
  阈值、蛛网能力、接触距离、喷火/飞鸟伤害与范围等局内玩法数值已配置化；
  LogicCluster 不再持有这些数值表或按阶段硬编码人数公式。
- 表现性常量仍留在 Object/Logic 的表现触发处（特效网格/比例、粒子数量与
  时间、动画时长、相机/输入布局、碰撞体几何等），不进入玩法平衡 Config。

待办：

- 玩家存档与资源模块保持旧实现，暂不迁移；等配置/数据/逻辑链路齐全后再做。
- 实现高层逻辑事件（敌人击杀、波次、结算），让 UI 彻底脱离轮询；
  清理 `ReduceHealth` 的开发期直写回退。
- HUD/Widget 全事件化，减少每帧全量刷新。
- 继续迁移经济（商店/背包数量/资源）与序章，再处理 UI 重构；最后统一处理
  蓝图资产中的旧命名。

## 验证命令与结果

- 构建：`Build.bat islandEditor Win64 Development -Project=... -WaitMutex -FromMsBuild -NoHotReloadFromIDE -NoLiveCoding`。
- 自动化：`UnrealEditor-Cmd.exe island.uproject -unattended -nullrhi -NoLoadStartupPackages -ExecCmds="Automation RunTests Beach.Framework" -testexit="Automation Test Queue Empty"`。
- 当前框架测试 8 项：CacheData、CampaignData、CombatData、DataLifecycle、
  EnemyDataEvent、EnemyDataResolution、StorageManager、SupplyData。
- 关卡逻辑与 SupplyData 迁移后 8 项自动化测试全部通过；`-BeachDemo` 全战役冒烟再次跑通
  `victory=1 kills=83 health=100`，五类敌人均被击杀，10 波推进、阶段切换、
  空战回血、通关结局均正常，无运行时错误。
- `-BeachCampaignUITest` 真实补给路径执行了暂停/恢复、蛛网、米酒、火鸡面
  和喷火，日志产生 3 次 `CAMPAIGN_SUPPLY used` 且无错误；UI 代码未改动。
- 局内数值配置化收尾后再次验证：8 项测试全部通过；`-BeachDemo` 的 10 个波次
  按配置生成 83 个敌人，类型计数为 Soldier=23、Runner=10、Ant=17、Spider=13、
  Dragonfly=20，最终 `victory=1 kills=83 health=100`；空战倍率日志为
  100/300/15、115/340/17、135/385/19，与旧难度表一致。
