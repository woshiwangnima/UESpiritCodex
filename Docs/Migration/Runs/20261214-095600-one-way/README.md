# 大世界单向平台验证 · 2026-12-14 09:56

范围：五房间报告中的原生平台。未改地图、存档、UI、回合战斗或操作共享编辑器。

## 行为比对

Godot `one_way_platform_smoke.gd` 从下方以 780 起跳，脚越过顶面后下落着地；`one_way_platform_probe.gd` 从脚底附近向下查 4，要求朝上法线；形状单向余量 2。`player_motion.gd` 使用当帧跳跃按下、持续下蹲、蹲姿、在地面及脚下单向面，优先于普通跳跃并消费缓冲。`player_controller.gd` 及 `player_movement.json` 给出 0.2 秒临时掩码；下落靠重力，不传送或施加跳跃冲量。实心面不是穿透入口。

UE `World/Platforms/SCPlatformMovement.{h,cpp}` 用角色移动组件的可行走地面、距地 ≤4、上法线及接口返回的实际碰撞盒判定；脚底相对顶面使用 2 单位余量。角色本次移动临时忽略指定平台，调用结束移除自己添加的条目。主动下落只对脚下平台计时，不像 Godot 关闭整层；保留水平速度，切换 Falling，传送通知清除计时。`SCPlatform.cpp` 仅在崩塌隐藏时全局关闭平台阻挡，原崩塌时钟及传送带计算不变。

`World/ExplorationPlayer/SCExplorationPlayer.{h,cpp}` 的键盘/手柄跳跃边沿在现有跳跃缓冲前检查下蹲意图；服务端 RPC 不接收演员或坐标，按权威解锁、下蹲请求和实际地面复核。非穿透分支保持 UE 原 GAS 跳跃及 CanJump 条件，不宣称所有蹲姿下都能在实心地面起跳。

## 实测

- 隔离目录 `Z:/SCOneWay-20261214-0947`，复制 Source、Config、Content、uproject。UBT `UESpiritCodexEditor Win64 Development -NoHotReloadFromIDE` 成功；测试更新后遇到并发 UBT 互斥，使用 `-WaitMutex` 重建成功（`rebuild.log`）。
- `UnrealEditor-Cmd.exe <副本工程> /Game/SpiritCodex/World/Maps/L_Prologue -game -nullrhi -nosound -unattended -ExecCmds="Automation RunTests SC.Platforms.RealRooms" -TestExit="Automation Test Queue Empty"`。`test.log` 01:56:00.562 有 `Test Started`，01:56:00.578 有 `Test Completed. Result={Success} ... Path={SC.Platforms.RealRooms}`。
- `Private/Tests/Platforms/SCPlatformRoomTest.cpp` 检查 39 个目录项，并在 `start_room/platforms_1` 推进两个探索角色的实际移动组件。断言从下方上穿、准确落顶、未蹲拒绝、下蹲主动穿透、空中拒绝再次穿透、另一角色全程保持同一地面、无残留忽略项及重新落顶。
- 主目录官方 UBT `-ProjectFiles -Game -Engine -2026` 退出 0；`py -3 Tools/Engineering/check_projects.py` 退出 0，检查到 150 个源码项。日志 `main-projects.log`、`main-check.log` 在上述隔离目录。

限制：同进程两个本地角色，非两个网络客户端；未模拟硬件输入或验证网络预测/校正。未单独实测实心面蹲跳、崩塌重置、帧率边界、正式重生流程或打包版。
