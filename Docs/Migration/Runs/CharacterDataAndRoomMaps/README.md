# 角色模板与序章房间交付

实际工程：`Z:/Unreal Projects/UESpiritCodex`。只读 Godot：`Z:/WSW/spirit-codex`，HEAD `987c87d5a0298ba64bef40f56f95c486b1f2f1ea`。隔离编译、资产生成、游戏探针与测试目录 `Z:/SCRoomMaps-ePlO2a`，没有关闭用户编辑器、使用真实存档或发布隔离工程 DLL；未编辑 UI、Slate、WBP 或相关测试。

## 角色：改源文件，再导入

源为 `data/data_assets/progression/character_templates.json`。`CH_0001` 熵痕、`CH_0002` 磐守是源标注的示例，`CH_0003` 岩鳞、`CH_0004` 砾砗磲是正式角色。`Content/SpiritCodex/Data/Definitions/Characters/Templates.json` 含四条完整源记录（含标题、属性、成长、技能引用、存在时的推荐配装等），按角色 ID 排序。20 条技能引用均核对归属及类型。`source_sha256` 记录八个输入文件的原始字节哈希；不要手改输出。未另建可独立修改的 DT。

`Tools/Migration/Definitions/import_characters.py` 拒绝重复键、重复记录 ID、重复角色内技能 ID、缺失技能/经验曲线/天赋/觉醒/武器/套装引用。`Source/UESpiritCodex/Private/Data/Definitions/SCCharacterTemplates.cpp` 首次使用时读一次 JSON，缓存进程内只读属性表。现有 `SCProgressionDefinitions.generated.cpp` 由 `Tools/Migration/Definitions/import_definitions.py` 生成，已不再编入第二份角色属性；`SCProgressionDefinitions.h` 提供访问入口。`Source/UESpiritCodex/Private/Domain/BattleSession/SCBattleSession.cpp` 的序章决斗从该表取岩鳞属性，百分数转换为比例；`Source/UESpiritCodex/UESpiritCodex.Build.cs` 声明 Json 依赖及 UFS staging。未实测打包。

从工程根执行（前两条不加 `--check` 可重新生成；相同时不重写）：

```text
py -3 Tools/Migration/Definitions/import_characters.py --source Z:/WSW/spirit-codex --check
py -3 Tools/Migration/Definitions/import_definitions.py --source Z:/WSW/spirit-codex --check
node Tools/Migration/Rooms/translate.mjs Z:/WSW/spirit-codex
```

均成功：4 角色；既有养成目录 8 曲线、11 装备样本、2 套装、7 突破阶段；序章转换表 5 房间、102 项。

## 房间：从宿主打开或单独编辑

宿主 `Content/SpiritCodex/World/Maps/L_Prologue.umap` 保存 AlwaysLoaded 子关卡链接。下表文件均位于 `Content/SpiritCodex/World/Maps/Rooms/`。源位置 `data/data_assets/exploration/rooms/{room_id}.json`；`index.json` 给出网格原点及格尺寸。子关卡变换为恒等，网格演员保留原全局位置，不把原点叠加两次。

|房间 ID|文件|全局原点 X|地形及边沿网格演员数|
|---|---|---:|---:|
|prologue_walk|L_prologue_walk.umap|-9600|4|
|quiet_lane|L_quiet_lane.umap|-7200|10|
|run_lane|L_run_lane.umap|-4800|22|
|crouch_lane|L_crouch_lane.umap|-2400|20|
|start_room|L_start_room.umap|0|22|

`Tools/Migration/Rooms/split_host.py` 是旧宿主的一次性拆分器，不是每次构建重写地图的工具。保留原地形位置、旋转、缩放、材质，删除宿主对应网格，子图网格设 NoCollision。共享背景、灯、出生点和瞭望标记仍在宿主。碰撞、检查点、拾取等逻辑布局仍由 `Source/UESpiritCodex/Private/World/Prologue/SCPrologueRoute.cpp` 与 `SCRoomTable.inl` 管理；改子图外观不会自动改逻辑碰撞。未改变存档 ID 或全球坐标约定。其余独立源房间 JSON（anchor_grove、grove_depths、grove_hollow、lamp_bank、slime_trial、tide_quay、training_ground、zodiac_lab）未创建子图。

旧宿主 SHA-256 `c2c6b1ac11218563f73d2e5f38cd2f41e00547b6628e909a537acd646930a77a`；发布前再次比对现场宿主及 Maps 下材质资产，确认 Rooms 不存在，再发布五图，最后替换宿主。发布宿主 SHA-256 `2460a3e26c5c3626e3b8f4e92061f089201af477764dc057a9f2a810759a8ead`。不要把隔离工程整体覆盖回来。

## 实测与界限

以下 `<UBT>` 为 `Z:/Epic Games/UE_5.9/Engine/Binaries/DotNET/UnrealBuildTool/UnrealBuildTool.exe`，`<Editor>` 为 `Z:/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe`，`<clone>` 为 `Z:/SCRoomMaps-ePlO2a/UESpiritCodex.uproject`。

```text
<UBT> UESpiritCodexEditor Win64 Development -Project=<clone> -NoHotReloadFromIDE
<Editor> <clone> -EnablePlugins=PythonScriptPlugin -run=pythonscript -script=Z:/SCRoomMaps-ePlO2a/split_host.py -nullrhi -unattended
<Editor> <clone> /Game/SpiritCodex/World/Maps/L_Prologue -game -nullrhi -nosound -unattended -ExecCmds="stat levels,getall StaticMeshActor Name,bugitgo -7080 0 -652 0 0 0,getall SCExplorationCharacter Location,quit" -stdout -FullStdOutLogOutput
<Editor> <clone> -nullrhi -nosound -unattended -ExecCmds="Automation RunTests SpiritCodex.BattleSession.Duel+SC.Integration.Prologue.SourceRoute" -TestExit="Automation Test Queue Empty" -stdout -FullStdOutLogOutput
```

隔离 `build3.log` 编译成功，`tests.log` 两项 Success。`game.log`：宿主以 SCAdventureMode 开始游戏；枚举到 `L_prologue_walk:PersistentLevel` 下 4 个 StaticMeshActor、`L_quiet_lane:PersistentLevel` 下 10 个。控制台记录 BugItGo 到相邻 quiet_lane 内 X=-7080、Z=-652；不是实走穿越，未取得移动后玩家坐标回读。AlwaysLoaded 在抵达之前就加载，不是按门卸载。NullRHI 不验收画面；未测联网客户端同步、cook、手机真机、旧存档读回。共享工程未热重载新代码。

在实际目标工程执行 `<UBT> -ProjectFiles -Project="Z:/Unreal Projects/UESpiritCodex/UESpiritCodex.uproject" -Game -Engine -2026`，退出码 **0**；随后 `py -3 Tools/Engineering/check_projects.py` 退出码 **0**（两种格式主工程各 60 项，Automation 各 55 项，135 个源码项及两个模块 include 根）。
