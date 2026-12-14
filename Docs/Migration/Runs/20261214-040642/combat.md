# 回合战斗领域迁移交接

## 1. 基线、范围与结论

- 源工程：`Z:/WSW/spirit-codex`。
- 固定提交：`987c87d5a0298ba64bef40f56f95c486b1f2f1ea`（本次在源目录执行 `git rev-parse HEAD` 核对一致）。
- 源基线引擎：Godot `4.7.2.stable.official.ed1daf0bf`，见 `Docs/Engineering/Source-Baseline.md`。
- 目标：UE 5.9、现有 `UESpiritCodex` Runtime 模块、普通 C++ 回合领域模型。
- 本次写入仅限 `Source/UESpiritCodex/Private/Domain/TurnCombat/`、`Source/UESpiritCodex/Private/Tests/TurnCombat/` 和本文；未修改 `.uproject`、`.Build.cs`、Config、共享 Contracts、地图或资产。
- 未使用 ASC/GAS、Actor Tick、Timer、动画回调或全局随机；未加入生肖，未读取或导入 Godot 存档。

已落地可编译的 BUFF 定义/实例与期限规则、行动值时间线、分层护盾、伤害/治疗核心，以及 14 个自动化测试。**本次所有新增 `.cpp` 均通过 UE 单文件编译；整模块链接被工单外的 Progression 测试错误阻断，因此 14 个自动化测试已编写但尚未实际运行，不能记为测试通过。** 详见第 6 节。

## 2. 精确源依据与移植对应

以下路径均相对固定源提交，行号对应该提交而非工作区后续版本。

| 源依据 | 可观察语义 | UE 落点 |
|---|---|---|
| `src/domain/combat/buff_rules.gd:29-59` | 五种期限所有者、五种叠加工期规则、四种到期层数规则；旧 `stack_mode` 的 `stack` 与 `refresh` 都映射到 `refresh` | `SCBuffDefinition.h`、`SCBuffRules.cpp` 的枚举解析与 `ResolveAddRule` |
| `src/domain/combat/buff_rules.gd:65-107` | 缺省/非法值回落、按 category 推导极性、无限/可见/钩子字段 | `FSCBuffDefinition`、`ResolvePolarity` |
| `src/domain/combat/buff_rules.gd:116-126` | `stack/refresh/keep/max/min` 工期合并 | `FSCBuffRules::MergeTurns` |
| `src/domain/combat/buff_rules.gd:132-179` | 死亡/未知状态拒绝；新建、叠层上限、满层仍刷新、锁层/锁回合、来源更新 | `FSCBuffRules::Apply`、`FSCBuffInstance` |
| `src/domain/combat/buff_rules.gd:183-205` | `owner/character/creator/friendly/enemy`；后两者是 `SIDE_ALLY/SIDE_ENEMY` 绝对阵营 | `FSCBuffRules::ShouldTick` |
| `src/domain/combat/buff_rules.gd:209-259` | 最后一回合、到期减层/取半、保留层数后按定义回合重启；用保留数组避免遍历中就地删项 | `OnDurationEnd`、`ProcessTurnElapsed` |
| `src/domain/combat/buff_rules.gd:263-297` | 描述占位替换、无限符号、部分层数消耗 | `Describe`、`Consume` |
| `src/domain/combat/status_defs.gd:9-88` | 状态表字段、顺序、ID/持续/层数/旧模式/修饰键校验 | `FSCBuffDefinitionCatalog::Validate`；Domain 不负责磁盘 IO |
| `src/domain/combat/status_defs.gd:91-168` | 查询、顺序 ID、持续/层数/概率、DOT 与控制定义 | `FSCBuffDefinitionCatalog` 与 `FSCBuffDefinition` 中的 DOT/Control 字段 |
| `src/domain/combat/combat_status.gd:11-69`、`combat_unit.gd:101-129,164-204` | 实例期限字段、存活判断、基础/有效属性、状态与护盾聚合字段 | `SCBuffInstance.*`、`SCCombatUnit.*` |
| `src/domain/combat/status_rules.gd:9-25` | 状态修饰按层相加，再叠战斗内 Aura | `FSCBuffRules::CollectModifiers` |
| `src/domain/combat/action_value_timeline.gd:22-42` | `AV=10000/SPD`、开场减 50、先后手位移 | `FSCActionValueTimeline::Setup` |
| `src/domain/combat/action_value_timeline.gd:45-101` | 最小 AV、SPD/我方/槽位 tie-break、消费、延迟、独立插入记录 | `Next`、`Consume`、`Delay`、`Insert` |
| `src/domain/combat/action_value_timeline.gd:104-173` | 首轮 100、后续 150、轮末卡、无副作用预览与每单位未来卡 | `RoundOf`、`NextRoundMarker`、`Preview`、`Upcoming` |
| `src/domain/combat/action_value_timeline.gd:175-185` | SPD 含状态修饰，成本下限 1 | `SpeedOf`、`CostOf` |
| `src/domain/combat/shield_rules.gd:18-88` | 普通护盾同源取大并续期；typed 护盾同源相加上限；最多 6 层 | `FSCShieldRules::Apply/ApplyTyped/Trim` |
| `src/domain/combat/shield_rules.gd:91-163,196-208` | 最新兼容层先吸收、类型过滤、0.5 残层阈值、只在携带者行动收尾衰减、聚合重算、挤掉最旧层 | `Absorb`、`Tick`、`Sync`、`Clear` |
| `src/domain/combat/damage_rules.gd:9-66` | 攻防属性、等级 DEF_K、暴击注入、破韧易伤、增减伤与向下取整 | `FSCDamageRules::Mitigation/ResolveHit` |
| `src/domain/combat/damage_rules.gd:69-87` | 真实伤害只看 MATK×系数，绕过防御和护盾 | `TrueDamage`、`ApplyTrueDamage` |
| `src/domain/combat/damage_rules.gd:90-145` | 治疗/护盾量、旧标量护盾提升、先盾后血、治疗上限、死亡清盾 | `HealAmount`、`ShieldAmount`、`ApplyDamage`、`ApplyHeal` |
| `data/data_assets/combat/combat_params.json:5-20` | `10000/0.3/100/150` 与伤害参数 | `FSCCombatParameters` 默认值 |
| `data/data_assets/combat/status_effects.json:7-308` | 固定表中的 14 条实际状态 | `SCTurnCombatFixtures.cpp` 逐字段转录的测试夹具 |
| `tests/battle_rules_smoke.gd:59-84` | 100 ATK、60 DEF、10 级得到 80；100 扣血；30 盾吸 50 后扣 20；治疗 120 到上限 | `FSCDamageSourceFormulaTest` |
| `tests/battle_rules_smoke.gd:138-229` | BUFF 叠加、取半、五种期限矩阵、character 三次行动到期 | `SCBuffRulesTests.cpp` |
| `tests/battle_rules_smoke.gd:232-261` | 高速先动、开场 AV、100/250 轮边界 | `SCActionValueTimelineTests.cpp` |
| `src/domain/combat/battle_session.gd:1303-1330,1482-1519` | 选出行动者后立即 Consume；行动收尾对所有存活单位计时 | 固定输入重放采用同次序；集成约束见第 5 节 |

