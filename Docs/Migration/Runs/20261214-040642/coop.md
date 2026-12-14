# Coop 房主权威合作服务交接

## 1. 范围与结论

本批实现一个 **UE 5.9、纯 C++、每个房主世界一份的内存权威模型**，不是设计稿或空壳。已落地：

- 世界成员加入/离开，含房主最多 4 人；重复加入幂等，房主不能直接离开世界。
- 世界成员与小队成员分离；房主 `A`、队长 `B`、角色所有者互不绑定。
- 非队长碰怪请求、当前队长拒绝/确认、请求取消、30 秒默认超时。
- 请求绑定 `RequestId / PartyId / RosterRevision / MonsterInstanceId / 请求者 / 确认队长 / 精确成员顺序`；重复接触复用请求，重复确认返回同一个 `EncounterId`。
- 阵容加入、退出、移动、角色所有权变化、换队长、解散、怪物失效、超时均使待确认请求失效；确认时再次核对全部关键状态。
- 确认时冻结参战角色与所有者快照；未组队玩家不会进入快照。战斗中的命令逐次检查世界成员、活动遭遇、角色归属、当前行动者和命令 ID。
- 胜利奖励只进入房主世界的经验/金币账本，按 `EncounterId` 至多结算一次；非法奖励与整数溢出不会部分入账。
- 没有任何 `UFUNCTION`、Server RPC、任意属性/字段写接口、Godot 存档导入或十二生肖代码。

**验证边界：本批测试是直接调用同一 `FSCCoopService` 权威实例的进程内集成测试，不是网络覆盖。** 截至本文件当前记录，两份 Coop 源文件已经实际编译成 `.obj` 且 SARIF 无诊断；完整 Editor 被本工单外的 Persistence 编译错误阻断，因此尚未链接并运行自动化测试。详见第 6 节，不能把本批描述为“联机测试通过”。

## 2. 固定源基线与实现依据

源工程：`Z:/WSW/spirit-codex`  
固定提交：`987c87d5a0298ba64bef40f56f95c486b1f2f1ea`（本批再次用 `git rev-parse HEAD` 核对）。

### UE 目标契约（直接决定本批规则）

- `Docs/Engineering/Architecture.md:33`：最多 4 人（含房主）；不导入真实 Godot 存档。
- `Docs/Engineering/Architecture.md:35-39`：世界/小队分离、独立房主与队长、非队长请求与队长确认、确认时重核、请求失效条件、当前单位控制、`EncounterId` 结算去重、奖励进入房主世界。
- `Docs/Engineering/Architecture.md:47`：A 开房、B 队长、C 碰怪、D 不入队，以及重复确认和越权命令验收样本。
- `Docs/Engineering/World-And-Battle.md` 的“回合执行器与跨界交接”：战斗模型独占战斗规则，协调器按遭遇去重，临时战斗状态销毁。
- `Docs/Engineering/Project-Standards.md:34-55`：服务与测试落位、命名、具名失败结果、业务 ID 日志与可替换时钟。

### Godot 可观察行为（只作行为证据，不复制引擎 API）

- `src/services/encounter_service.gd:108-129`：遭遇载荷携带 `encounter_id` 与怪物实例 ID。
- `src/viewmodels/monster_vm.gd:120-121,179-188`：接触前检查怪物可用性。
- `src/viewmodels/monster_vm.gd:212-226`：战斗结果按怪物实例回写。
- `src/domain/combat/battle_session.gd:61-127`：保存 `encounter_id`、装配友方；空友方名单不能开战。
- `src/domain/combat/battle_session.gd:159-180,246-248`：指令由会话校验，且当前单位必须是可接受命令的我方单位。
- `src/domain/combat/battle_session.gd:1573-1597`：胜利时才生成奖励结果。
- `src/domain/combat/battle_reward_rules.gd:30-76`：奖励载荷的经验与金币计算；本批不另写一套公式，只接收战斗执行器已算出的 `Experience/Gold`。
- `src/domain/team/team_state.gd:128-177`：角色槽位去重、交换与出战顺序是显式操作，支持本批把阵容移动视为版本变化。
- `src/views/game/game_root.gd:1591-1617`：宿主接收遭遇请求并保存活动遭遇。
- `src/views/game/game_root.gd:1990-2016,2043-2060`：战斗完成回写怪物与胜利奖励。
- `tests/encounter_integration_smoke.gd:52-64,80-97`：源版实测覆盖真实接触、重复防护、胜利后怪物不可再触发。
- `tests/battle_session_smoke.gd:309-327`：源版奖励断言与 `exp/gold` 结果。

