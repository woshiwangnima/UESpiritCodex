# 源码目录：可见性与所有权

工程有 `Source/UESpiritCodex.Target.cs`（Game）和 `Source/UESpiritCodexEditor.Target.cs`（Editor），两种目标不等于两个模块。UBT 读取模块根 `Source/UESpiritCodex/UESpiritCodex.Build.cs`；模块启动对在 `Private/UESpiritCodex.h/.cpp`。不直接改生成的 VS 工程。机制见 Epic [Unreal Engine Modules](https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-engine-modules)，以下分区为项目约定。

## 现有模块树（主要分支）

```text
Public/Enums/ExplorationPlayer/SCOrdinaryMove.h
Private/Enums/{BattleSession,Coop,Gameplay,Persistence,Progression,Rest,TurnCombat}
Private/Game/{Adventure,AnchorRoom}
Private/World/{ExplorationPlayer,Prologue,Rest}
Private/Domain/{BattleSession,PartyLoadout,Progression,TurnCombat,Warp,WorldTime}
Private/Data/{Definitions,Persistence}
Private/Services/Coop
Private/UI/{Gameplay,ViewModels,Widgets}
Private/Tests/{BattleSession,Coop,ExplorationPlayer,GameplayUI,PartyLoadout,Persistence,Progression,Prologue,Rest,TurnCombat,Warp,World}
```

## 本次创建清单

逐行相对 `Source/UESpiritCodex/`，可用 `mkdir -p` 重建各路径及父级。仅预留磁盘目录，不生成头文件或占位物；Git 干净检出不保留空目录。

```text
Public/Contracts
Private/Contracts
Private/World/GAS/Attributes
Private/World/GAS/Abilities
Private/World/GAS/Effects
Private/World/Interaction
Private/Domain/TurnCombat/Buffs
Private/UI/Navigation
Private/Tests/UI
Private/Tests/Parity
```

- 默认将 `.h`、`.cpp` 及内部 `.inl` 放所属 Private 分区。蓝图可见不是公开 C++ API 的理由。仅跨模块调用所需的最小契约放 Public，非内联导出符号按需加 `UESPIRITCODEX_API`；公共头不得包含 Private。Core/CoreUObject 是现有公开依赖，Engine、输入、GAS 和 UI 留在私有依赖。新增依赖按头文件实际暴露面评审。
- 模块内共享枚举沿用 `Private/Enums/<所属功能>/`，不是按 UENUM 与否分桶；公开契约才进 `Public/Enums/<所属功能>/`。仅后端使用的 IO 操作枚举随私有后端，函数局部枚举就近定义，不另造全局 Enums。保留既有反射值及序列化兼容性。
- Game 装配对象；World 接 Actor、输入和 ASC；UI 从接口读快照、发意图；Services 调用 Domain 并协调 Data 适配器。Domain 只接收值与显式依赖，不反向 include UI、World 或存储类型。已有 Warp 依赖例外见[源码审计与同步流程](../Source-Content-Audit.md)，不要以例外为模板，也不要借目录工单搬迁既有实现。
- 自动化测试放 Private/Tests 下对应业务，沿用 GameplayUI 等现有套件；Parity 放固定输入的跨版本对照。测试地图与源码分开，见[内容目录](Content-Layout.md)。新增源码后按审计流程运行 UBT 工程同步及校验；空目录不会给 UBT 增加编译单元。
- **条件路径，本次不建**：需要原生 shader 时，`.usf` 入口与 `.ush` include 放工程根 `Shaders/`，由评审确定虚拟路径（如 `/SpiritCodex`）与实际目录映射，必要时在足够早的模块启动阶段注册 `AddShaderSourceDirectoryMapping`；先核实引擎版本、加载阶段、渲染模块依赖和目标平台编译/Cook。它不是 `/Game` 包路径。
- 只有出现独立构建/分发边界、可测的依赖成本或必需 UnrealEd 的导入工具时才提拆分方案，列出无环依赖、目标、维护者与构建验证。编辑器专用工具届时进 Editor 模块，不给 Runtime 加 UnrealEd；当前不建模块、不改 Target 或描述符。
