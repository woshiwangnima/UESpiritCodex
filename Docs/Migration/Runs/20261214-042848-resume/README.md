# Anchor-room integration verification

`UESpiritCodexEditor Win64 Development` (UE 5.9): rebuild succeeded. The first build failed with MSVC C4459 because the fixture's `Slot` constant collided with an engine parameter. The only source edit was renaming it to `AnchorRoomSaveSlot` in `Source/UESpiritCodex/Private/Game/AnchorRoom/SCAnchorRoomGameMode.cpp`; the save-slot value remains `dev_anchor_room`.

Separate `UnrealEditor-Cmd -NullRHI -unattended` runs used `-ExecCmds="Automation RunTests <suite>"` and `-TestExit="Automation Test Queue Empty"`. Both processes exited 0; counts below are from automation completion records.

| Suite | Found | Passed | Failed |
|---|---:|---:|---:|
| SC.Domain | 43 | 43 | 0 |
| SC.Integration | 15 | 13 | 2 |

Failed assertions in `SC.Integration.Persistence` (locations reported in `SCPersistenceTests.cpp`):

- `DebugGmAndPathGates` (432): both `UNC persistence roots are rejected` and `Rejected UNC root cannot publish` expected false, got true.
- `ResourceLedgerReceiptsAreIdempotent` (257, 258): debit before/after expected 500/340, got 0/1.

[Raw logs](../../../../Saved/Logs/20261214-042848-resume/): `build.log` (initial failure), `rebuild.log`, `SC.Domain.log`, `SC.Integration.log`, and each suite's `-console.log`. Tests and persistence implementation were not changed. No interactive anchor-room playthrough was performed.

## Persistence fixes and verification

- `SCSaveSlotStore.cpp`: detect the UNC prefix on the supplied path before normalization removes duplicate slashes. The original `DebugGmAndPathGates` assertions for root validity and publish rejection are unchanged.
- `SCPersistenceTests.cpp`: the ledger emits changes sorted by resource ID, so index 1 identified the ticket credit (0 to 1). `ResourceLedgerReceiptsAreIdempotent` now requires the `gacha_currency` entry and checks its original debit expectations (500 to 340). Ledger behavior and replay checks are unchanged.

[Editor build log](../../../../Saved/Logs/20261214-042848-resume/persistence-build.log): `UESpiritCodexEditor Win64 Development` succeeded. Each filter ran in a separate unattended `UnrealEditor-Cmd -NullRHI` process and exited 0. Counts are from automation completion records.

| Filter (automation log) | Passed | Failed |
|---|---:|---:|
| [SC.Domain](../../../../Saved/Logs/20261214-042848-resume/persistence-SC.Domain.log) | 43 | 0 |
| [SC.Integration](../../../../Saved/Logs/20261214-042848-resume/persistence-SC.Integration.log) | 15 | 0 |

Both previously failing persistence tests passed. Console captures are alongside the automation logs with the `-console.log` suffix. No existing processes were closed.