**差异说明：** 固定 Godot 基线没有本批的网络房主/小队/队长权限模型；这些来自 UE 总纲新增契约，不声称是 Godot 网络奇偶。源版 `game_root.gd:2043-2060` 当时只记金币日志，UE 本批按新合作契约建立房主世界金币账本；奖励数值公式仍归战斗/养成域，未在本服务中改写。原工程中的“多人多敌”指多个战斗单位，不等于网络多人测试。

## 3. 改动文件

仅新增以下授权路径文件，没有改 `.uproject`、`Config`、`Build.cs`、共享 Contracts、地图或其他 Agent 文件：

1. `Source/UESpiritCodex/Private/Services/Coop/SCCoopService.h`
   - 具名错误码、请求/遭遇/角色控制/结算快照。
   - `FSCCoopService` 客户端意图入口、可信房主适配器入口和只读查询。
2. `Source/UESpiritCodex/Private/Services/Coop/SCCoopService.cpp`
   - 完整状态转换、权限检查、失效/去重、冻结参战快照、指令序号和房主奖励账本。
3. `Source/UESpiritCodex/Private/Tests/Coop/SCCoopServiceTests.cpp`
   - 5 个 `SC.Integration.Coop.*` 自动化测试。
4. `Docs/Migration/Runs/20261214-040642/coop.md`
   - 本交接。

## 4. 状态所有权与关键语义

### 4.1 世界、成员、小队

- `WorldMemberOrder + WorldMembers` 是世界成员唯一写入处；构造时加入房主，容量检查在写入前完成。
- `Party` 是小队唯一写入处；`CreateParty` 的创建者成为队长，但不要求是房主。
- 角色所有权由 `AuthoritySetActorOwnership(房主, 目标玩家, 稳定角色ID列表)` 设置；同一角色不能同时属于两个世界成员。
- 队长离队时按小队加入顺序提升下一人；最后一人离队则解散。此确定性规则是本批为实现离队契约补足的内存策略，网络断线重连策略仍需集成确认。
- `MovePartyMember` 会改变顺序并递增版本；不是只改 UI。

### 4.2 请求与遭遇

- `RequestEncounter` 只接受同世界、同小队且非队长的请求者；怪物必须已登记且可用，小队至少有一个角色。
- 同一小队、同一怪物已有待确认请求时返回原 `RequestId` 和 `bIsDuplicate=true`，不会生成第二条。
- `ConfirmEncounter` 对首次确认检查：当前队长、`PartyId`、版本、队长、成员顺序、请求者仍在队、怪物可用、无活动遭遇、非空角色快照。
- 首次确认原子地写请求终态、生成 `EncounterId`、冻结参战快照并占用怪物；重复确认返回已有 ID，不新增战斗。
- `Rejected / Cancelled / Expired / Invalidated` 请求保留终态供迟到包查询，但不能重新打开。
- `AuthorityAdvanceTime` 由房主适配器显式推进，不读墙钟、不创建 Timer；测试可注入确定时长。

### 4.3 指令与奖励

- `AuthoritySetCurrentActor` 只能由房主战斗适配器在真实回合推进时调用；队长身份本身没有此权限。
- `SubmitActorCommand` 不接受队长替别人下令。成功回执含单调 `CommandSequence`；同玩家同 `CommandId` 的重试返回首次序号，战斗适配器不得再次执行。
- 遭遇结算后不再接受指令。离世界玩家即使仍在冻结快照中，也因不再属于世界而被拒绝。
- `AuthoritySettleEncounter` 只接受房主 ID；先检查非负奖励、非胜利零奖励和两个余额的溢出，再一次提交。
- 首个结算记录不可被后续不同载荷覆盖。胜利使怪物不可用；撤退/失败只允许零奖励并恢复怪物可用。

