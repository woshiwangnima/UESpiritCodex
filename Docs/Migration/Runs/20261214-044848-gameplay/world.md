# Horizontal exploration player | 20261214-044848

Status: source implemented; integration build, automation and playthrough pending. No existing project or baseline file modified. No build, editor connection, process termination, save read or save write performed.

## Files and evidence

New under `Source/UESpiritCodex/Private/`: `World/ExplorationPlayer/SCExplorationPlayer.h`, `World/ExplorationPlayer/SCExplorationPlayer.cpp`, `Tests/ExplorationPlayer/SCExplorationPlayerTests.cpp`. This report is the only documentation addition.

Original sources (relative to `Z:/WSW/spirit-codex`): `data/data_assets/exploration/player_movement.json` supplies active tuning, not the fallback numbers in `src/domain/exploration/player_motion.gd`; `src/domain/exploration/player_movement_defs.gd` identifies this input. `player_motion.gd` distinguishes held run, grounded crouch and separate jump press. `src/domain/exploration/exploration_state.gd` and `src/viewmodels/exploration_vm.gd` supply independent movement gates, not level thresholds. Default/reset and prologue are different: the playground uses reset (four open gates). No multi-jump progression or player-save migration.

UE contracts: `AGENTS.md`, `Docs/Engineering/{Project-Standards,World-And-Battle,Architecture,Delivery}.md`. Inspected `UESpiritCodex.uproject` and `Source/UESpiritCodex/UESpiritCodex.Build.cs`; neither edited. Read-only inspection used `pwd`, `ls`, `find`, and `rg` on the project, baseline and installed UE 5.9 headers. Confirmed `Template_Default.umap` exists and checked engine declarations for CanJump, crouched height, nav-agent properties and GAS spec enumeration. No runtime verification implied.

## Integration owner actions

Enable the `GameplayAbilities` plugin. Add private dependencies `GameplayAbilities`, `GameplayTags`, `GameplayTasks` in the runtime module; `Core`, `CoreUObject`, `Engine`, `InputCore` already present. No INI bindings, gameplay tag dictionary changes, map asset edits or content imports required for this local test. The mode chooses `ASCExplorationPlayerState` and `ASCExplorationCharacter`; a production mode must choose both. Use a lit floor with blocking collision and an unobstructed PlayerStart. Keep default world gravity -980 cm/s^2. Source X -> UE +X, source down -> UE -Z, 1 design pixel -> 1 cm, Y fixed at spawn. Camera width 960, positioned at +Y looking toward -Y so +X is screen right.

When the integration owner has an isolated workspace and the sole build slot, example commands (Windows cmd, from that workspace; do not rebuild a loaded user DLL):

```bat
"Z:\Epic Games\UE_5.9\Engine\Build\BatchFiles\Build.bat" UESpiritCodexEditor Win64 Development -Project="%CD%\UESpiritCodex.uproject" -WaitMutex
"Z:\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "%CD%\UESpiritCodex.uproject" -unattended -NullRHI -ExecCmds="Automation RunTests SpiritCodex.World.ExplorationPlayer" -TestExit="Automation Test Queue Empty" -log
"Z:\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe" "%CD%\UESpiritCodex.uproject" /Engine/Maps/Templates/Template_Default?game=/Script/UESpiritCodex.SCExplorationTestMode -game -windowed -log
```

## Play and integration checks

- Move: A/D, left/right arrows or left stick X. Hold left Shift / left shoulder to run on ground. Hold left Ctrl / right face button to crouch. Press Space / bottom face button for a GAS jump. Input polls the local PlayerController; use game input mode and viewport focus. No Enhanced Input mapping assets supplied. For production remapping replace the raw-key adapter; do not dispatch a second jump outside the ASC.
- On flat ground, check walk/run caps 108/216 cm/s and crouch 48.6 cm/s. Capsule width/standing/crouched heights are 32/48/32 cm. Verify an unobstructed jump rises about 138 cm (780 cm/s, 2200 cm/s^2), a second press in midair gives no extra jump, and the camera follows without rotating. Check crouching under a low ceiling and exiting it.
- Profile/checkpoint integration: call `SetMoveUnlocked(ESCOrdinaryMove, bool)` on the authority PlayerState. For prologue lock all four before input, then enable only the individual moves signalled by tutorial/checkpoint logic. For lock tests disable jump and verify Space does nothing, re-enable while grounded and retry. Disable run while moving and check it returns to walk speed. No tutorial UI or progression persistence in this slice.
- `AttachAvatar` installs PlayerState as GAS owner and pawn as avatar, and authority grants a single ordinary jump spec per PlayerState. Walk/run read current GAS attributes; movement component owns collision and velocity. Automation covers avatar replacement, spec count, independent gates and speed defaults. Not executed pending module integration.

## Limits

Single-local-player slice. Not network-acceptance ready: held run/speed prediction and server-side input validation, attribute replication on later modifier changes, client avatar teardown ordering, and multiplayer tests remain integration work. No Android/touch or remappable Enhanced Input contexts yet. CharacterMovement approximates ground/air handling; coyote/buffer windows, source terminal fall limit, one-way platforms, ledge/corner assists, terrain modifiers and room streaming not reproduced here. The playground uses the engine template rather than a migrated room; no source-room origin/door parity claim. No packaged-cook, UHT/compile, frame trace, physical controller or in-game measurement was performed. No shared build/config changes, unrelated migration or interaction with the existing user editor.
