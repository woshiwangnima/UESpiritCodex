# Standalone anchor-room fixture

Launch URL (Development Editor, standalone `-game`):

```text
UnrealEditor.exe UESpiritCodex.uproject "/Engine/Maps/Entry?game=/Script/UESpiritCodex.SCAnchorRoomGameMode" -game -log
```

## Changes

- Added `Source/UESpiritCodex/Private/Game/AnchorRoom/SCAnchorRoomGameMode.h` and `.cpp`: reflected game mode, fixture player controller and native text-marker actor. The mode supplies a runtime player start at the origin and the engine flying default pawn. The marker is at (160,0,45); range is a 250 cm 3D center-to-center query against the possessed pawn at command time. The fixture is not a production player, GAS implementation, or shared map. No defaults, config, module files or assets changed.
- Development/Debug standalone local controller opens fixed slot `dev_anchor_room` under `Saved/Developer/AnchorRoom`, separate from the default persistence root. Only startup and `NotFound` permit initial creation. Reload reads from disk into a fresh facade; validates fixture world, rebuilds the clock and remaining cooldowns, and configures `USCWorldRestSubsystem` with `FSCNativeAnchorRestSaveAdapter`. A failed read is not a new game.
- Console commands: `AnchorProximity` reports range and committed activation; `AnchorActivate` commits the anchor ID on a candidate; `AnchorDawn` and `AnchorDusk` request rest through the subsystem. `AnchorReload` reopens the fixed slot without creating it. The clock is the existing `USCWorldClockView` and its MVVM model, refreshed from the subsystem after session initialization or successful rest. Activation has no separate runtime flag. IO errors and rest rejections are reported, not treated as commits.

## Verification and outstanding tests

Source-level inspection only: checked command calls and result handling against the existing persistence, rest and widget APIs. No UHT, compilation, editor launch, gameplay or automation run. Launch URL is a test instruction, not a recorded pass.

1. Build Development Editor with UHT, then launch the URL above in a fresh process. With an unused fixture slot, expect a possessed flying pawn, visible marker, `08:00` widget, and an inactive anchor. Check console output with `AnchorProximity` after possession.
2. Attempt `AnchorDusk` before activation; expect rejection and unchanged clock. Fly away using default pawn controls, query proximity, attempt activation; verify no activated ID on reload. Return within range, activate twice and verify only the first activation publishes a commit.
3. Rest at dusk: expect `17:00`. Fly beyond range and try dawn; expect no time change. Return and rest at dawn: expect `05:00` next day. Reload, then quit and relaunch; verify the same total minutes, displayed time and activation. Check that the production save root was not written.
4. Deny writes to the disposable fixture store while still allowing reads. Exercise activation on an inactive fixture and rest on an active one. Expect failure messages, no optimistic activation/time changes and the previous state after reload. Restore permissions. Separately test unreadable manifests and the store's last-good fallback; failed explicit reload must neither create a slot nor update the HUD.
5. Verify the mode does not initialize the fixture for a network client/listen server, and that launching normally leaves the project's existing game mode/map in control.

Limitations: single local player and process; do not run concurrent writers against this slot. No production navigation, encounter flags, multiplayer, or autonomous world tick. The clock API can advance from day-one 08:00 but cannot restore earlier timestamps; the fixture rejects those. No detach-only rest-adapter API exists on the subsystem: use a dedicated standalone process, not travel from this fixture into a production session. Engine Entry visibility, default flight input, widget layout and actual IO rollback still require the runtime checks above.
