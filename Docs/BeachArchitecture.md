# 海岛防御架构现状

当前分支 `dev-0.1.0`。局内战斗与局外资源系统重构均已完成：
Resource / Vanity / Reward / Shop / TaskStatistics / Bestiary；
按用户名的独立新存档槽、StorageManager + USaveGame 后端、默认档配置；
战斗补给、击杀、胜利奖励全部接入新局外服务；
旧 UBeachProfileSave 与 TravelSession 旧资源 API 已删除；
商品全部属性在 ShopConfig 配置化；独立 Shop/Bestiary 控制 Widget 按打开/关闭生命周期创建销毁。
本文描述最终状态；旧 Profile、旧商品目录与 Canvas 战斗 HUD 回退均不再存在。

## 分层

| 层 | 形式 | 职责 |
|---|---|---|
| Config | 纯 C++ `FXXXConfig` | 不可变配置；字段 `const`，Config 指针只能指向 Config |
| Data | 纯 C++ `TXXXData : TBeachData<具体Config>` | 运行时状态、受保护加载钩子、内部结构重建 |
| Cache | 纯 C++ `FBeachCacheData` | 加载/导出暂存，封闭 `std::variant` 值集合 |
| Handler | 纯 C++ `TBeachDataHandler<TData>` | 本模块全部 Data 的唯一强所有者；创建/销毁、id/GUID |
| Storage | 纯 C++ `FBeachStorageManager` | 逻辑层持有，帧内收集、帧末内存提交、显式落盘 |
| Host | `UBeachDataSubsystem` | GameInstance 级只读 Config 仓库 |
| Logic | `UBeachLogicCluster` | 跨模块逻辑与决策；持有各模块 Handler、存储管理器和逻辑事件 |
| Object | `ABeachEnemy` 等 `UCLASS` | 表现与引擎交互；只持有 `TBeachDataHandle<const TData>` 弱句柄 |
| UI | Widget / Canvas HUD | 只读 Data/Logic，绑定 `XxxEvent`；不拥有和修改 Data |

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
    BeachTimerConfig.h/.cpp       运行时计时器配置 ID（时长由创建方传入）
Source/island/Data/
    BeachCacheData.h/.cpp          variant 缓存值与强类型读写
    BeachData.h                    TBeachData<TConfig> 生命周期
    BeachDataHandler.h             TBeachDataHandler<TData>（唯一强所有者）
    BeachDataHandle.h              表现层只读弱句柄 TBeachDataHandle<const TData>
    BeachEnemyData.h               具体敌人 Data
    BeachEnemyDataHandler.h        敌人 Data 处理器别名
    BeachTurretData.h              炮台冷却/缩放/灵敏度运行时状态
    BeachTurretDataHandler.h       炮台 Data 处理器别名
    BeachProjectileData.h          炮弹伤害/已结算运行时状态
    BeachProjectileDataHandler.h   炮弹 Data 处理器别名
    BeachCampaignData.h            本局基地生命/击杀/波次/阶段运行时状态
    BeachCampaignDataHandler.h     战役 Data 处理器别名
    BeachSupplyData.h              蛛网/狂暴/消息 Timer 弱句柄与倍率规则
    BeachSupplyDataHandler.h       补给/Buff Data 处理器别名
    BeachTimerData.h               计时器：begin/end/current/暂停时间和无参查询
    BeachTimerDataHandler.h        计时器强拥有者；每帧更新、标记、统一销毁
Source/island/Time/
    BeachDateTime.h/.cpp           纯 C++ 时间/时长值类型，毫秒精度与运算符
    BeachTimeProvider.h            可替换时间提供者接口
    BeachSessionClock.h/.cpp       启动 UTC 锚定 + 单调时间推进的本地时钟
