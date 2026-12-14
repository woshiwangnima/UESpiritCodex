# UESpiritCodex 工程规范 v1

适用于目标工程的新代码与新资产。本文规定设计和落位，不表示插件已启用或功能已经实现。沿用 `UESpiritCodex` 运行时模块；在形成独立构建、编辑器或分发需求之前不拆插件。迁移计划描述工单顺序，本文决定实现边界和实际路径。

## 1. 两种角色模型，一个状态只有一个写入方

| 场景 | 权威状态 | 驱动方式 | 不应承担的职责 |
|---|---|---|---|
| 大世界玩家 | Gameplay Ability System（GAS）的 ASC、AttributeSet、活动 GameplayEffect | 输入请求激活 Ability；Ability 校验标签、费用与冷却；Effect 修改实时属性，Cue 只做表现 | 不在 Character、Widget 或动画里维护另一份实时属性与冷却；世界时间、存档事务不归 GAS |
| 回合制参战单位（含玩家、敌人、替补） | 普通 C++ 的战斗状态与自研 BUFF 容器 | 战斗执行器显式推进阶段、应用命令并生成结算事件 | 不用 ASC、GameplayEffect、Actor Tick、Timer 或动画结束回调计算回合数与伤害 |
| 长期角色记录 | 存档服务持有的带版本业务数据 | 在明确的事务边界提交 | 不持久化 Actor 指针、ASC handle、Widget 或资产显示名 |

**大世界 GAS。** 大世界玩家必须经 `IAbilitySystemInterface` 暴露唯一 ASC。默认由项目 PlayerState 持有 ASC 和 AttributeSet；当前 Character 是 Avatar。占有或复制 PlayerState 后建立 Owner/Avatar 关联，换 Pawn 时解除旧输入与订阅、重新初始化关联；初始能力按授予记录去重，不因重生重复发放。Enhanced Input → 输入标签 → 尝试激活 Ability；受控属性通过 GE/ASC 接口修改。`World.Ability.*`、`World.State.*`、`World.Event.*` 分开登记。若启用联机，授予、最终结算与持久化由权威端负责；UI 不把预测结果当存档事实。

**回合 BUFF。** 定义只读（稳定 `BuffId`、触发阶段、叠层键/上限、刷新或替换策略、驱散与退场策略）；实例记录实例 ID、来源/目标单位 ID、层数、剩余次数或回合及施加序号。显式区分永久和有限持续时间。执行器在源规则指定的阶段消费队列；先取本阶段待处理项，再按规则优先级及稳定次序结算，处理期间新增/移除经队列生效，禁止依赖 `TMap` 遍历顺序。持续时间在哪个阶段扣减、同阶段新效果能否触发、替补是否扣回合，都要用旧工程 `src/domain/combat/buff_rules.gd`、`reserve_buff_rules.gd` 与对应样本确定，不凭引擎默认值推断。随机源显式注入；结算产出结构化事件供 UI/动画消费。测试至少覆盖重复施加、叠层上限、最后一回合、驱散、替补转场与固定输入重放。

**进出战斗。** 由一个战斗会话服务执行转换，不让 GAS 和 BUFF 相互订阅写入。入场时按映射白名单把稳定角色 ID 和允许继承的字段复制到战斗快照，记录会话 ID，并屏蔽该角色的大世界玩法输入。每项可跨界效果必须声明导入字段、单位、世界侧继续/暂停/清除策略、离场写回规则；未声明的不转换。不能把“剩余秒数”直接当成“剩余回合”。战斗期间战斗模型独占战斗数值；结算先生成差量、校验，再按会话 ID 至多提交一次，由世界适配器通过 GAS 接口应用允许的变化。取消或提交失败不得留下部分写回；成功恢复世界控制，失败保留可重试状态。验收要有返回世界、取消、重复结算三组样本。

## 2. UI：采用引擎组件，项目自管展示模型

| 选用 | 唯一职责 |
|---|---|
| UMG / Widget Blueprint | 布局、皮肤、动画与展示组件；普通 HUD 控件无需全部继承 CommonUI |
| CommonUI + CommonInput | 每个本地玩家一个根布局；页面/弹窗用 Activatable Widget 栈组织，归口处理返回、焦点恢复、输入设备提示；Enhanced Input 处理玩法输入，不重复消费同一返回动作 |
| 项目 C++ ViewModel | 从服务查询或已提交事件构建只读展示快照；公开语义化命令与变更通知。Widget 不需要知道数据来自 ASC、战斗执行器还是存档 |

