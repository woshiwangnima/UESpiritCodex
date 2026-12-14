# 锚点休息用例交接（20261214-040642）

## 1. 范围与结论

本批仅写入：

- `Source/UESpiritCodex/Private/World/Rest/`
- `Source/UESpiritCodex/Private/Tests/Rest/`
- 本文 `Docs/Migration/Runs/20261214-040642/world.md`

未改 `FSCWorldClock`、共享 Contracts、`.Build.cs`、`.uproject`、Config、地图、插件或他人文件；未调用共享编辑器写操作，未递归派生 Agent，未启动并行构建。

已实现可执行的纯 C++ 锚点休息事务，而不是计划或空壳：命令门禁、05:00/17:00 目标、60 Hz 怪物冷却扣减、完整候选、同步存档端口、保存成功后发布、失败保持旧态、同步重入防护，以及 `UGameInstanceSubsystem` 原生宿主。没有生肖代码，没有 Godot 存档导入或旧档解析。

**当前验证边界：自有实现和测试源文件已在编译批次中逐个通过编译，但最终模块构建仍被非本批持久化文件的编译错误阻断，未链接出包含本批最终代码的新 DLL。因此 13 个新增自动化测试已编写但尚未运行，不能标记为通过。** 详见第 6 节。

## 2. 固定源基线与逐条依据

源仓：`Z:/WSW/spirit-codex`；本次核对 `git rev-parse HEAD` 为 `987c87d5a0298ba64bef40f56f95c486b1f2f1ea`，与 `Docs/Engineering/Source-Baseline.md` 一致。以下是本批直接阅读的实现和样本；行号属于该提交。

| 源位置 | 已核对的规则 | UE 落点 |
|---|---|---|
| `src/domain/exploration/anchor_rest_rules.gd:5-9,12-25,36-43` | 一天 1440 分钟；黎明 300、黄昏 1020；未激活拒绝；`delta <= 0` 时加 1440，所以同刻选同一目标跨到次日 | 复用现有 `FSCWorldClock::MinutesUntilRest`；`ESCAnchorRestTarget` 只允许 Dawn/Dusk |
| `src/services/world_interaction_service.gd:39-49` | 执行前重新查锚点、应用交互门禁，再生成计划 | 每次 `TryRest` 都接收并重新校验当前请求/上下文，不缓存“菜单已打开”权限 |
| `src/views/game/game_root.gd:1113-1129` | 请求必须仍属于当前房间，且 `nearest_interactable()` 等于来源锚点；非法目标不推进 | `AnchorNotCurrent`、`AnchorOutOfRange`、`InvalidTarget` 等明确错误；失败不写候选 |
| `src/domain/exploration/interaction_rules.gd:202-215` | 危险门禁顺序：战斗 → 过场 → 特殊区域 → 怪物 Alert/Chase/Engage 聚合警戒；锚点受怪物警戒禁用 | 保持相同判定优先级；`FSCAnchorRestDangerPrecedenceTest` 精确断言顺序 |
| `src/views/game/game_root.gd:1130-1154` | 记录时间和怪物快照；冷却秒数 = `minutes * real_seconds_per_game_minute`；自动存档失败恢复两者；成功后同步怪物并关闭菜单 | UE 改为先构造候选，适配器确认发布后再一次性替换运行态；只发一次 `OnCommitted`，由宿主同步表现/菜单 |
| `src/domain/monsters/monster_cooldown_registry.gd:15-25,65-99,111-123` | 键为 `room_id/instance_id`；秒按 `round(seconds / sim_dt)` 转 tick；显式休息时所有房间记录扣 tick，零/负余量删除；不推进 AI tick | `FSCMonsterCooldownSet` 保存剩余 tick，60 Hz，稳定排序；`ElapseRest` 只扣冷却并返回到期键 |
| `src/domain/monsters/monster_ai_system.gd:6-18,237-252` | `SIM_DT = 1/60`；休息不执行 AI、移动、感知或遭遇，只同步到期可用性 | Rest 冷却模型不包含第二套 AI 时钟，也不调用 Tick/Timer；表现同步留给提交事件观察者 |
| `src/viewmodels/monster_vm.gd:229-234,248-257` | VM 转发休息冷却，快照键仍为剩余秒数 | 同时提供 `GetRemainingTicks` 和 `GetRemainingSeconds`，供原生存档适配器映射 |
| `data/data_assets/world_time/world_time_defs.json:6-9` | 当前 `real_seconds_per_game_minute = 1.0`，第 1 天 08:00（480 分钟） | 宿主配置默认 1.0；不硬编码另一份起始时钟 |
| `data/data_assets/exploration/rooms/start_room.json:74,102-115,122-135` | 源锚点 `anchor_start`；`mon_start_slime_a` 为 90 秒，`mon_start_stalker_a` 为 120 秒 | 测试采用相同业务 ID 和 90 秒样本；另用 200 秒验证未到期余量 |
| `tests/interaction_smoke.gd:289-305` | 未激活拒绝；04:00→05:00 = 60；06:00→次日 05:00 = 1380；17:00→次日 17:00 = 1440；未知目标拒绝 | `FSCAnchorRestTargetBoundariesTest` 使用硬编码源期望，不从 UE 输出反推期望 |
| `tests/game_root_smoke.gd:426-482` | 03:00→05:00；90 秒怪物恢复；队伍资源不变；时间/冷却同档；17:00 目标；自动存档失败时间与怪物一起回滚 | 覆盖完整候选、到期、旧提交保留、失败无成功事件、立即重试；本用例 API 根本没有治疗/队伍写入入口 |
| `docs/systems/世界时间.md:31-35`、`docs/systems/探索交互.md:26-30` | 当前范围内已激活锚点；05:00/17:00；原子保存；锚点休息不治疗 | 与实现及集成说明一致 |