Source/island/Presentation/
    BeachSpawnPresentationConfig.h/.cpp    分路/地面探测/每波世界布局
    BeachSupplyPresentationConfig.h        范围技能瞄准/目标半径
    BeachEnemyPresentationConfig.h         接触距离/蛛网弹道参数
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
  `FBeachSpawnGroupConfig`（只能引用 `FBeachEnemyConfig`）、生成间隔和
  生命/速度/伤害倍率。表现层的 `FBeachSpawnPresentationConfig` 保存分路表、
  地面探测范围、坡度约束、生成胶囊尺寸、地面回收阈值，以及按阶段/地面或空战/
  波次索引的每波生成距离、高度和分路缩放。CampaignConfig 不再保存这些世界布局参数。
- `FBeachSupplyConfig` 提供蛛网持续时间/射速倍率、狂暴持续时间/射速与伤害
  倍率、米酒治疗量、提示消息持续时间，以及喷火/飞鸟伤害。表现层的
  `FBeachSupplyPresentationConfig` 保存目标半径、施法距离和喷火地面探测范围。
  商品展示、价格与奖励全部由 `FBeachShopConfig` 定义；玩家物资与货币由
  `TBeachResourceData` 持久化持有，旧 `FBeachSupplySpec` 已删除。
- `FBeachEnemyConfig` 除基础数值外，也配置蛛网初始延迟、施放冷却和未找到目标时的
  重试延迟。表现层的 `FBeachEnemyPresentationConfig` 保存接触距离、蛛网射程、
  弹速、寿命与命中余量；蛛网减速持续时间/倍率仍由 SupplyConfig 持有。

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

- `TBeachEnemyData`：`hp/maxHp/runtimeSpeed/contactDamage/bDead/bResolved`、
  蛛网冷却 Timer 弱句柄与请求 Pending 状态。
- `TBeachTurretData`：灵敏度、是否开镜、射击冷却 Timer 弱句柄；提供瞄准增量计算，组件
  旋转与相机 FOV 的应用仍由 `ABeachTurret` 完成。
- `TBeachProjectileData`：本次伤害（可被倍率缩放）和 `bResolved`。正常
  速度/空战速度/寿命由 `FBeachProjectileConfig` 读取。
- `TBeachCampaignData`：本局基地生命、击杀数、当前波/总波数、活跃/剩余敌人数、
  下一波 Timer 弱句柄、阶段、空战标记、进行/结束/胜利状态。整局状态不持久化。
- `TBeachSupplyData`：`WebTimer`、`FrenzyTimer`、`MessageTimer` 弱句柄、
  `SupplyMessage` 文本与倍率规则；不再保存 float 截止时间。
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

`TBeachDataHandler<TData>` 内部用 `TMap<FGuid, TSharedPtr<TData>>` 拥有全部 Data：

```text
MakeShared<TData>()
  -> 设置 config / id / guid
  -> Initialize()
  -> ReloadData(cache 或空缓存)
  -> 保存在 Handler 内
  -> 返回 TBeachDataHandle<TData> 弱句柄
```

- `id` 在每个 Handler 内从 1 递增。
- 未指定 GUID 时生成 `FGuid::NewGuid()`；恢复存档时传入旧 GUID；同一
  Handler 内重复的活动 GUID 被拒绝。
- `CreateData` 返回弱句柄；Logic 需要写入时通过 `FindMutableData(Guid)` 获取临时
  `TSharedPtr`，用于合法写入；表现层只拿 `TBeachDataHandle<const TData>`。
- `DestroyData` 先从活动表移除，保留局部强引用并调用 `OnDestroy()`；
  `OnDestroy()` 内广播零参数 `OnDestroyedEvent`，回调返回后才释放对象。
- `Deinitialize()` 在仍有活动 Data 时返回 false，不丢弃 GUID/事件。
- `UBeachDataSubsystem` 只创建并拥有 10 个 Config（5 敌人、1 炮弹、1 炮台、
  1 战役、1 补给/Buff、1 计时器运行时）和只读 Config getter；同时持有启动时
  锚定的 `FBeachSessionClock`；不再拥有战斗 Handler 或 EventHub。
- `UBeachLogicCluster` 初始化并拥有 5 个 Handler；关卡结束时销毁全部 Data、
  断言 Handler 已空再反初始化。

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

