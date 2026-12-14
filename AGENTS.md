# UESpiritCodex：Agent 工作入口

本文件适用于整个 UE 工程。**首读顺序**：① [文档总览](Docs/README.md) 定位资料；② [项目架构总纲与专题索引](Docs/Engineering/Architecture.md)，确认生命周期、状态所有者与专题阅读顺序；③ 领取工单前读 [UE 工程规范](Docs/Engineering/Project-Standards.md)，并行开发、构建与验收再读 [交付与协作工作流](Docs/Engineering/Delivery.md)。

四份实施规范：[内容目录](Docs/Engineering/Standards/Content-Layout.md)、[资产命名](Docs/Engineering/Standards/Asset-Naming.md)、[源码目录](Docs/Engineering/Standards/Source-Layout.md)、[C++ 风格](Docs/Engineering/Standards/Cpp-Style.md)。

查旧版实测请用 [源工程基线](Docs/Engineering/Source-Baseline.md)；涉及 Godot 迁移时再读 [UE 5.9 迁移方案](Docs/Migration/UE59-Migration-Plan.md)。工程规范决定架构、目录、命名、资产归属与合并门槛；迁移方案决定批次、负责人和验收样本。旧版代码与测试用于核对玩法行为，不沿用其引擎 API 或目录命名。

- 大世界玩家使用 GAS；回合角色使用自研 BUFF。跨场景只交接契约列出的字段，一项状态同时只能有一个写入方。
- UI 使用 UMG、引擎 ModelViewViewModel、CommonUI/CommonInput 与项目 C++ ViewModel；Widget 只负责展示和发送意图。新增第三方 UI 框架或改变结算所有权须先修订规范。
- 开工时声明可写路径；每个文件同一时刻仅允许一个写入者，共享 MCP 编辑器会话同一时刻仅允许一个 Agent 写入。涉及共享契约、模块依赖、标签字典、地图、插件配置或 MCP 编辑器操作，先向集成负责人排队。同一个资产不允许两个 Agent 并发写入。
- 工程变更后须在实际目标工程目录使用官方 UnrealBuildTool `-ProjectFiles -Game -Engine -2026` 刷新工程文件，再从同一目录运行 `py -3 Tools/Engineering/check_projects.py`，交付时记录两个退出码。
- 交付时列出改动路径、实际验证结果和未验证项。规范与实际玩法冲突时记录源样本并请求裁决，不在移植时静默改规则。

## C++ 日志规范

适用于运行时、编辑器工具及自动化测试。以 [EOAT-5.5 · Core/Logging](https://github.com/woshiwangnima/EOAT-5.5/tree/main/Source/EOAT/Public/Core/Logging) 的 `LogCategoryDefine.h` 为参考：集中声明类别，通过一个宏统一输出调用位置。项目保留自己的 `LogSC…` 类别名，将参考宏 `LW_LOG` 对应为 `SC_LOG`，不引入 LostWall 的业务类别。

- **类别集中管理。** 按子系统复用类别，不按类或工单新建。新增共享类别在 `Source/UESpiritCodex/Public/Core/Logging/LogCategoryDefine.h` 用 `DECLARE_LOG_CATEGORY_EXTERN(LogSCGM, Log, All);` 声明，在对应的 `Private/Core/Logging/LogCategoryDefine.cpp` 用 `DEFINE_LOG_CATEGORY(LogSCGM);` 定义一次；跨模块使用时在声明前加 `UESPIRITCODEX_API`。已有静态类别在需要共享时迁入，并移除旧静态定义，不另建同义类别。不得新增 `LogTemp`，迁移时保留测试脚本依赖的事件名。
- **统一输出前缀。** `SC_LOG(Category, Level, Format, ...)` 在调用点展开为 `UE_LOG`。前缀格式为 `TEXT("\t[Time:%-24.24s] [Func:%-80.80s] [Line:%-5d] ")`，三个参数依次取 `*FDateTime::Now().ToString(TEXT("%Y-%m-%d %H:%M:%S.%s"))`、`UTF8_TO_TCHAR(__FUNCTION__)` 和 `__LINE__`。`Format` 紧接前缀，是 `TEXT("…")` 格式字面量；其余参数按序转发，也允许无附加参数。不要在业务消息中重复拼接时间或调用位置。使用前包含 `Core/Logging/LogCategoryDefine.h`，无需在调用文件重复声明类别。
- **按后果选级别。** `Verbose` / `VeryVerbose` 用于调试细节；`Log` 用于正常状态变化；`Display` 仅用于默认控制台应看见的关键里程碑。出现可恢复异常或启用降级方案用 `Warning`，操作因故障无法完成用 `Error`，只有进程不能安全继续才用 `Fatal`。访客被拒、余额不足等预期业务分支返回具名结果，不因返回失败就报 `Error`。
- **让一次操作可追踪。** 业务调用使用 `SC_LOG` 写稳定事件名和可检索的 `key=value` 字段。存档、GM、联机事务记录适用的槽位、命令、事务或会话 ID，失败记录阶段与原因；由掌握结果的层记录一次，持久化发布成功后才记成功。示例：`SC_LOG(LogSCCoop, Verbose, TEXT("EncounterConfirmed request=%s party=%s"), *RequestId, *PartyId);`。日志不能代替返回值、事务回执或自动化断言。
- **控制开销和暴露范围。** 不在 Tick 或网络包循环中逐次输出常规日志；改记状态变化、采样或汇总。仅为诊断而构造昂贵数据前，先用 `UE_LOG_ACTIVE` 判断级别；日志参数不得带业务副作用。不打印令牌、原始账号标识、完整存档或请求载荷。排障时按类别临时调级，例如控制台 `Log LogSCCoop Verbose`，结束后用 `Log LogSCCoop Log` 恢复默认级别。