本批没有重新运行 Godot 测试；源侧 `world_time_smoke.gd` 的历史实测结果见工程 `Docs/Engineering/Source-Baseline.md`，不能当作本批 UE 验证结果。

## 3. 实现结构与状态所有权

```text
USCWorldRestSubsystem（GameInstance 会话宿主）
  拥有 FSCWorldClock + FSCMonsterCooldownSet
        │ 每次命令显式传引用
        ▼
FSCAnchorRestService（普通 C++，无 UObject/UMG/磁盘依赖）
  校验 → 复制运行态 → 推进候选 → 调 ISCAnchorRestSaveAdapter
        │ 仅 bCommitted=true 后
        ▼
  替换两个运行态 → Broadcast 一次 OnCommitted

ISCAnchorRestSaveAdapter（端口）
  由原生持久化适配器实现；测试由故障注入假实现实现
```

关键语义：

1. `USCWorldRestSubsystem` 是跨地图原生集成点。只有新游戏/读档装配在完整快照校验后调用 `InitializeSession`；提交中换档和换适配器均被拒绝。
2. 请求字段由权威宿主在**执行当下**从房间/交互状态构造：`AnchorId`、`AnchorRoomId`、激活态、当前房间、最近交互物、范围及四种危险状态。UI 不得沿用过期菜单上下文。
3. 候选含原生 `SchemaVersion`、`CommitId`、锚点/房间、目标分钟、推进分钟、推进前总分钟、完整目标时钟、完整冷却表和到期怪物键。
4. 存档端口是同步关键事务边界：`bCommitted=true` 必须表示新 manifest 已可读；失败必须保留旧提交。不能把“已排队”当成功。
5. 保存失败时运行态从未被候选污染，不发成功事件；`TGuardValue` 在所有返回路径恢复 Busy。适配器回调和成功观察者中的再次休息返回 `ReentrantRequest`，不会嵌套写档或二次推进；后续独立请求可立即执行。
6. 冷却按 `round((MinutesAdvanced * RealSecondsPerGameMinute) / (1/60))` 扣 tick，包含非当前房间记录；到期删除，未到期保持 tick 精度。条目和到期键按 `RoomId/MonsterId` 稳定排序。
7. 成功事件只用于已提交事实：更新时钟 VM、同步怪物投影、关闭菜单。失败时保留菜单并展示映射后的本地化错误。锚点休息不恢复玩家或队伍资源。