### 明确保留的旧行为

1. 新字段 `duration_on_add_stack` 优先；缺失时旧 `stack_mode=stack` **不是** 工期相加，而是刷新。直接调用 `BuffRules.add_rule` 时，`keep/max/min` 还会原样传入合并函数，尽管 `StatusDefs` 会把这些旧字段值判为非法；UE 也保留这个直调边界。
2. `buff_rules.gd:177` 的 `refreshed` 使用 `existing.turns != before`（其中 `before` 是旧层数），不是旧回合数。`FSCBuffApplyResult::bRefreshed` 故意保留此可观察怪异行为，未在移植中静默修复。
3. 有限状态回合降到 0 后，`reduce/halve_*` 若仍有余层，回合数重置为定义值，而非本次 override 值。
4. 普通护盾刷新取较大值；typed 护盾才做同源相加并受 cap 限制。吸收顺序为数组尾部到头部， typed 层只吸收匹配类型。
5. `shield_rules.gd` 注释与实现不完全一致，实际 `_trim` 是只移除最旧层；UE 按实际实现移植。
6. 驱散、免疫和效果优先级没有被实现或启用；`bDispellable` 仅作为定义字段保留，不凭空新增玩法。

## 3. 改动文件

### Domain：`Source/UESpiritCodex/Private/Domain/TurnCombat/`