选择混用而不是采购整套菜单插件：常见的手柄焦点与导航交给 CommonUI，项目特有的回合预览、语言和数值格式留在展示层。首段世界时钟使用引擎 ModelViewViewModel 插件，以项目 `UMVVMViewModelBase` 子类和 FieldNotify 驱动 UMG；不引入第三方 UI 框架，也不在同一界面并存两套绑定来源。其他页面沿用项目 C++ ViewModel 的单一数据流，新增绑定框架仍须单独评审。Slate 只用于有性能数据或 UMG 无法实现的专用控件。

- 根布局层次为 HUD、Screen、Modal、Toast。HUD 默认不抢焦点，Modal 独占交互并归还焦点，Toast 不拦点击。页面只向导航服务请求打开/关闭，不各自 `AddToViewport`。世界输入是否暂停由活动层策略决定。
- 数据流示例：休息按钮 → VM 发命令 → 世界服务尝试存档 → 提交后发时间变更 → VM 更新 HUD；失败只展示错误。禁止 Widget Tick 轮询、蓝图属性绑定逐帧查询、直接写 ASC/BUFF 或读取磁盘。激活时订阅并取首帧快照，停用时解绑，重开不重复响应。
- 共用按钮、弹窗、列表项先查组件库；稀有度颜色、字体、间距、设备提示统一由样式或数据定义提供。用户可见文字用 `FText`/String Table，名称 ID 不用作显示文本。背景层不截获输入，长列表优先虚拟化。验收鼠标、键盘与手柄的打开/返回/焦点恢复，以及长中文文本、不同分辨率和安全区。若发布移动端，再验触控。
- 接入门槛：集成负责人在独立变更中核实本地 UE 5.9 的 GameplayAbilities、GameplayTags、GameplayTasks、Enhanced Input、CommonUI/CommonInput、UMG 依赖、CommonUI 视口及输入路由配置；用测试页面验证弹窗期间玩法输入不会穿透，并构建 Development 包。未验证不得声称插件就绪。

## 3. 源码目录与文件名

以下均相对 `Source/UESpiritCodex/`。工作区按[源码目录](Standards/Source-Layout.md)清单预建空目录，不提交占位文件；代码细则见[C++ 风格](Standards/Cpp-Style.md)。保留现有模块入口和 `.Build.cs`；类型默认放 `Private`，只把确实需要跨模块使用的接口放 `Public`。

```text
Public/Contracts/             跨模块命令、只读快照、结果与接口
Private/Contracts/            契约实现与模块内契约
Private/World/GAS/            ASC 接入、Attributes、Abilities、Effects
Private/World/Interaction/    世界交互与输入适配
Private/Domain/TurnCombat/    战斗状态、阶段执行器、Buffs/；不依赖 World 或 GAS
Private/Services/             世界事务、战斗会话、存档编排
Private/Data/                 定义解析、映射、存储适配器
Private/UI/{Navigation,ViewModels,Widgets}/
Private/Tests/{World,TurnCombat,UI,Parity}/
```

旧迁移计划里的 `模块/Domain/`、`模块/Services/` 等是逻辑分区，工单按本表落到 `Private/...`；`Contracts` 依可见性选择路径。UI → 展示模型 → 命令/查询接口；服务编排 Domain 和适配器。Domain 可使用 UE Core 值类型，但不引用 UObject 世界对象、GAS、UMG 或磁盘接口。Runtime 不依赖 UnrealEd；确需编辑器工具时单设 Editor 模块。

- 项目自有主类型和文件使用 `SC` 项目标识 + PascalCase；文件名去除 UE 类型前缀：`USCWorldAttributeSet` → `SCWorldAttributeSet.h/.cpp`，`FSCBuffInstance` → `SCBuffInstance.h`，`ASCBattlePresenter` → `SCBattlePresenter.h/.cpp`。一个公开主类型一对文件，小型私有辅助类型可同文件。测试文件 `<主题>Tests.cpp`，例 `SCBuffStackingTests.cpp`。不得创建 `Utils2`、`NewManager`、`Final` 等无职责名称。
- 遵循 UE C++ 约定：`U/A/F/E/I/T` 按类型，布尔字段用 `bIsActive` 等 `b` 前缀；接口按 `UINTERFACE` 包装类型和 `I` 接口配对。函数用动词，委托用过去式描述已发生事件，命令与通知分开。`.generated.h` 是该头最后一个 include；`.cpp` 先包含配对头，按需 include，头文件尽量前置声明。缩进与花括号遵 UE 项目风格。
- 受 GC 管理的强成员引用用 `UPROPERTY` + `TObjectPtr`，可失效观察者用 `TWeakObjectPtr`，可延后加载资产用软引用；不得把裸指针当所有权。只暴露蓝图必需接口，设计参数优先 `EditDefaultsOnly`，业务状态不开放任意写入。蓝图负责装配与表现，不承担确定性规则。
- 预计可能失败的操作返回具名结果和原因，`check` 不用于处理坏存档等可恢复错误；日志按子系统分类，带会话或业务 ID。IO、时钟、随机源可替换，避免每帧分配和同步加载。改规则附自动化断言，修改公共接口同时更新调用方和样本。