## 4. 改动文件

### 运行时代码

- `Source/UESpiritCodex/Private/World/Rest/SCAnchorRestTypes.h`
  - 请求、实时上下文、目标、具名错误、完整候选、结果和已提交委托。
- `Source/UESpiritCodex/Private/World/Rest/SCMonsterCooldownSet.h`
- `Source/UESpiritCodex/Private/World/Rest/SCMonsterCooldownSet.cpp`
  - 60 Hz 冷却值类型、秒/tick 换算、稳定排序、休息扣减与非法输入保护。
  - 条目类型命名为 `FSCAnchorRestMonsterCooldown`，避免与数据域现有全局 `FSCMonsterCooldown` 冲突。
- `Source/UESpiritCodex/Private/World/Rest/SCAnchorRestSaveAdapter.h`
  - 原生同步候选提交端口与保存结果。
- `Source/UESpiritCodex/Private/World/Rest/SCAnchorRestService.h`
- `Source/UESpiritCodex/Private/World/Rest/SCAnchorRestService.cpp`
  - 门禁、计划、候选提交、运行态发布和重入防护。
- `Source/UESpiritCodex/Private/World/Rest/SCWorldRestSubsystem.h`
- `Source/UESpiritCodex/Private/World/Rest/SCWorldRestSubsystem.cpp`
  - `USCWorldRestSubsystem` 会话宿主、初始化/换档屏障、查询和命令入口。

### 测试

- `Source/UESpiritCodex/Private/Tests/Rest/SCAnchorRestTestSaveAdapter.h`
  - 仅测试用内存适配器，支持故障和同步回调注入。
- `Source/UESpiritCodex/Private/Tests/Rest/SCMonsterCooldownSetTests.cpp`
- `Source/UESpiritCodex/Private/Tests/Rest/SCAnchorRestServiceTests.cpp`
- `Source/UESpiritCodex/Private/Tests/Rest/SCWorldRestSubsystemTests.cpp`

## 5. 新增精确测试清单

### `SC.Domain.AnchorRest.*`（12 个）

1. `CooldownSecondsToTicksMatchesGodotRounding`：0、1、0.5、0.49 tick、90 秒=5400 tick，NaN/Inf 拒绝。
2. `CooldownDeltasMatchSourceSamples`：120 分钟=7200 tick；90 秒到期；200 秒剩 4800 tick/80 秒；540 分钟=32400 tick。
3. `CooldownUsesConfiguredTimeScaleAndStableOrder`：0.5 秒/游戏分钟；跨房间到期；稳定键顺序。
4. `InvalidCooldownDeltaDoesNotMutate`：负分钟、非法比例、溢出、非法 ID 均不改旧值。
5. `RejectsCurrentRangeActivationAndDangerGatesWithoutWrites`：空 ID、非当前房、非当前交互物、离开范围、四种危险、未激活、未知目标；逐项断言时间/冷却不变且适配器零调用。
6. `DangerPrecedenceMatchesInteractionRules`：组合危险下逐层验证源判定优先级。
7. `DawnDuskAndSameTimeTargetsMatchSource`：60、1380、1440、540 分钟边界及最终总分钟。
8. `PersistsThenPublishesOneCompleteCandidate`：03:00→05:00、一次写档/事件、候选与运行态一致、冷却到期、原生候选内存往返。
9. `FailedCommitKeepsOldStateAndDoesNotStayBusy`：旧提交 ID/时间/冷却保持；运行态不变；无成功事件；失败后不卡 Busy；重试仅推进一次并生成新 `CommitId`。
10. `ReentrantAdapterCommandIsRejectedWithoutNestedCommit`：适配器回调重入返回明确错误，只有一次写档和一次推进。
11. `ReentrantCommittedObserverIsRejectedAndGuardRecovers`：成功观察者重入不嵌套提交，下一次独立请求仍可成功。
12. `MissingAdapterAndClockOverflowDoNotWriteOrMutate`：无适配器、非法比例、`int64` 时钟上限均无写盘、无部分状态。

