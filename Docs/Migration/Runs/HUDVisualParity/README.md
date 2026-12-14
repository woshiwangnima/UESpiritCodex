# Prologue HUD: matched new-game capture

[Godot before the first tap](godot-0.png) and [tap feedback](godot-1.png) show the tutorial above the pawn, not a credits/menu panel. [Final UE capture](ue-final.png) shows the complete clickable hint centered at approximately (640,233), with no title, credits, Party or Inventory. [After nine clicks](ue-after-taps.png) the hint and its backing panel disappear. Both UE frames were captured with `Shot ShowUI` at 1280x720. The [first UE attempt](ue-new.png) clipped the longer caption; this was corrected and rebuilt before the final run.

## Scope and limits

AdventureMode projects navigation availability from committed gameplay state: Party requires a recruited roster; Inventory requires a collected pickup or the lookout reward. These are milestones in the current UE route, not an implementation of Godot's general quest-item HUD unlock list. The view model offers only authorized commands and AdventureMode checks the same permissions on entry. Tutorial and proximity interactions remain independent. Menu Back behavior is unchanged. Later menu navigation was not exercised in this render run.

This is a scoped layout and gating change, not full visual parity: button styling, language, pawn and scene art differ. Godot's lower vitals strip, debug readout and first-tap ring are not reproduced.

## Commands and results

Built from the real project's `Source`, `Content`, `Config` and descriptor copied into a fresh `Z:/SCHUDPatch-Xensgj`. No real Saved directory was copied or used. After correcting the caption and placement the two updated source files were synchronized and the same isolated target rebuilt. `UBT` below denotes `Z:/Epic Games/UE_5.9/Engine/Binaries/DotNET/UnrealBuildTool/UnrealBuildTool.exe`.

```
UBT UESpiritCodexEditor Win64 Development -Project=Z:/SCHUDPatch-Xensgj/UESpiritCodex.uproject -NoHotReload
UnrealEditor.exe Z:/SCHUDPatch-Xensgj/UESpiritCodex.uproject -game -windowed -ResX=1280 -ResY=720 -ForceRes -nosplash
```

[Initial build](patched-build.log) and [final build](build-final.log): exit 0. Enter on New Game; console `Shot ShowUI`; nine clicks at client (640,233); `Shot ShowUI` again. [Final mount/capture events](render-final.log). Closed the disposable game window after capture.

From `Z:/Unreal Projects/UESpiritCodex`, in order after the last code change:

```
UBT -ProjectFiles "-Project=Z:/Unreal Projects/UESpiritCodex/UESpiritCodex.uproject" -Game -Engine -2026
py -3 Tools/Engineering/check_projects.py
```

[Official generation](refresh-latest.log): **exit 0**. [Checker](check-latest.log): **exit 1**, `Missing include root: Private`, also present in the [pre-change evidence](check.log). At that point the project-file check was not green. An earlier generation attempt overlapping the isolated build [exited 127](patched-generate.log) on UBT's shared trace file; the [subsequent sequential generation](refresh-final.log) and final generation succeeded. AGENTS.md now requires generation and checking on the actual checkout after changes.

## Include-root checker follow-up

On the real checkout, official regeneration alone reproduced `Missing include root: Private` (checker exit 1). In `Intermediate/ProjectFiles/UESpiritCodex.vcxproj`, `SCTitleAuthorCommandlet.cpp` uses `$(ClCompile_AdditionalIncludeDirectories)`, but the game item `..\..\Source\UESpiritCodex\Private\Data\Definitions\SCProgressionDefinitions.cpp` uses `$(ClCompile_AdditionalIncludeDirectories_1)`. That numbered property contains both `..\..\Source\UESpiritCodex\Private` and `..\..\Source\UESpiritCodex\Public`. The checker now checks the list referenced by each game compile item; no module configuration change or manual generated-file edit was needed.

From `Z:/Unreal Projects/UESpiritCodex`, after the checker change:

```text
py -3 -B Tools/Engineering/test_project_include_roots.py
UBT -ProjectFiles "-Project=Z:/Unreal Projects/UESpiritCodex/UESpiritCodex.uproject" -Game -Engine -2026
py -3 Tools/Engineering/check_projects.py
```

Regression: **exit 0**, `Ran 1 test in 0.002s`, `OK`. Removing either root from the referenced list must fail even when both remain in an unrelated property. [Official generation](refresh-include-roots.log): **exit 0**. Checker: **exit 0**, exact output:

```text
UESpiritCodex: 60 projects in both formats
Automation_UESpiritCodex: 55 projects in both formats
125 source items in project and filters; both module include roots present
```

This follow-up verified project metadata only; no editor session or gameplay save was used.
