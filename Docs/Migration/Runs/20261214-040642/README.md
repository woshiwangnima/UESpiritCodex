# 复刻交接：批次 20261214-040642

源基线：Godot `987c87d5`。此表记录本批可证实的进度，不用生成的文件数衡量玩法复刻率。尚未达到“大部分内容可玩”。

| 工作项 | 已落地的位置（相对 Source/UESpiritCodex/Private） | 验收边界 |
|---|---|---|
| 时钟、锚点、怪物冷却 | `Domain/WorldTime`、`World/Rest`、`Tests/Rest` | 已补第 2 天 04:00 的合法初态；关卡交互、时钟 HUD 与磁盘事务仍需一次玩家端到端验收 |
| 自研回合战斗 | `Domain/TurnCombat`、`Tests/TurnCombat` | 有 BUFF、AV、伤害及护盾的规则和测试；伤害组合用例未过。不代表整场战斗或演出可玩 |
| 小队合作 | `Services/Coop`、`Tests/Coop` | 有房主/队长/角色控制及遭遇服务代码；不代表真实客户端间有复制或 RPC |
| UE 原生存档 | `Data/Persistence`、`Tests/Persistence` | 有清单、存储后端、编解码与休息适配器；集成套件未跑完，不承诺恢复成功 |
| 成长与定义 | `Data/Definitions`、`Domain/Progression`、`Tests/Progression` | 有经验曲线、账号、结算与测试；负等级累计曲线尚有失败 |
| 玩家表现 | `UI/ViewModels`、`UI/Widgets` | 时钟 MVVM 来自前批。没有本批可玩地图、移动端真机或四人验收证据 |

## 验证与失败留痕

日志位于 `Saved/MigrationRuns/20261214-040642/`。`Saved` 可能被清理，本页保留关键结果。

- `build-retest.log`：修改测试样本后 Win64 Development Editor 构建命令成功。
- `domain-automation.log`：初次通配过滤 `SC.` 同时命中引擎测试；锚点样本试图从 480 分钟倒拨至 240 导致断言。改用第 2 天同一时刻，保留原时间差比较。
- `SC.Domain.log`：43 项执行完成，41 项通过、2 项失败。失败路径：`SC.Domain.Experience.NegativeLevelsAndCumulativeCurves`、`SC.Domain.TurnCombat.Damage.InjectedCritBreakAndStatusModifiers`。进程返回 0 也不可视作全绿。
- `SC.Integration.log`：发现 14 项，执行中引擎断言，进程返回 3；14 是发现数，不是执行成功数。
- Agent 工单及交接：[锚点](world.md)、[战斗](combat.md)、[合作](coop.md)。并行运行因服务商 5 小时调用配额限流中断，存档与养成没有独立完工报告；源码存在不等于验收。没有安排自动续跑。

## 复跑与下批顺序

在 UE 工程根目录，用 UE 5.9 `Build.bat UESpiritCodexEditor Win64 Development -Project=<绝对uproject路径>` 构建，启动 `UnrealEditor-Cmd.exe <uproject> -NullRHI -unattended -nop4 -nosound -ExecCmds="Automation RunTests SC.Domain" -TestExit="Automation Test Queue Empty"`。将过滤器分别替换为上述两个完整失败名及 `SC.Integration`；比对发现数、完成数、失败行和队列清空标记。不得通过更换种子、跳过失败样本或降低期望来放行。

1. 逐项比对 Godot 经验曲线和暴击/破韧修饰器的输入、中间值及结果；查集成崩溃的首个用例与项目调用栈，独立复跑，再跑完整两组。
2. 把已实现服务接到可操作测试房：输入→锚点→暂存世界时间与冷却→发布存档→MVVM 更新→读档恢复；故障注入后 HUD 与磁盘保留旧值。
3. 将小队规则接至监听服务器与真实客户端，分别用房主/队长/队员/旁观者验证请求、确认、控制权和奖励唯一入账。
4. 按玩家行为覆盖房间移动、非生肖教学、遭遇、完整战斗、养成装备、背包跃迁和 UI。Win64 与 Android 分开验收；生肖延期，不导入真实 Godot 档。