- `SCCombatTypes.h`：阵营、先手、伤害类型。
- `SCCombatParameters.h`：固定源参数默认值。
- `SCBuffDefinition.h/.cpp`：状态定义、DOT/Control 数据、顺序目录与校验。
- `SCBuffInstance.h/.cpp`：实例 ID、施加序号、来源/目标、层数、期限、锁与剩余比例。
- `SCCombatUnit.h/.cpp`：战斗数值快照、状态/护盾层、有效属性。
- `SCBuffRules.h/.cpp`：施加、叠加、期限归属、到期、消耗、描述、修饰汇总。
- `SCActionValueTimeline.h/.cpp`：行动值、轮次、延迟/插入、预览。
- `SCShieldRules.h/.cpp`：普通/typed 护盾、吸收、衰减、聚合。
- `SCDamageRules.h/.cpp`：命中、真实伤害、治疗、护盾量和扣血。

### Tests：`Source/UESpiritCodex/Private/Tests/TurnCombat/`

- `SCTurnCombatFixtures.h/.cpp`：固定提交的 14 条状态定义和 `battle_rules_smoke.gd` 单位夹具。
- `SCBuffRulesTests.cpp`：6 个测试。
- `SCActionValueTimelineTests.cpp`：4 个测试，含真实夹具的 8 行动固定输入双重重放。
- `SCDamageShieldTests.cpp`：4 个测试。

这些类型均在 Private 内，不形成跨模块公共契约，也未要求共享 Build.cs 增加依赖。

## 4. 自动化覆盖清单

完整测试前缀：`SC.Domain.TurnCombat`。

1. `Buff.SourceDefinitionsAndLegacyStacking`：14 条真实定义、校验、叠层上限、实例身份、旧刷新。
2. `Buff.AddStackDurationMatrix`：五种工期规则与旧直调 `keep/max/min`。
3. `Buff.DurationOwnershipMatrix`：五种期限、敌人携带时的绝对 friendly、无限与锁回合。
4. `Buff.LastTurnReduceHalveAndRestart`：最后回合、3→2→1→0、奇数向上/向下取半。
5. `Buff.LocksConsumeAndDescription`：锁层、部分消耗、中文描述、死亡/未知拒绝。
6. `Buff.CharacterCountsBothSides`：我方与敌方合计三次行动到期。
7. `ActionValue.OpeningAndRoundBoundaries`：开场减 50、高速先动、100/250 边界、先手位移。
8. `ActionValue.TiebreakAndStatusSpeed`：精确同值我方优先、状态 SPD 影响成本。
9. `ActionValue.InsertDelayAndSideEffectFreePreview`：预览不改状态、插队零耗时、延迟与消费。
10. `FixedInputReplayMatchesEventsAndFinalState`：真实 poison/护盾/单位、8 个固定暴击 roll，两次比较事件序列、HP、AV 和层数。
11. `Damage.SourceFormulaAndLegacyScalarShield`：源数值样本、旧标量护盾和治疗上限。
12. `Damage.InjectedCritBreakAndStatusModifiers`：注入暴击、破韧、真实 `rock_guard` 减伤、治疗/护盾公式。
13. `Shield.NewestCompatibleLayerRefreshCapAndExpiry`：最新兼容层、普通/typed 刷新、类型过滤、6 层、 owner 衰减。
14. `Damage.TrueDamageBypassesShieldAndLethalClears`：真实伤害绕盾、致命截断与清盾。

## 5. 集成步骤与所有权约束

1. **定义适配器在 Data 层完成。** 将选定源 `status_effects.json` 转为 `TArray<FSCBuffDefinition>`，保持 JSON 顺序并调用 `Validate()`；战斗只在无错误时启用目录。Domain 不应读取 `res://`、磁盘或 Godot 存档。测试夹具不是第二份生产真值。
2. **保留字段“是否存在”。** 新 `duration_on_add_stack` 存在且有效时设置 `TOptional`；不存在时 Reset，并原样保留 `stack_mode`。非法新值要按源逻辑回落旧字段，不能简单默认成 `stack` 工期。`polarity/apply_chance` 也使用 Optional 区分缺省。
3. **战斗会话按值拥有单位和目录。** `FSCActionValueTimeline::SetStatusDefinitions` 是非 owning 指针，目录必须比时间线活得久。不要把战斗 HP/BUFF 写入 ASC 或长期角色记录。
4. **显式推进。** `Setup` 后调用 `Next`；按 `battle_session.gd:1327` 在行动结算前 `Consume`。正常行动结束时，遍历所有存活单位，以刚行动单位为 Actor 调用 `ProcessTurnElapsed` 和 `FSCShieldRules::Tick`。DOT、控制跳过和插入窗口需要会话层编排，不能由 UI/Tick 驱动。
5. **速度变化需会话层重标 AV。** 源 `battle_session.gd:1207-1213` 在状态改变 SPD 后执行 `av_remaining *= speed_before / speed_after`；该逻辑不属于原 `ActionValueTimeline`，本次未擅自内嵌。集成时必须移植并产生 AV 事件。
6. **随机由调用方注入。** `ResolveHit` 的 `CriticalRoll` 为空时与源空 RNG 一样不暴击；要重放须保存输入 roll 或实现明确的 UE 随机流。相同 Godot seed 不代表跨引擎随机序列相同。
7. **事件需要会话级统一编号。** 本次 BUFF elapsed event 的 Sequence 是单次 `ProcessTurnElapsed` 内稳定顺序；战斗会话还需生成全局 Sequence/ActionId，并把命中拆分与 `FSCDamageApplication` 合成事件，再供 UI/日志消费。
8. **集成后验收命令：**

