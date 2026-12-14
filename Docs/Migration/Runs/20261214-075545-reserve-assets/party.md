# Exploration: right-hand party rows

Source root: `Z:/WSW/spirit-codex` (engineering baseline records `987c87d5a0298ba64bef40f56f95c486b1f2f1ea`; inspected working files, not a runtime capture).

## Godot reference

`src/views/world/exploration_hud_view.gd` builds `HudTeamPanel`, gates it on `team_panel` and passes the team snapshot plus key-hint visibility. `src/views/world/widgets/team_side_panel.gd` renders `slots` in formation order, reusing cards and resizing at the tail (spacing 8). `src/views/world/widgets/team_member_card.gd` distinguishes locked, empty and occupied slots. Occupied cards show name and level, active styling, key hint, initial in an ultimate gauge, then HP and ultimate bars (height 6, clamped ratios, not percentages printed on the bars). `src/views/world/widgets/hud_style.gd`: HP RGB (.93,.36,.40), energy (.40,.78,1), special (.78,.50,1).

`src/viewmodels/character_progression_vm.gd::character_brief` supplies character progression and resource definition fields. `src/viewmodels/team_vm.gd` joins the brief to `src/domain/team/team_state.gd` by character ID: level, hp/max_hp and gauge/gauge_max. Empty or `energy` resource ID gives kind `energy`; other IDs give `special`. Positive template `ultimate_resource_max` overrides `data/data_assets/team/team_rules.json` (`energy_max` 120, `special_resource_max` 100). Neither maximum implies current charge.

| Character ID | `data/data_assets/progression/character_templates.json` display name | Ultimate gauge |
|---|---|---|
| CH_0003 | 岩鳞 | energy, 120 |
| CH_0004 | 砾砗磲 | special, `tectonic_pearl`, 18 |
| CH_0001 | 熵痕（示例） | energy, 120 |
| CH_0002 | 磐守（示例） | energy, 120 |

## UE handoff

`ASCAdventureMode::Present` currently publishes template ID, serial and active flag in `FSCGameplaySnapshot::Exploration.Members`. No owned-character level, current/max HP or ultimate charge is joined there, including in the development preview. World health cells and reserve points are unrelated. The changed `PartyRow0` through `PartyRow3` in the existing view show level, HP and ultimate gauge on two lines; missing data reads `不可用`. A known zero is 0%, not missing. Negative/overcap ratios clamp; nonfinite operands or a nonpositive maximum are unavailable. This text view is usable with the current single-label card tree; it is not visual parity with the Godot bars or gauge emblem.

Integration owner: in `Source/UESpiritCodex/Private/Game/Adventure/SCAdventureMode.cpp`, when assembling each deployed slot, resolve its actual instance (not the first character sharing a template). Pass its `FSCRecruitSnapshot::Character` from the owning party/progression service to `FSCExplorationMember::ProjectProgression`; the adapter checks template and projects level. `Private/Domain/PartyLoadout/SCPartyLoadout.h` exposes `ReadRoster`, but that account is not the live adventure coordinator snapshot. Do not create a second account in the view. Supply optional `HP`, `MaxHP`, `Gauge`, `MaxGauge` from committed exploration member state when available and publish on changes. Do not use battle defaults, base HP, or a template cap as current. Current adventure rows thus remain unavailable for these fields until integration. The view retains the existing short display names and four authored cards rather than synthesizing locked or empty slots.

## Exact write-set

- `Source/UESpiritCodex/Private/UI/Gameplay/SCGameplayViewModel.h`
- `Source/UESpiritCodex/Private/UI/Gameplay/SCGameplayViewModel.cpp`
- `Source/UESpiritCodex/Private/UI/Gameplay/SCGameplayView.cpp`
- `Docs/Migration/Runs/20261214-075545-reserve-assets/party.md`

## Verification and capture still required

Static inspection only. No project regeneration, build, PIE, editor operation, package or device check in this run. Integration owner should run the serial project sync/check and build before capture. No player-save evidence used. Capture both engines with isolated temporary profiles and record slot order, instance, level, raw current/max values, active slot, resolution and build. Compare missing values vs a real zero, half and full regular energy (0/120, 60/120, 120/120), special charge 9/18 and a damaged member; switch active slot and verify no stale values after reopening. Include locked/empty source slots and a narrow Android safe-area capture to check clipping of the second line. A full-HUD preview screenshot verifies layout only, not a live vitals feed. Source-style bars and emblem require coordinated changes to `Source/SCTitleEditor/Private/WorldHudAuthor.inl` and the authored WorldHUD widget; neither was edited here.
