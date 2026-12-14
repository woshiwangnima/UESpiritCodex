# UESpiritCodex：Agent 工作入口

本文件适用于整个 UE 工程。**首读顺序**：① [文档总览](Docs/README.md) 定位资料；② [项目架构总纲与专题索引](Docs/Engineering/Architecture.md)，确认生命周期、状态所有者与专题阅读顺序；③ 领取工单前读 [UE 工程规范](Docs/Engineering/Project-Standards.md)，并行开发、构建与验收再读 [交付与协作工作流](Docs/Engineering/Delivery.md)。

四份实施规范：[内容目录](Docs/Engineering/Standards/Content-Layout.md)、[资产命名](Docs/Engineering/Standards/Asset-Naming.md)、[源码目录](Docs/Engineering/Standards/Source-Layout.md)、[C++ 风格](Docs/Engineering/Standards/Cpp-Style.md)。

查旧版实测请用 [源工程基线](Docs/Engineering/Source-Baseline.md)；涉及 Godot 迁移时再读 [UE 5.9 迁移方案](Docs/Migration/UE59-Migration-Plan.md)。工程规范决定架构、目录、命名、资产归属与合并门槛；迁移方案决定批次、负责人和验收样本。旧版代码与测试用于核对玩法行为，不沿用其引擎 API 或目录命名。

- 大世界玩家使用 GAS；回合角色使用自研 BUFF。跨场景只交接契约列出的字段，一项状态同时只能有一个写入方。
- UI 使用 UMG、引擎 ModelViewViewModel、CommonUI/CommonInput 与项目 C++ ViewModel；Widget 只负责展示和发送意图。新增第三方 UI 框架或改变结算所有权须先修订规范。
- 开工时声明可写路径；每个文件同一时刻仅允许一个写入者，共享 MCP 编辑器会话同一时刻仅允许一个 Agent 写入。涉及共享契约、模块依赖、标签字典、地图、插件配置或 MCP 编辑器操作，先向集成负责人排队。同一个资产不允许两个 Agent 并发写入。
- 工程变更后须在实际目标工程目录使用官方 UnrealBuildTool `-ProjectFiles -Game -Engine -2026` 刷新工程文件，再从同一目录运行 `py -3 Tools/Engineering/check_projects.py`，交付时记录两个退出码。
- 交付时列出改动路径、实际验证结果和未验证项。规范与实际玩法冲突时记录源样本并请求裁决，不在移植时静默改规则。