局外玩家档案现已使用独立的 `UBeachProfileSaveGame`（version 1）并由
`FBeachSaveGameBackend` 接入 `FBeachStorageManager`。存档槽由用户名 CRC32 派生，
无旧存档迁移；旧 `UBeachTravelSession` 档案资源 API 已删除。

## 事件与逻辑现状

- 已删除集中式 `FBeachEventHub` 和带载荷的旧 `FBeachHealthChangedEvent`。
  数据/逻辑事件由具体对象声明，统一命名为 `XxxEvent`，按需携带值参数。
- `TBeachData` 提供每个 Data 自己的零参数 `OnDestroyedEvent`，在 `OnDestroy()`
  中先广播再清缓存。Handler 随后释放强引用。
- `TBeachEnemyData` 提供 `OnHealthChangedEvent(OldHealth, NewHealth)`；
  `ABeachEnemy` 在 `BindData` 中绑定该 Data 的 health/destroyed 事件，血量
  变化后读取当前 Data 并调用 `ABeachHUD::NotifyEnemyDamaged`。
- `TBeachCampaignData::OnChangedEvent`、`TBeachSupplyData::OnChangedEvent`、
  `TBeachTurretData::OnChangedEvent`、`TBeachProjectileData::OnChangedEvent`
  为零参数通知，监听者读取对应 Data 当前值。
- `UBeachStatusWidget` 已实现 `Initialize()`（UUserWidget 入口）、手动
  `Reload(Logic, CampaignData, SupplyData)` 与 `OnDestroy()`；订阅 Campaign/Supply
  的 changed/destroyed 事件并在销毁事件或自身销毁时解除。`ABeachHUD` 负责调用。
- `UBeachLogicCluster::OnEnemySpawnRequestedEvent(RequestId, Kind)`：逻辑层只决定
  何时生成、生成什么；表现层 `ABeachGameMode` 负责玩家位置、分路、地面探测、
  Actor 类和 Transform，再调用 `CreateEnemyDataForRequest(RequestId)`。
- 找不到出生点/Actor 创建失败时调用 `RejectEnemySpawnRequest(RequestId, RetryDelay)`；
  逻辑层重新计时，不提前扣剩余敌人数。
- `OnAreaSkillRequestedEvent(Supply)`：喷火/飞鸟的范围、命中筛选、Niagara/鸟 Actor
  由 `ABeachGameMode` 处理；表现层把目标 `FGuid` 列表交给
  `ApplyAreaSkillTargets(Supply, Guids)`，Logic 才写入伤害和后续结算。
- `OnStageLandingRequestedEvent`、`OnStageFlightRequestedEvent(NextStation)`、
  `OnMatchEndedEvent(bVictory)`：阶段/结局表现由 GameMode/IntroDirector 订阅执行。
- `OnEnemyWebCastRequestedEvent(EnemyGuid)`：蜘蛛的冷却和施放资格由 EnemyData/
  Logic 决定。表现层检查射程并创建 `ABeachWebShot`，成功调用
  `ConfirmEnemyWebCast`，无目标或生成失败调用 `DeferEnemyWebCast`。
- `UBeachIntroWidget` 提供 `Initialize()/Reload(Director*)/OnDestroy()`，
  `UBeachRadarWidget` 提供 `Initialize()/Reload(GameMode*)/OnDestroy()`，
  由引擎的 Construct/Destruct 驱动初始化与释放。雷达/菜单仍按设计在 Tick/Paint
  中读取世界或导演的实时表现状态，不再拥有或修改战斗 Data。
- GameMode 的 `WebUntil/FrenzyUntil/SupplyMessage` 兼容镜像已删除；
  StatusWidget 直接读已绑定的 SupplyData 事件与当前状态。
- Logic 已通过 OutGameSubsystem 处理 `TryConsumeSupply`、`ReportEnemyKilled` 与
  `ReportVictoryReward`；`UBeachTravelSession` 不再保存或修改资源与玩家档案。

## 时间模块

- `FBeachDateTime` 是以年为最高日历分量、毫秒精度的纯 C++ 值类型，同时表示
  UTC 时间点和带符号时长。提供 `toInt()/toMillisecond()/toSecond()/toDouble()`、
  `toString()` 中文时长（毫秒/秒/分/时）和 `toDateTimeString()`，以及比较、
  加减、一元负号、复合赋值、数乘数除等运算符。运算为线性毫秒运算，不做自然月历法加法。