## 4. 内容目录与资产文件名

自有运行时资产统一从 `Content/SpiritCodex/`（包路径 `/Game/SpiritCodex/`）开始。先按业务所有者，再按类型细分。完整工作区清单见[内容目录](Standards/Content-Layout.md)，类型前缀与导入规则见[资产命名](Standards/Asset-Naming.md)：

```text
World/{Characters,Abilities,Effects,Interactions,Maps}/
TurnCombat/{Units,Buffs,Presentation}/
UI/{Core,Style,World,TurnCombat}/
Data/{Definitions,Tables,Localization}/
Shared/{Art,Audio,VFX,Input}/
Tests/{Maps,Fixtures}/
```

只被一个域使用的资源留在该域；有两个实际消费者再移入 `Shared`。回合 BUFF 定义属 `TurnCombat/Buffs`，不是 GAS Effect；`Data/` 放跨系统定义，不复制业务域的权威数据。迁移期以已选定的源 JSON 为输入，生成资产不手改；若转为 UE 原生编辑，须明确交接唯一数据源。供应商包保留独立原路径/插件挂载点及许可，禁止重命名破坏升级。个人试验放 `Content/Developers/<User>/`，正式资产不得引用；测试目录和开发目录不进入发行 Cook 清单。

规则：`<类型前缀>_<PascalCase语义名>[_变体或用途]`。使用 ASCII 字母、数字与下划线，不用空格、中文、版本号或 `Copy`；稳定业务 ID 独立于资产名。例：

| 类型 | 前缀与样例 |
|---|---|
| Actor 蓝图、Widget 蓝图、地图 | `BP_WorldAnchor`、`WBP_TurnBuffRow`、`L_AnchorRestTest` |
| GAS 能力、效果、Cue 蓝图 | `GA_WorldInteract`、`GE_WorldSprintCost`、`GCN_WorldSprint` |
| Data Asset、Data Table、输入 | `DA_BuffPoison`、`DT_ElementDefinitions`、`IA_Interact`、`IMC_World` |
| 网格、动画、Niagara | `SM_WorldAnchor`、`SK_Player`、`ABP_Player`、`NS_AnchorPulse` |
| 纹理、材质、音频 | `T_Anchor_BaseColor`、`M_Anchor`、`MI_Anchor_Active`、`SW_AnchorActivate` |

稳定包路径示例：`/Game/SpiritCodex/TurnCombat/Buffs/DA_BuffPoison`。资产移动或重命名必须在编辑器操作，检查引用与软路径、修复 Redirectors，再打开依赖地图验证。不要在文件系统直接改 `.uasset/.umap` 名字；不要提交 `Saved/`、`Intermediate/`、`DerivedDataCache/` 或机器生成缓存。

## 5. 多 Agent 的合并门槛

工单注明唯一负责人、可写路径和验收样本。共享 Contracts、`.Build.cs`、`.uproject`、Config、输入映射、Gameplay Tag 字典与公共地图由集成负责人串行变更；MCP 共享编辑器同一时刻一个写入者，二进制资产不文本合并。新插件须记录用途、来源/许可、5.9 兼容验证、打包结果和退出方案。

合并前检查：① 源路径、资产前缀和依赖方向符合本文；② GAS 与回合 BUFF 没有双写；③ 变更对应的自动化测试或 PIE 操作有结果；④ 新内容可加载且发行包不依赖开发目录；⑤ 对照旧版发现行为差异时记录输入、两端结果和责任人。只改文档则验证入口和相对链接，不需要启动编辑器。改变以上决策应先更新本文并由集成负责人确认，再派发实现工单。

共享枚举按业务归属放在 `Private/Enums/<Domain>/`；只将公共契约放在 `Public/Enums/<Domain>/`，局部枚举随实现。新增或移动源码后执行[工程文件同步与校验](Source-Content-Audit.md#on-demand-project-sync)。
