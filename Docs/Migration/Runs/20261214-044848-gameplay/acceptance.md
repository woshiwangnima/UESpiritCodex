# Acceptance: isolated prototype only

Decision: accept the isolated compile and named automation results below. Do not accept shared-build readiness, end-to-end play, or majority parity. See the [feature matrix](../../Replication-Status.md).

## Ownership and inputs

Acceptance changed the existing `Docs/README.md` index and added `Docs/Migration/Replication-Status.md` and this report. No shared runtime, editor session, binaries, maps or Godot files changed by acceptance. No additional agents, parallel builds, zodiac work or player-save access. Requirements: single state owner, GAS world player, isolated turn model, VM commands, native persistence only. Reference: AGENTS.md, Docs/Engineering/{Architecture,Project-Standards,Delivery,Source-Baseline}.md and the migration plan.

Run inventory (links contain individual original Godot paths, UE file lists and integration contracts):

| Delivery | Read-only baseline under `Z:/WSW/spirit-codex` | New UE implementation and integration |
|---|---|---|
| [World](world.md) | player_movement.json, player_motion.gd | SCExplorationPlayer, avatar/unlock tests; PlayerState owns GAS |
| [Content](content.md) | five room JSONs, prologue_flow_smoke.gd | SCRoomTable, SCPrologueRoute, translator and route test; transient progress |
| [Battle](battle.md) | battle_session.gd, skill_defs.json, monster_archetypes.json | SCBattleSession and duel test; no reward writeback |
| [Team](team.md) | team_state.gd, progression_account.gd | SCPartyLoadout and profile/binding test; not attached to Adventure |
| [Economy](econ.md) | gacha_banners/resources JSON, gacha_pull_rules.gd | SCWarp, catalog, compiler and tests; staged plans, no playable purchase |
| [UI](ui.md) | title_view.gd, battle_action_bar.gd | SCGameplayView and ViewModel, intent tests; host dispatches commands |
| [Coordinator](coordinator.md) | quiet_lane.json and battle_reward_rules.gd | SCAdventureMode; existing uproject and module Build.cs updated for GAS; no default map change |

## Independent checks

Inspected the actual mode's NewGame, Tap, BeforeMove, skill submission, victory and inventory paths. `diff -qr Source /z/SCAdventure-yKC6ia/Source` found exactly one differing file: `Private/World/ExplorationPlayer/SCExplorationPlayer.cpp` under the module. Read-only `node Tools/Migration/Rooms/translate.mjs Z:/WSW/spirit-codex` verified 5 rooms / 102 entries. Ran `py -3 Tools/Migration/Warp/catalog.py Z:/WSW/spirit-codex --check` (no diagnostic output).

Coordinator log paths below are relative to `Saved/Gameplay-20261214-044848/`. Checked actual result markers, not just handoff statuses:

- `game-initial.log:57,60,103`: C2065 OutLifetimeProps and C4458 Mesh. In the isolated copy the replication parameter and Super argument are named `OutLifetimeProps`, and the local mesh finder is `BodyAsset`. `UESpiritCodex.log:36`: Win64 Development game succeeded with those fixes. World owner must apply them in shared source; do not overwrite the file from the copy.
- `UESpiritCodexEditor.log:15,17`: Live Coding guard. `editor-isolated.log:90`: editor target succeeded in the copy using `-NoHotReloadFromIDE`. Coordinator's serial commands: `Build.bat UESpiritCodex Win64 Development -Project=<copy>/UESpiritCodex.uproject -WaitMutex`, then same with `UESpiritCodexEditor` and isolated-only `-NoHotReloadFromIDE`. UE 5.9, MSVC 14.52.37032, SDK 10.0.26100.0. No second build needed for this review.
- `SC.Domain.log:2735` and `SC.Integration.log:2531`: queues empty, respectively 43 and 16 success records counted independently; integration includes `SourceRoute` at line 2527. `launch.log:1584`: NullRHI loaded SCAdventureMode. No player commands observed by that smoke.
- Independently launched isolated `UnrealEditor-Cmd.exe <copy>/UESpiritCodex.uproject -NullRHI -unattended -nosound -nop4 "-ExecCmds=Automation RunTests SpiritCodex.BattleSession+SpiritCodex.World.ExplorationPlayer+SpiritCodex.Warp+SpiritCodex.PartyLoadout+SC.UI.Gameplay" "-TestExit=Automation Test Queue Empty" -abslog=<unique-log>`. Exact log: `Z:/SCAdventure-yKC6ia/Saved/Logs/acceptance-extra-01f24f53-4eda-447e-8e4a-4880a80b5e40.log`. Five success records: Duel, AvatarAndUnlocks, SourceRules, ProfileAndBinding, Intents; queue empty. These test rules and adapters independently, not a full session.

## Launch for manual inspection

From Windows cmd, use the already-built isolated project, not the open user project:

```bat
"Z:\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe" "Z:\SCAdventure-yKC6ia\UESpiritCodex.uproject" /Engine/Maps/Templates/Template_Default?game=/Script/UESpiritCodex.SCAdventureMode -game -windowed -log
```

Intended smoke: select New, press Stand up nine times, move right with D, use Space after the jump unlock, approach the lookout, select Attack then its target. Check movement returns after victory and credits reflect collected pickups. Not manually verified: viewport visibility/focus, collision along the full route, actual duel entry/return and defeat/restart. Continue, durable settlement, playable formation/equipment and warp flows are not supported by this mode. No screenshot, cooked package, device, multiplayer or frame-time evidence. The first acceptance milestone still needs an interactive native new/rest/save/reload trace with matching state, followed by encounter settlement and replay checks.