- `IBeachTimeProvider` 是时间提供者抽象。当前实现 `FBeachSessionClock` 在启动时
  采样一次 UTC，再以 `FPlatformTime` 单调时间推进；`ResetAnchor` 留作未来接 NTP。
  GameInstance 的 `UBeachDataSubsystem` 持有该 SessionClock。
- `TBeachTimerData` 保存 `beginTime/endTime/currentTime/totalPausedTime`、
  `bContinueDuringPause`、`bMarkedForDestroy`。查询不接收 Now，返回 `FBeachDateTime`：
  `GetBeginTime/GetEndTime`（当前有效时间轴）、`GetOriginalBeginTime/GetOriginalEndTime`
  （减去累计暂停）、`GetTotalTime/GetElapsedTime/GetRemainingTime/GetPausedTime/GetWallElapsedTime`。
  Timer 不自己标记、不自己销毁；仅继承的 `OnDestroy()` 广播 `OnDestroyedEvent`。
- `TBeachTimerDataHandler` 是 Timer 强拥有者。每帧接收 `(DeltaSeconds, bGamePaused)`：
  所有 Timer 推进 `currentTime`；暂停且 `bContinueDuringPause=false` 时同步推进
  `beginTime/endTime/totalPausedTime`（剩余时间保持不变）；暂停且继续计时则只推进
  `currentTime`。通过小数毫秒余量累计避免逐帧取整漂移。所有 Timer 更新完后统一
  `DestroyData` 标记到期者并广播消亡事件。
- `UBeachLogicCluster` 持有 Timer Handler，提供 `CreateTimer` 与
  `TickTimers(DeltaSeconds,bGamePaused)`。GameMode Tick 在暂停时也执行计时器更新；
  暂停期间不会继续普通战斗 Tick。
- 炮台射击冷却 `nextShotTime` 已迁移为 Timer 句柄：`NotifyTurretShot` 创建
  Timer，`IsShotReady()` 不接收时间参数，Timer 到期由 Handler 销毁后炮台恢复可射击。
  蜘蛛蛛网冷却也改为 Timer 句柄：到期后 Handler 销毁 Timer，Logic 在下一次更新时
  发 `OnEnemyWebCastRequestedEvent`；Confirm/Defer 通过 TimerHandler 创建新的冷却/
- 重试 Timer。Supply 的蛛网、狂暴、提示消息也已迁移为 Timer 弱句柄：Logic 负责
  创建/延长/替换/销毁，SupplyData 只保存弱句柄与消息文本，倍率判断不再接收 Now；
  StatusWidget 通过 Timer 的 `GetRemainingTime().toString()` 显示中文剩余时间。
- Campaign 的下一波倒计时也已迁移为 Timer 弱句柄：StartCombat/BeginAirPhase 由
  Logic 创建 CombatStartDelay Timer，清扫完毕 ScheduleNextWave 后创建
  WaveIntermissionDelay Timer；Timer 销毁后 Handler 弱句柄失效，UpdateWaves
  才允许开始下一波。GameMode/状态 HUD 从 Timer 的剩余时间读取倒计时。
  Logic 的刷怪间隔 `NextSpawnTime` 也已改为 `NextSpawnTimer` 弱句柄：每个敌人创建
  成功后按 `SpawnInterval` 创建，生成被拒绝时按 `RetryDelay` 创建重试 Timer；
  Timer 到期销毁后弱句柄失效，下一次 UpdateWaves 才允许再发刷怪请求。
  Config 中的规则时长也已统一为 `FBeachDateTime`：`SpawnInterval`、`CombatStartDelay`、
  `WaveIntermissionDelay`、`FireInterval`、`WebInitialDelay/WebInterval/WebRetryDelay`、
  `WebDuration/FrenzyDuration/MessageDuration`。构造默认值通过 `FromSeconds` 转成
  毫秒精度，Logic 创建 Timer 时直接传配置值，不再做秒数到截止时间的转换。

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
- `TBeachDataHandler` 已改为 Data 唯一强所有者；Actor/Logic 不再持有
  `TUniquePtr<TData>`。正常创建/销毁经 Handler，已删除 Actor 绕过销毁回退。
