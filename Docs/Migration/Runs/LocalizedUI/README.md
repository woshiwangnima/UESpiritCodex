# 界面本地化交接（部分验收）

隔离项目 Z:/SCLocale-9AbAtm，仅复制 Source、Content、Config 和 uproject。Win64 Development Editor 编译通过，见 editor-build.log。最后加入的目标前缀与打包配置不在该次构建中。未使用真实玩家存档。

Shot ShowUI 实拍：[中文标题](title-zh.png)、[中文背包](inventory-zh.png)。标题使用既有背景，运行时修改标题字号、按钮颜色并添加倾斜语言按钮。没有修改 WBP 二进制或重新生成布局。首次启动显示中文。模拟点击未取得英文画面，不能确认实时切换和跨进程保持。

稳定键和英中目录：Source/UESpiritCodex/Private/UI/Gameplay/SCInterfaceLanguage.h（UE PolyglotTextData，SCGameplay）。标题读写 GameUserSettings.ini 的 SpiritCodex.Interface/Language；不调用世界保存接口。SCAdventureMode.cpp 生成快照，SCGameplayViewModel.cpp 生成操作和目标。字体依赖 UE Slate 默认字体与 DroidSansFallback.ttf；截图证实上述字形，但未完成再分发许可审查或打包实测。

图标：Lucide contributors，lucide-static 0.468.0，https://registry.npmjs.org/lucide-static/-/lucide-static-0.468.0.tgz 。归档 SHA-256 d87c47325f0b2ac3ad2d6f056889da32b8f1216eafe4ed6534bc02786effe8cc。原始 SVG：Content/Slate/SpiritCodex/languages.svg，SHA-256 a33a7bd34876dde0c5a470914dac09fca77f97da75e93e1b1687de2294874c65；同目录 LUCIDE-LICENSE.txt 为包内许可证。只解包数据，未执行下载的脚本。

未翻译或未核对：装备预览、确认与失败反馈、抽取反馈、物品与角色 ID、战斗目标名称、时钟。未验收焦点和禁用态对比、目标选择画面、真实打包及完整语言切换链路。
