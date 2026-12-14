# UESpiritCodex

## 在另一台 Windows 电脑开发

1. 安装 Unreal Engine **5.9**、Git、Python 3（含 `py` 启动器）和 Visual Studio 2026。在 Visual Studio Installer 中导入仓库的 [`.vsconfig`](.vsconfig)，安装项目需要的 MSVC 和 Windows SDK。`.uproject` 使用版本号关联引擎，不要求两台电脑安装在同一盘符。
2. 在 PowerShell 中克隆项目，进入包含 `.uproject` 的目录：

   ```powershell
   git clone https://github.com/woshiwangnima/UESpiritCodex.git
   cd UESpiritCodex
   ```

3. 将下例中的 `$UE` 改为本机 UE 5.9 安装目录，生成 VS 工程并检查：

   ```powershell
   $UE = 'C:\Program Files\Epic Games\UE_5.9'
   $project = (Resolve-Path .\UESpiritCodex.uproject).Path
   & "$UE\Engine\Binaries\DotNET\UnrealBuildTool\UnrealBuildTool.exe" -ProjectFiles "-Project=$project" -Game -Engine -2026
   py -3 Tools/Engineering/check_projects.py
   ```

4. 两步成功后编译编辑器目标，再打开项目：

   ```powershell
   & "$UE\Engine\Build\BatchFiles\Build.bat" UESpiritCodexEditor Win64 Development "-Project=$project" -WaitMutex
   # 上一步成功后运行：
   & "$UE\Engine\Binaries\Win64\UnrealEditor.exe" $project
   ```

   也可打开生成的解决方案，选择 **Development Editor | Win64**，构建 `UESpiritCodex`。若报告缺少插件，先核对本机 5.9 安装中的 CommonUI、GameplayAbilities、ModelingToolsEditorMode 和 ModelViewViewModel，不要直接从 [.uproject](UESpiritCodex.uproject) 删除依赖。

## 提交与同步

共享 `.uproject`、`.vsconfig`、`Config/`、`Source/`、正式 `Content/` 资产、文档和工具。`Binaries/`、`Intermediate/`、`Saved/`、`DerivedDataCache/` 及生成的解决方案由各机重建，无需拷贝。不要提交令牌、私钥或本机代理配置。

`.uasset` 和 `.umap` 目前由普通 Git 原样保存，克隆不需要 Git LFS；同一资产由一人编辑，避免二进制冲突。换机前用 `git status` 检查新增源码和资源是否漏提，提交并推送；另一台电脑只能取得已推送的版本。更多开发规范见[文档总览](Docs/README.md)。