- 集中 EventHub 已删除；Campaign/Supply/Turret/Projectile/Enemy 都有自身
  `XxxEvent`，Handlers 在空 Data 时才允许反初始化。
- 刷怪、范围技能、阶段/结局表现请求已改由 Logic 事件驱动表现层；出生点、
  地面探测和卡死传送实现已回到 GameMode，Logic 不再使用 World/Actor/Niagara 查询。
- 时间模块落地：`FBeachDateTime`、启动锚定 `FBeachSessionClock`、TimerData 与
  TimerDataHandler；炮台冷却、蛛网冷却、Supply Buff/消息、下一波倒计时、刷怪间隔
  均迁为 Timer 弱句柄；Config 时长统一为 `FBeachDateTime`。
- TimerData 不提供每帧变化事件；它只在生命周期结束由 Handler 统一销毁并广播
  `OnDestroyedEvent`。连续变化的时间显示属于 UI 表演，不通过每帧广播同步回调模拟刷新。
- StatusWidget 的 `NativeTick` 直接读取 Campaign 的下一波 Timer、Supply 的 Web/
  Frenzy/Message Timer，刷新倒计时、Buff 剩余时间与消息显示；Timer 到期被 Handler
  销毁后弱句柄失效，下一次 UI 更新自然显示为非活动。分数、基地生命、结果面板、
  Supply 状态变化等离散状态仍通过 Campaign/Supply 事件刷新；`RefreshStatus()`
  继续承担蓝图视觉表演。
- StatusWidget 的金币/补给数量已由 ResourceData 变化事件更新，不再在 Tick 中读取旧 Profile。

- 已完成的局外资源边界：Logic 通过 OutGameSubsystem 消耗补给、上报击杀与胜利奖励；
  Resource/Vanity/Reward/Shop/TaskStatistics/Bestiary 均由 GameInstance 长期持有。
  存档按用户名隔离，旧 Profile 资源 API 不再存在。

仍属后续独立任务：

- HUD/Widget 视觉重构与 Canvas fallback 的即时绘制另行讨论；Intro/Radar 的 Tick
  用于导演/世界实时表现查询，不属于战斗数据轮询。
- 按已确认范围不再拆独立 WBP_Shop/WBP_Bestiary 视觉树，也不再继续拆 IntroWidget；
  蓝图旧命名统一属于后续可选资产治理。

## 验证命令与结果

- 构建：`Build.bat islandEditor Win64 Development -Project=... -WaitMutex -FromMsBuild -NoHotReloadFromIDE -NoLiveCoding`。
- 自动化：`UnrealEditor-Cmd.exe island.uproject -unattended -nullrhi -NoLoadStartupPackages -ExecCmds="Automation RunTests Beach.Framework" -testexit="Automation Test Queue Empty"`。
- 当前框架测试 10 项：CacheData、CampaignData、CombatData、DataLifecycle、
  DateTime、EnemyDataEvent、EnemyDataResolution、StorageManager、SupplyData、
  TimerData。
- 时间模块与 UI 事件边界调整后的最终验证：编译成功；10 项自动化全部通过。
  `TimerData` 覆盖创建/延长/暂停继续与冻结/原始时间/墙钟时间/
  到期统一销毁与消亡事件；`DateTime` 覆盖毫秒边界、跨月跨年、转换/运算符/中文显示。
- 最终 `-BeachDemo` 全战役通过：`victory=1 kills=83 health=100`、
  `CAMPAIGN_NOODLES_RECOVERED`、`spawns=83`、0 运行错误。