## 5. 自动化测试矩阵

测试文件：`Private/Tests/Coop/SCCoopServiceTests.cpp`。

| 自动化测试名 | 覆盖输入与精确断言 |
|---|---|
| `SC.Integration.Coop.HostWorldJoinLeaveIsIdempotentAndLimitedToFour` | A/B/C/D 满员、D 重复加入不占位、E 被拒绝、房主离开被拒、D 离开后 E 可补位。 |
| `SC.Integration.Coop.ABCDLeadershipControlAndHostRewardAuthority` | A 房主、B 队长、C 请求、D 只在世界；C 重复请求去重；A 不能替 B 确认；B 两次确认只一场；D 不进战；B/C 不能互相下令；非房主不能改怪物/归属/当前行动者/结算；指令重试不重复；A 的 120 经验/30 金币只入账一次，999/999 冲突重试不覆盖。 |
| `SC.Integration.Coop.CancelRejectMoveLeaveAndLeaderChangeInvalidateRequests` | C 取消、B 拒绝、B 移动 C 的阵容位置、C 离世界、B 转交队长给 A；所有旧请求均不能开战，版本递增和终态正确。 |
| `SC.Integration.Coop.TimeoutMonsterLossAndDisbandInvalidatePendingRequests` | 5 秒注入超时、访客不能推进权威时间、怪物失效、解散；均不能确认旧请求。 |
| `SC.Integration.Coop.NonVictoryRewardsAreRejectedAndSettlementIsAtomic` | 撤退携带正奖励被拒且余额/活动状态不变；零奖励撤退成功；伪装成胜利的重试仍不发放；撤退后怪物可生成不同新遭遇。 |

这些断言证明进程内状态机与权限逻辑，不证明 RPC 不可伪造、丢包重试、多 PIE World 隔离或真实战斗结算。

## 6. 实际构建与测试记录

### 已执行

串行构建命令（每次启动前都检查现有 `dotnet/cl/link/UnrealEditor/MSBuild` 进程；检测到他人构建时拒绝并发）：

```powershell
& 'Z:\Epic Games\UE_5.9\Engine\Build\BatchFiles\Build.bat' `
  UESpiritCodexEditor Win64 Development `
  '-Project=Z:\Unreal Projects\UESpiritCodex\UESpiritCodex.uproject' -WaitMutex
```

环境：本机 `Z:\Epic Games\UE_5.9`，MSVC `14.52.37032`，Windows SDK `10.0.26100.0`。工具链提示该 MSVC 新于 UE 首选版本，这不是本批测试失败原因。

1. 本批首次构建发现 `SCCoopService.cpp` 五处 `C4458`：`HostPlayerId` 参数遮蔽成员；已将参数改为 `AuthorityPlayerId`。
2. 随后的串行集成构建实际执行：
   - `Compile [x64] SCCoopService.cpp`
   - `Compile [x64] SCCoopServiceTests.cpp`
   两者均生成 `.obj`；对应 `.sarif` 的 `results` 均为空。
3. 完整目标仍失败于本工单外文件：
   - `Source/UESpiritCodex/Private/Data/Persistence/SCPersistenceCodec.cpp:24`
   - `Source/UESpiritCodex/Private/Data/Persistence/SCPersistenceCodec.cpp:70`
   - 错误 `C3861: TIsTriviallyCopyable` 标识符不可见。

### 尚未执行

- **完整 Editor 链接未成功，5 个自动化测试尚未运行，不能标记 PASS。**
- 未启动 PIE、未启动多个客户端、未做网络延迟/重连/重复包测试、未打 Development Game 包、未做 Android。
- 未执行 Godot 复跑来替代 UE 验证；源版结果只作上述行为证据。

### 集成解除外部编译阻塞后的复跑

