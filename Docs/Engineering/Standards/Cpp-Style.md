# C++ 编写与评审

基础约定见 Epic [Coding Standard](https://dev.epicgames.com/documentation/en-us/unreal-engine/epic-cplusplus-coding-standard-for-unreal-engine)、[IWYU](https://dev.epicgames.com/documentation/en-us/unreal-engine/include-what-you-use-iwyu-for-unreal-engine-programming) 和 [Object Pointers](https://dev.epicgames.com/documentation/en-us/unreal-engine/object-pointers-in-unreal-engine)。`SC` 标识、目录及玩法边界是本项目选择。以下片段说明接口形状，不代表已新增类型。

## 换行与缩进

- 每层作用域用一个 Tab 缩进，编辑器按 4 列显示；不要用空格模拟缩进。类型、函数和控制语句的花括号各自独占一行，与所属声明或语句同级；即使分支只有一条语句也保留花括号。
- `public:`、`protected:`、`private:` 与类的左花括号同级，成员比访问标签深一级。`UCLASS`、`USTRUCT`、`UENUM`、`UFUNCTION`、`UPROPERTY` 等声明宏独占一行，与下一行被标注的声明同级。
- 参数列表需要换行时，在左括号后换行，每行一个参数，比调用或声明的起始行多一个 Tab；右括号跟在最后一个参数后。不用空格把续行对齐到左括号所在列。

## 名称与编译边界

主类型用 PascalCase：Actor `ASCWorldAnchor`、UObject `USCRestService`、值 `FSCBuffInstance`、枚举 `ESCRestResult`、模板 `TSCQueue`；布尔量 `bIsActive`，查询 `IsActive()`，命令 `TryRest()`，通知 `OnRestCommitted`。源文件去除 UE 类型前缀，如 `SCRestService.cpp`。使用 `override`、`const` 查询及引用传较大的只读值。输出参数用 `OutSnapshot`，不要用多个布尔输出表达互斥结果。

头能独立编译：基类、按值成员及需要完整类型的内联实现直接 include 定义；只声明指针时优先前置声明。反射头最后 include 自己的 `.generated.h`；cpp 首先 include 配对头，不依赖 Unity Build 或 PCH 偶然带入的声明。公开面按[源码目录](Source-Layout.md)控制。

```cpp
// SCRestQuery.h：U 类型供反射，I 类型定义原生调用契约。
#pragma once
#include "UObject/Interface.h"
#include "SCRestQuery.generated.h"

UINTERFACE(MinimalAPI)
class USCRestQuery : public UInterface
{
	GENERATED_BODY()
};

class ISCRestQuery
{
	GENERATED_BODY()

public:
	virtual bool CanRest() const = 0;
};
```

`USTRUCT`/`UCLASS` 使用 `GENERATED_BODY()`；蓝图确实消费时才加 `BlueprintType` 或 `BlueprintCallable`。定义参数优先 `EditDefaultsOnly`；运行时状态提供只读查询。

## 枚举与中文提示

反射枚举在 `UENUM` 的 `meta` 中用中文 `ToolTip` 说明类型表达什么；每个枚举项单独一行，在名称或显式数值之后、逗号之前写 `UMETA(ToolTip = "…")`，用中文说明该值何时出现或意味着什么。`DisplayName` 是选项名称，不能代替提示。

```cpp
UENUM(BlueprintType, meta = (ToolTip = "表示一次休息请求的提交结果。"))
enum class ESCRestResult : uint8
{
	Committed = 0 UMETA(ToolTip = "休息已生效，相关状态已提交。"),
	Blocked = 1 UMETA(ToolTip = "未满足休息条件，本次请求未改变状态。"),
};
```

评审时逐项核对中文提示；已持久化的枚举不得重排、改号或复用旧值。纯原生枚举不写 `UMETA`，也不为添加提示而引入反射。

## 委托

纯原生事件的多行声明示例：

```cpp
DECLARE_MULTICAST_DELEGATE_OneParam(
	FSCOnRestCommitted,
	FName /* SessionId */);
```

提交成功后才广播；订阅方保存 `FDelegateHandle` 并对称移除，蓝图需要绑定才选择动态委托。监听顺序不能决定结算顺序。

## 生命周期、线程与权威

- UObject 用 `NewObject`，Actor 用世界的生成 API；不要 `new/delete` 或用 `TSharedPtr` 管 UObject。存活宿主中，以 `UPROPERTY(Transient)` 标注的 `TObjectPtr<USCRestService>` 成员是 GC 可见强引用；不延长生命的观察者用 `TWeakObjectPtr`，取用时再校验。Outer 不代替强引用。可卸载资产用 `TSoftObjectPtr` 异步加载；界面关闭时取消请求或丢弃过期结果。
- 后台只处理复制的值快照，无锁读写共享 `TArray` 不安全。返回游戏线程后再解析弱引用、比对会话/请求序号，才更新 UObject、ASC 或 Widget。切换地图时注销订阅和 Timer；避免 Tick 同步加载或逐帧创建对象。
- 联机 Actor 先分清所有者和权威：`HasAuthority()` 判断此 Actor 的权威，不代替请求校验。客户端只发意图，服务端检查调用者、目标、费用、冷却及会话 ID，再授予能力或提交事务。预测只改善表现；复制或 OnRep 刷新视图，不重复扣费或落盘。
- 世界玩家唯一 ASC 的 Owner 为 PlayerState，Avatar 随 Pawn 更新；费用与属性变化走 GAS。回合执行器只消费值命令和只读定义，不靠 GE、Tick 或动画回调扣回合。入场按白名单取快照，离场按会话至多提交一次；不要在两侧同时写血量。
- Widget → C++ VM 命令 → 服务；提交事件 → VM → Widget。VM 用 `UE_MVVM_SET_PROPERTY_VALUE` 更新 FieldNotify 属性，只有值变化才通知；激活订阅并取快照，停用解绑。显示用 `FText`，禁止把本地化文本当业务键。

## 数值、失败与验证

回合次数用明确宽度整数；单位写进字段名（如 `ElapsedMs`），费率标明精度与舍入点。乘法先扩到 `int64`，按规则舍入并检查目标范围后再窄化。浮点表现插值不得回写结算值。注入固定种子与时钟；同优先级按施加序号及稳定 ID 排序，不依赖 `TMap` 次序或线程完成先后。

无效输入、坏存档和网络拒绝返回具名原因，不用 `check` 杀进程；内部不变量可 `check`，可继续诊断的异常用 `ensure`，不要在断言里执行必要操作。用子系统日志分类，记录业务 ID 与失败阶段，不输出完整玩家数据。事务失败不发布成功事件。

评审时沿写入链检查所有者、GC、解绑与跨线程返回路径。规则变更在 `Private/Tests/<业务>/` 加 `<主题>Tests.cpp`，自动化代码按 `WITH_DEV_AUTOMATION_TESTS` 隔离；断言固定输入的事件顺序及最终值，并覆盖最后一回合、溢出边界、重复提交、取消与坏数据。UI 验停用重开只接收一次通知；涉及复制时分别验服务端拒绝与客户端纠正。记录运行目标和结果，未做的 PIE、设备或打包验证分开列出。