- `-BeachCampaignUITest -BeachWebHitTest` 运行通过：强制首个刷怪为 Spider 后日志
  依次出现 `DEFENCE_SPAWN kind=3`、`WEB_SHOT_FIRED`、`WEB_SHOT_HIT`、`CAMPAIGN_WEB`；
  同时验证暂停/恢复、3 次 `CAMPAIGN_SUPPLY used`、0 错误。这覆盖真实蛛网弹创建、
  飞行命中、Supply Web Timer 创建与 UI 通过弱句柄读取剩余时间的链路。
- `-BeachCampaignUITest -BeachTimerPauseTest` 运行通过：暂停 1.50 秒后
  `TIMER_PAUSE_TEST elapsed=1.50 stopped_alive=1 running_alive=0 remaining=1.00`，
  即冻结类 Timer 仍存活且剩余时间保持 1.00 秒，继续类 Timer 在暂停期间到期并被销毁；
  另有 3 次补给与暂停/恢复成功，0 错误。
- UI 取消每帧时间事件、恢复 Tick 读取后，同时启用 `-BeachWebHitTest` 与
  `-BeachTimerPauseTest` 复测通过：`WEB_SHOT_HIT`、暂停计时断言、3 次补给均正常，
  0 错误；之后 `-BeachDemo` 仍为 83 击杀、100 生命、0 错误。

## 局外资源系统

- `Resource/BeachResourceKeys.h`：稳定的数值资源静态 key（货币、消耗品、装扮 key）。
- `TBeachResourceData`：`unordered_map<int,double>` 数值资源表，提供 Get/TryAdd/TrySpend/SetValue、
  ProfileDefaultsConfig 初始化、CacheData 序列化和资源变化事件。
- `TBeachVanityData`：独立 `unordered_map<int,int>`，状态为 Lock/Unlock/DressOn；
  领取装扮封顶一次，装备槽互斥，支持 Grant/Equip/Unequip/Toggle。
- `Reward`：固定 count、随机范围盒、加权幸运盒及递归子奖励；`FBeachRewardList`
  提供 Add/Sort/Merge；`TBeachRewardService` 提供 InstantiateRewards/ValidateClaim/ClaimRewards，
  按资源 key 路由到 Resource 或 Vanity，未知/非法奖励整批拒绝，已拥有装扮返回 Capped。
- `TBeachTaskStatisticsService` 是无状态中转：接收各模块事实事件后统一广播一个
  `FBeachStatParameter{Type,SubType,Count}`；不计数、不持久化。`TBeachBestiaryLogic`
  是消费者，过滤 KillEnemy 后自行累加到独立持久化 `TBeachBestiaryData`。
- `FBeachShopConfig` 定义商品价格/奖励/限购/自动装备；`TBeachShopData` 从配置物化商品并保存
  PurchaseCounts，是 UI 唯一读模型；`TBeachShopLogic` 负责预校验、扣费、
  RewardService 发放、AutoEquip、计数和 Action 刷新。
- `UBeachOutGameSubsystem` 是 GameInstance 级长期所有者，持有 Resource/Vanity/Shop/Bestiary
  Handlers/Data、Reward/Statistics/BestiaryLogic/ShopLogic 与 StorageManager。
  新档由 `FBeachProfileDefaultsConfig` 初始化；无旧存档迁移。
- 持久化：`UBeachProfileSaveGame`（独立 version 1）与 `FBeachSaveGameBackend` 实现
  `IBeachStorageBackend`，经 StorageManager 以固定 GUID 读写四个长期 Data；
  成功事务后统一 Queue/EndFrame/Flush，关闭时兜底保存。
- 战斗接入：Logic 不再使用 `UBeachTravelSession` 资源 API；
  补给消耗走 OutGameSubsystem::TryConsumeSupply（Resource.TrySpend）；
  击杀走 ReportEnemyKilled（EnemyConfig GoldReward → RewardService + KillEnemy 统计）；
  胜利走 ReportVictoryReward（NoodleToken Reward）。
- 旧 `UBeachProfileSave` 及其 Gold/Noodles/Supplies/EnemyKills/bSkin 字段与
  TravelSession 的 LoadProfile/SaveProfile/Purchase/Consume/RecordKill/AwardNoodles/
  ExchangeSkin/ToggleSkin 已删除；TravelSession 仅保留 Username/AimSensitivity/跳转标志。
