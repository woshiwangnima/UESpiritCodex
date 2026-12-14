# 移动、战斗与语言切换交接（未验收）

本轮仅检查标题页源码和旧交接；未改玩法源码、真实存档或已打开的编辑器。本文件是本轮唯一改动。

## 标题页

`Source/UESpiritCodex/Private/UI/Gameplay/SCTitleScreen.cpp` 中，`NativeOnActivated` 将语言按钮加入 NewButton 所在的纵向容器，并绑定 `OnClicked`。`ToggleLanguage` 调用 `SCInterfaceLanguage::Toggle()` 后执行 `Refresh()`；后者从已有 Model 快照和控件列表取标题及按钮文字。静态绑定不能证明鼠标命中，也不能证明可见文字刷新。

历史证据：[中文标题](../LocalizedUI/title-zh.png)、[中文背包](../LocalizedUI/inventory-zh.png)、[上次构建范围与限制](../LocalizedUI/README.md)。这些不是本轮截图。上次没有取得英文画面，本轮也没有验证完整重启后的语言状态。

下一次应在新隔离副本中使用独立用户目录：无配置首次启动，截中文标题；实际鼠标点击语言按钮，截同一页的英文标题与操作；完全退出进程，使用相同隔离用户目录重新启动，再截图；点击切回中文。记录进程、命令、点击位置及截图路径，不能仅以 ini 值代替画面。

## 移动与战斗

本轮未添加非生肖移动机制或战斗机制，未核对对应 Godot 行为，未运行自动化或玩家输入测试。仍需分别记录 Godot 文件和触发条件、UE 玩家输入入口、可观察结果及边界测试。

## 构建

本轮未构建最新源码，无新日志、测试结果或运行截图；不得沿用上次构建结果作为本轮通过依据。

## 后续实装：序章落地预输入与瞭望点放弃行动

- 移动来源：Godot 的 data/data_assets/exploration/player_movement.json 与 src/domain/exploration/player_motion.gd。普通跳以按下沿写入 0.12 秒，松开不清空，倒计时必须大于零。UE 在 L_Prologue 实际玩家 ASCExplorationCharacter 的本地 Tick 检查空格或手柄底键；仅在跳跃解锁、行走或下落时保留请求，落地且 CanJump 后交给既有 GAS 能力，激活成功后消费。未移植 0.1 秒离地宽限、滑翔或多段跳。
- 战斗来源：Godot 的 src/domain/combat/battle_session.gd 中 submit 的 KIND_PASS 与 _end_turn；不同于 progression/skill_defs.json 中有目标、费用和收益的普攻/护盾技。ASCAdventureMode 把无目标的 Pass turn 加入实际 WBP_Battle 使用的命令列表；控件仍只提交意图，GameMode 固定提交我方角色，FSCBattleSession 验证行动者、无目标和未结束，再执行护盾计时与行动值消费，不造成伤害、不增能量或土点。未修改联机指令、存档、奖励或语言配置。
- 隔离验证：Z:/SCParity-cGRoQT 仅复制 Source、Config、Content 与 uproject；UE 5.9 Win64 Development Editor 构建成功（build.log）。独立 Profile、NullRHI，Automation RunTests SpiritCodex.PrologueParity：JumpWindow 和 LookoutPass 均成功（tests.log）。前者覆盖未按、按下、松开后 0.11 秒、超时、锁定及解锁不重放；后者覆盖本人无目标放弃、轮转、资源与 HP 不变，拒绝错误行动者、带目标及敌方冒用。测试文件：Private/Tests/BattleSession/SCPrologueParityTests.cpp。
- 证据边界：自动化直接调用输入窗口与决斗对象；未在渲染窗口实按空格、手柄或点击 WBP_Battle，也未跑网络同步。共享编辑器和玩家存档未使用。
