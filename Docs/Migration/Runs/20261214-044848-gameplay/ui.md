# Gameplay UI handoff

Originals (read only): Godot `Z:/WSW/spirit-codex/src/views/menu/title_view.gd` emits new/load requests; `src/views/combat/widgets/battle_action_bar.gd` consumes domain availability and emits skill IDs. `src/viewmodels/team_vm.gd` shares party summaries with HUD; `src/viewmodels/inventory_vm.gd` is the inventory reference. UE references: AGENTS.md, Docs/Engineering architecture, standards, presentation and delivery guidance; Private/UI/{Widgets/SCWorldClockView,ViewModels/SCWorldClockViewModel}.{h,cpp} and module Build.cs. No originals modified.

New files under `Source/UESpiritCodex/Private`: `UI/Gameplay/SCGameplayViewModel.{h,cpp}`, `UI/Gameplay/SCGameplayView.{h,cpp}`, `Tests/GameplayUI/SCGameplayViewTests.cpp`.

## Coordinator integration

1. On the game thread create a `USCGameplayViewModel` per player/session and `CreateWidget<USCGameplayView>(OwningPlayer)`. Bind the single-cast `OnRequested`, call `SetPresentation(VM, ExistingClockVM)` and mount the view in the player's navigation root. Without a supplied clock VM the clock is hidden. Host owns page transitions, input/focus and teardown.
2. Push `Present(FSCGameplaySnapshot)` on activation and committed changes. Title: heading/status and native slot availability. World: location, interaction caption, HUD unlock, shared party summaries. Party/inventory: ordered unique nonempty business IDs, localized label and detail (level/HP, quantity/equipment), availability. Battle: turn/actor in heading/status, skills with availability/reasons, legal target rows per skill. Non-targeted skills submit without target. No fabricated roster or save data.
3. `OnRequested(FSCGameplayCommand)` routes NewGame/Continue to session/persistence, party/inventory/back to navigation, interaction/member/item to their handlers. SubmitSkill carries skill and target IDs. Coordinator must revalidate turn, actor, authority and target. For asynchronous requests disable input until resolution; delivery is not commit. Each replacement snapshot invalidates old controls and cancels aim. Release bindings on session change.
4. Requires existing UMG, Slate and ModelViewViewModel modules. Native buttons render without widget assets, mouse or touch via tap skill then tap target. Clock receives its existing FieldNotify stream; other changes push via native VM notification. No UI tick, foreign save import, zodiac content or authoritative gameplay state.

## Commands and verification

`pwd`, `ls`, `rg --files`, `rg -n` for inspection; scoped writes for implementation. Attempted `apply_patch` for test/report: command unavailable, no changes; used scoped file writes instead. Added `SC.UI.Gameplay.Intents`: gated Continue, targeting without submission, injected label, native OnClicked dispatch and stale turn rejection. Test not executed. No build, PIE, shared editor or process operations.

Integrator: perform one serialized UHT/editor build then `Automation RunTests SC.UI.Gameplay` in an isolated test process. Verify new/continue through actual coordinator, injected HUD and clock, panel return, click/tap skill and target on desktop/device. CommonUI routing/focus, full slot selection, drag aiming, inventory virtualization, safe area, device touch, packaging and visuals not verified. Current list refresh rebuilds rows; UI does not install itself in a game mode or own an input lease.