### `SC.Integration.AnchorRest.*`（1 个）

13. `NativeGameInstanceSubsystemHostsSessionUseCase`：真实原生宿主转发、会话持有状态、提交事件、提交期间禁止换会话/适配器、候选恢复及 teardown 后无适配器拒绝。

以上均为**已编写、待运行**；不是结果宣称。

## 6. 实际构建/测试记录

环境：本机 `Z:/Epic Games/UE_5.9`，目标 `UESpiritCodexEditor Win64 Development`。所有实际编译调用均先检查进程并串行执行。

使用的构建命令：

```powershell
& 'Z:\Epic Games\UE_5.9\Engine\Build\BatchFiles\Build.bat' `
  UESpiritCodexEditor Win64 Development `
  '-Project=Z:\Unreal Projects\UESpiritCodex\UESpiritCodex.uproject' `
  -WaitMutex -NoHotReload
```

实际结果：

- `Saved/Logs/SCAnchorRest-Build.log`：首次实际编译发现本批 `TArray::Reverse` 误用，已修正；同时出现非本批持久化/合作代码错误。
- `Saved/Logs/SCAnchorRest-Build-Rerun.log`：本批服务、冷却、宿主及测试源均出现成功编译动作；模块仍因非本批 `SCPersistenceCodec.cpp`、`SCCoopService.cpp` 错误失败。合作代码后来由其所有者修正，本批未改。
- `Saved/Logs/SCAnchorRest-Build-Final.log`：更新候选审计字段和失败重试断言后，本批相关编译无报错；仍被 `SCPersistenceCodec.cpp` 阻断。
- `Saved/Logs/SCAnchorRest-Build-AfterRename.log`：最终模块仍失败；当前外部阻断为：
  - `Private/Data/Persistence/SCPersistenceCodec.cpp:24,70`：`TIsTriviallyCopyable` 未解析（C3861）。
  - `Private/Tests/Persistence/SCPersistenceTests.cpp:258`：`TArray<FSCResourceDelta>::Reverse` 不存在（C2039）。

这些文件不在本批可写范围，未越权修复。由于最终模块没有链接成功，未启动 Unreal 自动化，避免用旧 DLL 伪造本批结果。外部所有者修复后，先完整构建，再执行：

```powershell
& 'Z:\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' `
  'Z:\Unreal Projects\UESpiritCodex\UESpiritCodex.uproject' `
  -Unattended -NullRHI -NoSplash -NoSound -NoP4 `
  -ExecCmds='Automation RunTests SC.Domain.AnchorRest' `
  -TestExit='Automation Test Queue Empty' `
  -AbsLog='Z:\Unreal Projects\UESpiritCodex\Saved\Logs\SCAnchorRest-Domain.log'

& 'Z:\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' `
  'Z:\Unreal Projects\UESpiritCodex\UESpiritCodex.uproject' `
  -Unattended -NullRHI -NoSplash -NoSound -NoP4 `
  -ExecCmds='Automation RunTests SC.Integration.AnchorRest' `
  -TestExit='Automation Test Queue Empty' `
  -AbsLog='Z:\Unreal Projects\UESpiritCodex\Saved\Logs\SCAnchorRest-Integration.log'
