# Live MCP platform check | 2026-12-14

Main project: `Z:/Unreal Projects/UESpiritCodex/UESpiritCodex.uproject`. The initially observed main UnrealEditor-Cmd PID 42348 owned 127.0.0.1:8000 and ran unattended Automation with `-TestExit="Automation Test Queue Empty"`. The main log records its requested exit at 02:12:00 UTC, status 0. Bundled client initialize failed with WinError 10061; no scene evidence came from that process. No editor remained at the next process check.

After checking binaries, sources and port availability, launched the real main project once with UnrealEditor.exe, `/Game/SpiritCodex/World/Maps/L_Prologue -ModelContextProtocolStartServer -ModelContextProtocolPort=8000 -NoCompile`. Left it open. Saved WindowsEditor settings specify port 8000 and `/mcp`; the main log confirmed loopback bind. No other port contacted. Bundled `Engine/Extras/AgentTools/mcp/mcp_smoke.py` initialized `http://127.0.0.1:8000/mcp`; `unreal-mcp` returned the main project path above, PID 34956, UE 5.9.0-61469031. No UI toggle or config edit needed.

## Scene (read-only MCP tools/call, not inferred from launch arguments)

The editor Python scripting tool queried UnrealEditorSubsystem, dirty map/content packages and EditorActorSubsystem. Editor world `/Game/SpiritCodex/World/Maps/L_Prologue.L_Prologue`; game world None; both dirty-package lists empty. Loaded native SCPlatform counts by actor level: L_prologue_walk 2, L_quiet_lane 5, L_run_lane 11, L_crouch_lane 10, L_start_room 11. No SCGroveBridge instance returned.

| Level | Outliner label | Object in PersistentLevel | World X,Y,Z (cm) |
|---|---|---|---|
| L_crouch_lane | platforms_2 | SCPlatform_2 | -2038, 0, -664 |
| L_crouch_lane | platforms_5 | SCPlatform_5 | -1645, 0, -618 |

Both actors returned Geometry (BoxComponent), Body and Rim (StaticMeshComponent), Behavior (SCPlatformBehavior). In World Outliner search the label, show the Level column to distinguish duplicates, select the L_crouch_lane row, press F in the viewport, and compare Details > Transform > Location. The authored meshes and bounds exist in Edit; collapse/rearm after contact and leftward supported-rider motion are play behavior, not static animation. No PIE or gameplay test performed. Grove bridge was a separately spawned fixture in the earlier modifier run, not an actor in this host.

## Main disk and loaded module

Compared with the last verified modifier build's files in `Z:/SCModifierTrial` by byte comparison, not by treating its logs as live evidence. Identical: `Content/SpiritCodex/World/Maps/L_Prologue.umap`, `Rooms/L_{prologue_walk,quiet_lane,run_lane,crouch_lane,start_room}.umap` relative to that map directory, and all seven `Source/UESpiritCodex/Private/World/Platforms/` files: SCPlatform.cpp/.h, SCPlatformMovement.cpp/.h, SCGroveBridge.cpp/.h/.inl. Room packages last modified 09:06 local; author_platforms.py 09:04; grove_bridge.mjs and latest platform sources 10:07. Main editor DLL 10:11; no file in Source newer at prelaunch check. Process module inspection confirmed the loaded DLL path was the main `Binaries/Win64/UnrealEditor-UESpiritCodex.dll`. Engine, main and reference modules manifests all BuildId 61469031. Main DLL SHA-256 d3ad71622934ee0876850d2f49d42729eebf0992a3125bbc83151e033206ded5; reference f27ab68a217a7705a9124309fd8e0e72a6ac85cd85fbc131bfc04a57808b88da. These are distinct binaries; timestamps/build IDs and a successful load do not prove binary reproducibility or play parity. No rebuild, DLL copy, map save, UI or battle code change.
