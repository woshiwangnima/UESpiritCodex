# 内容目录：先定所有者，再选资产类型

`Content/SpiritCodex/` 对应 `/Game/SpiritCodex/`。新增资源先问「谁能决定删除它？」锚点专用材质由 World/Interactions 管，不能因为它是材质就立即放 Shared。有两个实际消费者、语义和更新周期也相同时，才登记引用方并提取共用部分。Shared 不反向引用业务域。下文是项目选择；UE 包与挂载点的基础见 Epic [Assets and Packages](https://dev.epicgames.com/documentation/en-us/unreal-engine/assets-and-packages-in-unreal-engine)。

## 原有骨架

```text
World/{Characters,Abilities,Effects,Interactions,Maps}
TurnCombat/{Units,Buffs,Presentation}
UI/{Core,Style,World,TurnCombat}
Data/{Definitions,Tables,Localization}
Shared/{Art,Audio,VFX,Input}
Tests/{Maps,Fixtures}
```

## 本次创建清单

以下逐行相对 `Content/SpiritCodex/`。这是树的叶路径清单；仅建目录（含父级），不表示已有资产。Git 不记录空目录，干净检出后可逐行以此根执行 `mkdir -p`；不要添加 `.gitkeep`、清单或空包，既有 Markdown 清单原样保留。

```text
World/Characters/Animation
World/Interactions/Materials
World/Effects/Cues
TurnCombat/Presentation/VFX
UI/Core/Components
UI/Style/Themes
UI/Style/Icons
UI/Style/Fonts
UI/World/Screens
UI/TurnCombat/Screens
Shared/Art/Materials/Masters
Shared/Art/Materials/Functions
Shared/Art/Materials/Instances
Shared/Art/Materials/Collections
Shared/Art/PostProcess/Materials
Shared/Art/PostProcess/LUTs
Shared/Audio/SFX
Shared/Audio/Music
Shared/VFX/Niagara/Systems
Shared/VFX/Niagara/Emitters
```

## 落位示例与依赖边界

- 母材质定义着色模型与参数契约；材质函数封装可组合的图计算，实例只覆盖参数。共享实例才放 Instances；锚点实例 `World/Interactions/Materials/MI_Anchor_Active` 可引用共享母材质。MPC 放 Collections，用于同一世界多个材质共享的一组参数；单个角色的闪烁用动态实例，不写全局集合。
- 后处理域材质及实例放 PostProcess/Materials，由地图的 Volume 或相机装配；调色查找纹理放同级 LUTs，不作为普通表面颜色贴图。检查混合顺序、强度和移动端渲染路径。以上均是 UE 资产；原生 `.usf/.ush` 不放 Content，仅将来需要自定义着色器时使用工程根 `Shaders/`，见[源码目录](Source-Layout.md)。
- `UI/Core` 持有根布局及可复用控件；Style 持有主题、图标和字体（含中文回退）。世界时钟页面与回合 BUFF 页面分别归各自 Screens。Widget 绑定 C++ ViewModel 的 FieldNotify，VM 代码在模块 Private/UI/ViewModels，不为凑目录创建 VM 蓝图。输入映射复用 Shared/Input；本地化表用 Data/Localization。
- World/Abilities 与 Effects 分别放 GAS 能力与效果，Cue 只播表现；角色骨架关联的动画序列、蒙太奇与动画蓝图归 Characters/Animation。TurnCombat/Units、Buffs 保存回合定义，Presentation 消费结算事件，不用 Niagara 生命周期推进回合。跨系统表才放 Data/Tables；导入时记录权威源，不在表和定义间双写。
- 共用音效和音乐按播放用途分 SFX、Music；专属战斗音效留在回合表现域。Niagara System 组合 Emitter，只有复用的资产才进入 Shared/VFX；专属特效如 `TurnCombat/Presentation/VFX/NS_BuffExpire` 留在业务侧。
- 可玩地图在 World/Maps；自动化验证地图与夹具归 Tests。供应商包保留原挂载点、版本和许可，项目适配资产放使用方；不要整体搬迁第三方包或现有资产。个人实验仅在 Developers 下，Collections 不是发行包入口。
- Cook 由发布地图、主资产规则及显式软引用清单驱动，不对整棵 Content 强制 Cook。用引用查看器查正式包到 Tests、Developers、编辑器或未获许可内容的依赖；核对 Windows/Android 的 cooked 包清单并从包内打开入口地图。目录存在不等于包会被收集；命名与重导入见[资产命名](Asset-Naming.md)。
