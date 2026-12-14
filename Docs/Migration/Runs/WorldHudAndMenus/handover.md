# 非标题界面交接

已将四个可在 UMG Designer 中编辑的 Widget Blueprint 保存到共享工程 `Content/SpiritCodex/UI/Gameplay/`。未关闭或重载共享编辑器。运行时不再由 `SCGameplayView::RebuildWidget` 拼装页面。

## 构建与生成

在新建目录 `Z:/SCHud-QFS4KV` 仅复制 Source、Content、Config 和 uproject。使用 UE 5.9 构建 `UESpiritCodexEditor Win64 Development -NoHotReloadFromIDE -NoLiveCoding -WaitMutex`。首次编译因 UButton 没有 SetContentPadding 失败；改为设置 UButtonSlot 后构建成功（隔离目录 `build2.log`）。运行 `UnrealEditor-Cmd.exe Z:/SCHud-QFS4KV/UESpiritCodex.uproject -run=SCTitleAuthor -Gameplay -unattended -nullrhi -nosound -NoLiveCoding`，`author.log` 报告 0 错误、0 警告；四个生成包从隔离目录复制回共享工程。命令不会覆盖已有包；以后可直接在 Designer 修改资产。

## 实际运行

隔离工程以 `-game -windowed -ResX=960 -ResY=540` 显式启动 `/Game/SpiritCodex/World/Maps/L_Prologue`。标题页按 Enter 新开游戏，鼠标依次点击 Party、Back、Inventory。以下路径均相对 `/Game/SpiritCodex/UI/Gameplay/`；[挂载日志](mounts.log)记录了完整运行时类路径。

| 页面 | 生成类 | 验证 |
|---|---|---|
| 世界 HUD | `WBP_WorldHUD.WBP_WorldHUD_C` | 首次进入及从 Party 返回均挂载；[Shot ShowUI](world.png) |
| 队伍 | `WBP_Party.WBP_Party_C` | 新档空队伍，Back 返回成功；[Shot ShowUI](party.png) |
| 背包／跃迁 | `WBP_InventoryWarp.WBP_InventoryWarp_C` | 由世界页按钮进入；[Shot ShowUI](inventory.png) |
| 战斗 | `WBP_Battle.WBP_Battle_C` | 蓝图编译并保存；本次没有进入战斗，不计入运行时实测 |

## 改动与边界

- `Source/SCTitleEditor/Private/SCTitleAuthorCommandlet.cpp` 增加 `-Gameplay` 分支，标题生成路径保留。各包保存面板、滚动容器、标题、状态和固定按钮；战斗的取消按钮仅在选目标时显示。
- `Source/UESpiritCodex/Private/UI/Gameplay/SCGameplayView.{h,cpp}` 通过类型化 BindWidget 绑定静态控件，只动态刷新队员、物品、技能与目标等数据行。按钮仍经现有 VM 的版本、可用性和命令参数校验，未修改 VM 或存档逻辑。
- `Source/UESpiritCodex/Private/Game/Adventure/SCAdventureMode.cpp` 按页加载生成类，换页销毁旧视图，同页更新复用实例。世界时钟未注入 VM，仍隐藏。
- 非标题页使用 `AddToPlayerScreen`，尚未接入每个本地玩家的 CommonUI 激活栈；宿主仍取首个控制器。未验收分屏、手柄焦点恢复、触屏、烘焙包、实际抽取与装备确认、有成员时的换人、战斗选技/取消/选目标。本次未运行自动化套件。下一项运行验收应使用可触发战斗的进度，记录 Battle 类、技能及目标点击和返回世界后的截图。