```powershell
& 'Z:\Epic Games\UE_5.9\Engine\Build\BatchFiles\Build.bat' `
  UESpiritCodexEditor Win64 Development `
  '-Project=Z:\Unreal Projects\UESpiritCodex\UESpiritCodex.uproject' -WaitMutex

& 'Z:\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' `
  'Z:\Unreal Projects\UESpiritCodex\UESpiritCodex.uproject' `
  -unattended -NullRHI -nop4 `
  '-ExecCmds=Automation RunTests SC.Domain.TurnCombat; Quit' -log
```

必须检查日志中的测试成功数和 `Automation Test Succeeded`，不能只看进程退出码。

## 6. 实际验证结果与阻断

| 项目 | 实际结果 |
|---|---|
| 源提交核对 | 通过，HEAD 为 `987c87d5a0298ba64bef40f56f95c486b1f2f1ea` |
| 新增 Domain 7 个 `.cpp` | 分别用 UBT `-SingleFile` 编译，全部 `Result: Succeeded`；最终修改后的 `SCBuffRules.cpp` 已重编通过 |
| 新增 Tests 4 个 `.cpp` | 分别用 UBT `-SingleFile` 编译，全部 `Result: Succeeded`；最终修改后的 BUFF/Timeline 测试已重编通过 |
| 整模块 Editor 构建 | 未完成。早期还遇到 Persistence/Coop 错误，随后由各自所有者变化；最近一次在已执行动作中报告 `Private/Tests/Progression/SCProgressionAccountTests.cpp` 的 `int64` `TestEqual` 重载歧义（如 90-107、163-200 行）及指针绑定引用错误（126、190 行）。本工单未修改这些文件 |
| 14 个 TurnCombat 自动化 | **未运行**：整模块失败，无法链接包含新测试的 Editor DLL；不是 14 个测试通过，也不是测试断言失败 |
| Godot 源测试 | 本次未复跑；采用文档基线中 `battle_rules_smoke.gd` 已通过的记录，未把它当作 UE 结果 |
| PIE / Development Game / Cook / 设备 | 未执行 |

单文件验证使用同一目标、同一工程与 `-WaitMutex`，所有构建串行。整模块失败不能由单文件成功替代，集成负责人需在共享分支可链接后重跑完整测试。

## 7. 未覆盖范围 / 后续工单

- 未移植完整 `battle_session.gd` 阶段机、技能/目标/AI、回合事件总线、胜负与奖励；本交付是领域核心，不是可玩的完整战斗。
- 未移植 `action_order_manager.gd` 的未来召唤物、pull-forward/display-order 扩展；基础 Timeline 的 insert/delay/preview/upcoming 已完成。
- 未移植 `reserve_buff_rules.gd`、替补转场、准备/撤退流程；需要独立样本和所有者。
- 未移植 `StatusRules` 的 H/R/保底概率、DOT 回合开始结算、控制行动限制与嘲讽查询；定义字段已保留，修饰汇总已完成。
- 未实现驱散/免疫/优先级，与源边界一致；若产品决定补齐，应先更新规则与样本。
- 未移植韧性、元素点、元素克制、破韧事件、子被动与战斗 AttributeOwner；伤害核心只覆盖本工单所需字段。
- `ShieldRules.entries` 的 UI ratio 快照未单独提供；UI/VM 应从层值生成只读展示 DTO，不在 Domain 引入颜色令牌。
- 尚未做 Godot↔UE 的双引擎批量逐事件对照；当前精确数值样本来自源测试，固定输入重放证明 UE 自身确定性，不证明随机算法跨引擎一致。
