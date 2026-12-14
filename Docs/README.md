# 文档地图

先从[项目架构总纲](Engineering/Architecture.md)进入，领取工单前读[工程规范](Engineering/Project-Standards.md)，再按任务阅读专题。涉及 Godot 迁移时查源工程证据与迁移计划；规范描述 UE 目标约束，不代表功能已经实现。

| 定位 | 文档 | 何时阅读 |
|---|---|---|
| 权威规则 | [项目架构总纲与专题索引](Engineering/Architecture.md) | 开工首选；处理项目装配、生命周期、状态所有者、跨域接口或模块依赖时必读，并据此选择专题。 |
| 权威规则 | [UE 工程规范](Engineering/Project-Standards.md) | 领取工单前必读；确定 GAS 与自研 BUFF 边界、UI 技术路线、源码/资产路径、命名及合并门槛。 |
| 实施细则 | [内容目录](Engineering/Standards/Content-Layout.md)、[资产命名](Engineering/Standards/Asset-Naming.md)、[源码目录](Engineering/Standards/Source-Layout.md)、[C++ 风格](Engineering/Standards/Cpp-Style.md) | 新增资产、源码或重建工作区空目录时阅读。 |
| 权威规则 | [世界与战斗](Engineering/World-And-Battle.md) | 开发玩家、房间、遭遇、世界时间、交互、回合、BUFF 或跨界交接时阅读。 |
| 权威规则 | [数据与事务](Engineering/Data-And-Transactions.md) | 开发角色养成、装备、经济、数据导入、存读档或事务故障处理时阅读。 |
| 权威规则 | [表现与内容](Engineering/Presentation-And-Content.md) | 开发 UI、输入、导航、ViewModel、资源导入、表现绑定、Cook 或视觉验收时阅读。 |
| 权威规则 | [交付规约](Engineering/Delivery.md) | 拆分并行工单、变更共享契约、使用 MCP、构建、测试、性能验收或处理例外时阅读。 |
| 历史证据 | [源工程基线](Engineering/Source-Baseline.md) | 查找固定 Godot 提交的实现入口、实测结果、失败样本和未实现边界时阅读；不是 UE 测试或设备性能认证。 |
| 未来计划 | [UE 5.9 迁移方案](Migration/UE59-Migration-Plan.md) | 规划 Godot → UE 的批次、角色分工、里程碑、首段锚点休息样本和停止条件时阅读；不据此认定任务已完成。 |

| 当前进度 | [玩法复刻状态与验收证据](Migration/Replication-Status.md) | 区分已接入、仅规则测试和不可游玩的功能。 |

## 使用口径

- **权威规则**决定 UE 的实现边界与交付要求；实际目录和命名以工程规范为准。
- **历史证据**只用于核对旧版可观察行为，不沿用其引擎 API、目录命名，也不把设计或占位当作已实现功能。
- **未来计划**安排迁移顺序与验收样本，不覆盖权威规则，也不代表当前进度。
- 规范与源样本冲突时，记录输入、两端结果与证据并请求裁决；不得在移植中静默修改玩法。

- [Source and Content audit; on-demand project sync](Engineering/Source-Content-Audit.md)
