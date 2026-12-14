# Overworld platform trial, 2026-12-14

Supersedes only the modifier behavior in FiveRoomPlatforms and the 09:56 one-way run. No changes to room packages. `World/Platforms` now owns the contact response; the prologue route skips native platform actors in its legacy BeforeMove path. Tests: `Private/Tests/Platforms/SCPlatformRoomTest.cpp`.

| Source | UE game-world observation |
|---|---|
| `rooms/crouch_lane.json`, `terrain_body.gd`: touch once, 0.35 s warning, disabled for at least 2 s, 32-unit clearance | `platforms_2` stayed visible through tick 20 at 60 Hz with two riders, disabled on tick 21 and the rider fell through. At +2 s a second character in the clearance box kept it disabled. After removal, collision and rim restored next tick and a character landed again. UE blinks the trim rather than animating Godot's dots; sound not ported. |
| `player_controller.gd`, `platforms_5`: -100 units/s while supported | Actual exploration character moved -50.000 units in 0.5 s at both 30 and 60 Hz; airborne X drift <0.01 over six 60 Hz steps. No movement input. |
| `anchor_grove.json/mp_grove_bridge`, `platform_path.gd`, `moving_platform.gd`: horizontal cosine round trip, 140 units in a 6 s cycle | Imported 140 x 24 bridge, standing rider displacement +70.000/+140.000/+70.000/0.000 at 1.5/3/4.5/6 s. Actual UE movement base, separately spawned fixture. No grove package or reachable grove bridge in the five-room host. Jump inheritance not tested. |

Run in `Z:/SCModifierTrial` (new project copy, Source/Config/Content/uproject only). From PowerShell:

```powershell
$e = 'Z:/Epic Games/UE_5.9/Engine/Binaries'
$p = 'Z:/SCModifierTrial/UESpiritCodex.uproject'
& "$e/DotNET/UnrealBuildTool/UnrealBuildTool.exe" UESpiritCodexEditor Win64 Development "-Project=$p" -WaitMutex -NoHotReloadFromIDE
& "$e/Win64/UnrealEditor-Cmd.exe" $p /Game/SpiritCodex/World/Maps/L_Prologue -game -nullrhi -nosound -unattended '-ExecCmds=Automation RunTests SC.Platforms' '-TestExit=Automation Test Queue Empty' -abslog=Z:/SCModifierTrial/replay.log
Select-String Z:/SCModifierTrial/replay.log 'Test Completed|belt .*Hz|bridge frame'
```

Player trial: launch the isolated copy with `UnrealEditor.exe $p /Game/SpiritCodex/World/Maps/L_Prologue -game` (no NullRHI). In crouch_lane stand still on the first narrow step after the 300-unit entrance floor (local x 338..386); let it disappear, move clear, wait two seconds, then land again. On the broad ledge just after the third step (local x 586..924), release horizontal input; it carries left. Jump off to stop belt displacement. The automated trial targets the same actors without progression or hardware input.

Final build and automation logs: `Z:/SCModifierTrial/bridge-build.log`, `bridge-test.log`; at 02:08:44.662 `Test Completed. Result={Success} Name={RealRooms} Path={SC.Platforms.RealRooms}`. Standalone `-game` ClientContext, manually stepped components, local characters, not remote clients, packaged game or rendered warning verification. Shared UBT -ProjectFiles and check_projects.py both exit 0, 153 source items (`shared-projects.log`, `shared-check.log`). From the project root `node Tools/Migration/Rooms/grove_bridge.mjs Z:/WSW/spirit-codex` verifies the generated bridge row without rewriting it.