- StatusWidget 资源标签已改订阅 ResourceData；IntroWidget 的商店/图鉴/皮肤按钮与
  皮肤外观已改读新 ShopData/BestiaryData/VanityData/ResourceData。
- 商品名称/描述/图标/价格/奖励/限购/AutoEquip 全部在 `FBeachShopConfig`；旧
  `FBeachSupplySpec/BeachSupplySpec` 已删除，BuildCommandlet 也改读 ShopConfig。
- 存档槽按用户名 CRC32 生成 `BeachOutGameV1_<crc>`；`LoadProfile(Username)` 在确认用户名后
  建立 backend/StorageManager 并恢复或新建该用户的 Resource/Vanity/Shop/Bestiary。
- Resource 变化事件参数为 `(Type, Count=新值)`；StatusWidget 按 type 更新对应标签，
  Intro 控制 Widget 订阅事件刷新；OutGameSubsystem 监听 Resource/Vanity 变化刷新 ShopData。
- BestiaryData entries 持有 `const FBeachEnemyConfig*`，不复制展示字段；UI 通过图鉴数据指针
  读取名称/描述/图标/属性。
- 独立控制 Widget：`UBeachShopWidget`、`UBeachBestiaryWidget` 为 UUserWidget 子类，
  ShowShop/ShowBestiary 创建并 Reload，订阅各自数据、绑定商店按钮，CloseOptions/切换时
  OnDestroy 解绑销毁；IntroWidget 只保留面板容器和 Host 刷新接口。现有 WBP 视觉控件仍
  位于 Intro WBP 内，由控制 Widget 通过 Host 访问；独立 WBP_Shop/WBP_Bestiary 美术资产
  属于后续视觉资产重构。
- 自动化 14 项，包含 SaveGameBackend 的无档/往返/int64/版本忽略/槽隔离/临时存档清理测试。

## GameMode 表现层拆分（最终）

- `Presentation/BeachHUD`：独立 HUD 类，持有 StatusWidget、控制战斗 HUD 可见性和命中反馈。
  已删除 StatusWidget 缺失时的旧 Canvas 战斗 HUD fallback；缺少 WidgetClass/CreateWidget
  失败会输出 `BEACH_HUD_MISSING_STATUS_WIDGET_CLASS` / `BEACH_HUD_STATUS_WIDGET_CREATE_FAILED`。
- `Presentation/BeachEnemySpawnPresenter`：刷怪布局、分路/高度计算、FindGroundSpawn、
  SpawnActorDeferred、ConfigureKind/BindData/FinishSpawning、地面回收与安全传送。
- `Presentation/BeachAreaSkillPresenter`：Firestorm 瞄准/地面探测/Niagara 特效/地面目标筛选，
  Birds 空中目标搜索/鸟群表现，并提交 `ApplyAreaSkillTargets`。
- `Presentation/BeachEnemyAbilityPresenter`：蛛网 Caster 查找、射程检查、WebShot 创建和
  Confirm/Defer 反馈。
- `ABeachGameMode` 保留战斗会话生命周期、Logic 事件接线、阶段/暂停/结果编排与非 Shipping
  的开发验证/Demo 逻辑；三个 Presenter 由 GameMode 创建/销毁并持有配置引用。

## 最终回归（33ed014 之后）

- 自动化：14 项全部通过（含 SaveGameBackend）。
- 自动化 + UI 综合：`CAMPAIGN_SHOP_TEST gold=140 ... items=2,2,2,2`、3 次
  `CAMPAIGN_SUPPLY used`、`TIMER_PAUSE_TEST elapsed=1.50 stopped_alive=1 running_alive=0
  remaining=1.00`、`WEB_SHOT_HIT`，0 错误。
- 完整 `-BeachDemo`：`DEFENCE_RESULT victory=1 kills=83 health=100`、
  `CAMPAIGN_NOODLES_RECOVERED`、`spawns=83`、0 错误。
- 视觉 WBP_Shop/WBP_Bestiary 独立资产拆分按后续 UI 视觉任务处理，不影响 GameMode 收尾。