```

验收必须看到 12+1 个测试全部 `Result={Success}` 和队列正常结束；进程退出码为 0 本身不够。

## 7. 集成步骤（负责人执行）

1. **先恢复可构建基线。** 由对应所有者解决第 6 节两个非 Rest 编译错误，完整链接 Editor，再运行上述测试。
2. **实现真正的原生存档适配器。** 当前并行数据域已有 `FSCWorldPersistence` / `FSCPersistentSnapshot`。在数据/装配负责人路径实现 `ISCAnchorRestSaveAdapter`：
   - 从 `CreateCandidate()` 取当前完整原生快照，保留 `WorldId`、`PartialMinutes`、激活锚点、资源账本及未涉及字段。
   - 将 `Candidate.WorldClock.GetTotalMinutes()` 写入候选 `World.TotalMinutes`。
   - 将 `FSCMonsterCooldownSet::GetEntries()` 逐条映射为持久化秒数（`GetRemainingSeconds` 或 `RemainingTicks / 60.0`），使用稳定 `RoomId/MonsterId`。
   - 调用 `FSCWorldPersistence::CommitCandidate(...)`；只有 `bIsSuccess` 才返回 `FSCAnchorRestSaveResult::Success()`，失败返回其 `Message`。
   - 本用例 `Candidate.CommitId` 是命令/候选关联 ID；现有 `CommitCandidate` 会另生 manifest CommitId，适配器不得谎称二者相同。如需统一审计 ID，由持久化契约所有者增加显式支持。
3. **禁止双推进。** 数据域当前另有 `FSCWorldPersistence::RestAtAnchor`（`Private/Data/Persistence/SCWorldPersistence.cpp:125-182`），它会独立推进时间并直接按浮点秒扣冷却。本用例适配器应调用通用 `CommitCandidate`，**不要**再调用 `RestAtAnchor`，否则时间会推进两次且冷却口径不同。集成负责人需决定保留该旧入口为内部复用、迁移其调用方或删除；迁移前不得让 UI 同时可达两套入口。
4. **装配原生宿主。** 新游戏/读档完成校验后：
   ```cpp
   USCWorldRestSubsystem* Rest = GameInstance->GetSubsystem<USCWorldRestSubsystem>();
   Rest->ConfigureAnchorRest(NativeSaveAdapter, 1.0);
   Rest->InitializeSession(LoadedClock, LoadedCooldowns);
   ```
   时间比例应来自 UE 原生定义目录；当前源基线为 1.0。不要在每次打开菜单时重置 Session。
5. **接交互与 UI。** 每次按钮命令都采集最新房间、最近交互物、范围、激活态和危险状态并调用 `RequestAnchorRest`。仅 `bSucceeded` 后关闭菜单；失败保持菜单并用 `ESCAnchorRestError` 映射 `FText`/String Table。内部适配器英文诊断不应直接当玩家文本。
6. **接已提交表现。** 订阅 `OnAnchorRestCommitted`，用候选总分钟调用现有 `USCWorldClockViewModel::SetCommittedMinutes`，按 `ExpiredMonsterKeys`/冷却快照同步怪物实体。不得在治疗入口复用本命令；篝火、进入锚点恢复和独立记录点仍是不同用例。
7. **权威与生命周期。** 联机时只在房主权威端执行和持久化，访客发送意图并等待提交结果。返回标题/换档先等待当前同步调用退出，再 teardown；本端口不承诺跨线程或异步回调安全。
8. **端到端补验。** 在测试房验证成功、危险/未激活/离开范围、写失败不闪成功值、退出重进、怪物到期仅复活一次；Development Game 包重跑。本文没有声称这些已完成。

## 8. 未决与明确缺口

- 真正的磁盘适配器装配、房间 Actor、UMG 菜单和测试地图不在本批写入范围，尚未形成可玩的 PIE 闭环。
- `FSCWorldClock` 当前只有整数总分钟，没有源版 `partial_minutes`。本批未越权修改共享时钟；原生适配器必须保留存档候选中的 `PartialMinutes`，完整自然时间/读档整合由时钟与持久化所有者处理。
- 本批 13 个自动化尚受外部模块编译错误阻断；无 UE 运行结果、PIE 录屏、Development 包或 Android 验证。
- 冷却值类型只负责源版“休息扣冷却”语义，不拥有怪物 Actor、AI tick、 RNG 或复活表现；这些通过宿主和已提交事件集成。
- 请求的信任边界是权威宿主提供的实时快照。装配层仍需从房间定义确认 ID 存在且类型为锚点，不能让客户端任意伪造激活/范围/危险字段。
- 当前端口刻意同步且依赖简单；若未来改异步保存，必须增加 SessionGeneration/命令 ID、取消与旧会话回调隔离，不能只把现有接口改成 fire-and-forget。