```powershell
& 'Z:\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' `
  'Z:\Unreal Projects\UESpiritCodex\UESpiritCodex.uproject' `
  -unattended -nop4 -nullrhi `
  '-ExecCmds=Automation RunTests SC.Integration.Coop; Quit' `
  '-TestExit=Automation Test Queue Empty'
```

必须检查每个上述测试均出现成功记录且日志无未解释 Error；进程退出码 0 不能单独作为通过依据。

## 7. 集成步骤

1. **装配与生命周期：** 由集成负责人在 listen server 的每个 `UWorld` 装配器中创建独立 `FSCCoopService`，传入稳定 `WorldId/HostPlayerId`。禁止静态共享世界指针；客户端不创建权威副本。房主退出走世界销毁，不迁移主机。
2. **身份绑定：** RPC 只能从服务器已认证的 PlayerState/会话取得 `PlayerId`，不能让远程包自报另一个玩家 ID。稳定业务 ID 不使用 NetConnection 编号或 Actor 指针。
3. **薄 RPC 适配：** 只把 Join/Leave/Party/Request/Cancel/Reject/Confirm/Submit 这些具名意图转发给权威服务。所有 `Authority*` 方法仅在房主本地世界/战斗适配器调用，**绝不注册为客户端 RPC**。
4. **角色快照：** 从已验证的 Profile/出战编成生成稳定角色 ID 列表，再调用 `AuthoritySetActorOwnership`。不要让客户端直接提交任意所有权列表。
5. **怪物适配：** 世界怪物以稳定实例 ID 注册，并通过房主入口更新可用性。确认成功后，用冻结的 `FSCCoopEncounter` 构建真实敌方/友方战斗载荷；不要因后续阵容移动把 D 或新成员塞进已冻结战斗。
6. **确认与准备：** 待确认 UI 从只读副本取 `RequestId`。确认前不扣预备资源；只有首次成功确认才启动战斗装配。重复结果只恢复 UI，不重复加载或扣费。
7. **回合指令：** 战斗执行器在行动者变化时调用 `AuthoritySetCurrentActor`。网络适配器把技能/目标等强类型载荷与本次已鉴权回执绑定，仅执行 `bIsDuplicate=false` 的 `CommandSequence`；本服务不代替技能、目标、BUFF 或伤害规则。
8. **结算与存档：** 战斗执行器计算结果和奖励后由房主调用 `AuthoritySettleEncounter`。当前余额与去重记录只在内存，**不能视为持久化提交**。存档负责人必须把 `EncounterId` 去重记录、房主账本及世界变化纳入同一原生 UE 事务；写盘失败不得伪报奖励已保存，重启后的幂等需由持久记录恢复。
9. **网络验收：** 后续至少做 A/B/C/D 多进程 PIE、B 确认包重复、C 取消与 B 确认竞态、确认前移动阵容、断线离队、迟到指令和结算重试；对照进程内测试，但另行记录网络证据。

## 8. 未决项与风险

- 完整构建受 Persistence 外部错误阻断；需该文件所有者修复后重跑第 6 节。
- 当前只有单个小队模型，符合本批四人合作样本；多小队不是已实现能力。
- 请求与战斗 ID 是服务内单调序号，只在当前世界进程内唯一；跨存档恢复时需要持久化序号或改用持久 GUID 策略。
- 请求超时由外部权威时间驱动；集成不调用 `AuthorityAdvanceTime` 就不会自动超时。
- 当前指令接口负责鉴权与去重，不保存技能目标载荷，也不执行战斗。适配器必须保证同一 RPC 的载荷与回执不可拆分、不可替换。
- 当前奖励是内存账本，不含 Profile 经验分配、金币长期经济、原子存档、重启恢复或写失败回滚。
- 队长离队自动后继是本批明确策略；断线但暂不离队、队长长期不响应的踢出/转移产品规则未定。
- 未接入 GAS、UMG、CommonUI、怪物 Actor 或战斗 BUFF；没有通过类型名存在来声称这些系统已就绪。
