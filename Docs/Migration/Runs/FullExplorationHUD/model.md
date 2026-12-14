# Full exploration HUD: producer handoff

Target: World page with all eight HUD grants and walking unlocked. The 0/9 image in `../HUDVisualParity/README.md` is a regression reference only, not acceptance evidence.

## Contract for the layout owner

On `USCGameplayViewModel::OnChanged`, read `GetSnapshot().Exploration` for the World page only. Do not retain references across `Present` calls.

- `UnlockedFeatures.Contains(id)` controls each surface independently: `minimap`, `world_clock`, `team_panel`; function strip order `function_gacha`, `function_inventory`, `function_team`, `function_character`, `function_zodiac`. Omit locked entries; collapse the strip if none. Bottom resources do not depend on team panel visibility.
- `Members` is the display order, not the Party menu's command list. `CharacterId` identifies the definition, `InstanceId` the owned instance; `bActive` marks the selected lead. Empty means no members. Do not invent empty-slot occupants, names, levels or per-member vitals. UE has recruited order, not Godot's full multi-team slot model; a selected warp lead outside the recruited roster precedes that roster.
- `Health/MaxHealth` and `ReservePoints/MaxReservePoints` are points, not percentages. Fill pip i by clamp(current - i, 0, 1) for zero-based i. Preserve fractional current in the caption. Fresh is 0.5/1 HP and 0/1 reserve; one of each cell yields 1.5/2 and 1/2. These are new-game baselines plus committed cell gains; no world damage, spending or healing stream is available in the adventure profile.
- `SelectedReserveSkill` is the active character's source skill definition ID, or None. It is display metadata, not permission to cast. Only `GetControls()` supplies actions; send `Activate(revision, command)`. No new intents or placeholder actions. Keep tutorial and nearby interaction on their existing controls.

## Evidence and outstanding integration

Read `Z:/WSW/spirit-codex/src/domain/exploration/exploration_state.gd` (`HUD_FEATURES`, `is_hud_unlocked`), `src/views/world/exploration_hud_view.gd` (`_sync_hud_features`, `_render_team`, `_render_player`), and `src/viewmodels/{player_vm,team_vm}.gd` (new-game baselines and cell grants). `data/data_assets/progression/skill_defs.json` associates the three UE-selectable leads with their reserve definitions. Godot has a saved feature list; it does not use a blanket post-tutorial gate.

`SCAdventureMode::Present` reads positive committed ledger balances `hud.unlock.<id>` independently. These are a new UE input convention, not existing quest rewards: no current adventure writer grants all eight. Existing Party (recruit) and Inventory (pickup or victory) milestones remain additive for compatibility. The default profile is not seeded. Full unlock requires an integration-owned disposable profile with the eight balances or a gameplay grant writer. The producer does not implement the minimap, clock, cast action, party formation editor or resource mutations.

Changed `Private/UI/Gameplay/SCGameplayViewModel.h` and `Private/Game/Adventure/SCAdventureMode.cpp` under `Source/UESpiritCodex`. Source inspection only; no compile, automated gameplay test, screenshot, editor launch or save access. Shared project generation and metadata check not run (no exit codes); integration owner should run those sequentially. Neither the previous teaching capture nor this contract verifies the fully unlocked runtime frame.
