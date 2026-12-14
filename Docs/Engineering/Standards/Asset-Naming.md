# 资产命名

Epic 的 [Recommended Asset Naming Conventions](https://dev.epicgames.com/documentation/en-us/unreal-engine/recommended-asset-naming-conventions-in-unreal-engine-projects) 建议用类型、名称、描述和变体构成可搜索的名字。下表是本工程的词表（含本地扩展），不是 Epic 强制表。目录由[内容目录](Content-Layout.md)决定；不要把整个路径重复进名字。

包名为 `<类型>_<PascalCase语义名>[_用途或变体]`。表中每个例子的首段即前缀；复合前缀 `M_PP_` 等先标真实类型，再标用途。

| 类型（按样例顺序） | 合法样例 |
|---|---|
| Actor 蓝图、地图 | `BP_WorldAnchor`、`L_AnchorRestTest` |
| 世界能力、效果、Cue Notify | `GA_WorldInteract`、`GE_WorldSprintCost`、`GCN_WorldSprint` |
| 定义资产、数据表、输入动作、映射 | `DA_BuffPoison`、`DT_ElementDefinitions`、`IA_Interact`、`IMC_World` |
| 静态网格、骨骼网格、动画蓝图、序列、蒙太奇 | `SM_WorldAnchor`、`SK_Player`、`ABP_Player`、`AS_Player_Idle`、`AM_Player_Rest` |
| 纹理、母材质、实例、函数、参数集合 | `T_Anchor_Normal`、`M_Anchor`、`MI_Anchor_Active`、`MF_EdgeFade`、`MPC_WorldLight` |
| 后处理材质、实例、调色纹理 | `M_PP_RestFade`、`MI_PP_RestFade_Night`、`T_LUT_RestNight` |
| UMG 页面、组件、UI 域材质、图标、字体 | `WBP_WorldClock`、`WBP_TurnBuffRow`、`M_UI_RadialFill`、`T_Icon_Rest`、`Font_HudBody` |
| Niagara 系统、发射器；声波、Sound Cue | `NS_AnchorPulse`、`NE_PulseRing`、`SW_AnchorActivate`、`SCue_AnchorActivate` |

同族纹理用 `_BaseColor`、`_Normal`、`_ORM`（R 遮蔽、G 粗糙、B 金属）；导入时核对 sRGB、法线压缩与通道顺序。`_Active` 是状态变体；只有确有多份有序资源时才用 `_01`。禁止 `_Final2`、`_Copy`、人名和日期。原生 shader 源文件不是资产，不套材质前缀。

`USCWorldAttributeSet` 是 C++ 类型；`GA_WorldInteract` 是资产名；蓝图生成类的 `_C` 不是手写包名。`/Game/SpiritCodex/TurnCombat/Buffs/DA_BuffPoison` 定位包，`BuffId` 才标识存档中的定义。修改资产名不得隐式修改 ID；显示名走本地化 `FText`。

首次导入前确定所有者、源文件、许可及导入设置；重导入同一个资产并检查材质槽、骨架和引用，不用删包再导入模拟更新。仅在已协调的编辑器会话中移动或改名，保存引用方、修复 Redirectors，另查配置、软路径与外部数据中的字符串，重开依赖地图并验证 Cook。第三方原包不为统一前缀而重命名。

Windows 与 Android 共用 ASCII 短路径、固定大小写，无空格、中文、Windows 保留名或仅大小写不同的同名包。不要靠 Windows 的大小写容错；核对 Android 分包加载与纹理压缩，平台差异优先用平台导入/Cook 设置而非复制一套 `_Android` 包。
