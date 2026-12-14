# Adventure persistence handover

## Delivered in shared source

- `Private/Data/Persistence/{SCPersistenceTypes,SCPersistenceCodec,SCSaveSlotStore}` (under `Source/UESpiritCodex`): optional `adventure` v1 binary block. Existing world/resources manifests remain supported. Digest, byte limit, version, and immutable commit publication use the existing repository. All three blocks precede the manifest write.
- `Private/Game/Adventure/SCAdventureCoordinator.{h,cpp}`: owns the slot head, stages candidates, verifies tutorial/route, roster, encounter and reward consistency before replacing live state. The fixed level-one `quiet_lookout.victory` event commits clearance, receipt ID, 120 experience and 60 gold together. The award uses the source Balanced level-one requirement (200), normal monster ratio (0.6) and gold ratio (0.5). No per-character leveling is implied.
- `Private/Game/Adventure/SCAdventureMode.{h,cpp}`: title probes the native Adventure slot and re-reads on Continue. New and Continue project committed progress and position; tap, checkpoint, pickup, quiet recruit and victory are save boundaries. Party projects CH_0003 after recruitment; inventory projects balances. Continuous movement and unfinished duels are not saved.
- `Private/Tests/Persistence/SCAdventureJourney.cpp`: production coordinator/store and battle session; new GUID transient root for each run, never the default player root.

## Verification

Built a source/config/content copy at `Z:/SCAdventurePersistence-Pq6EBN` with UE 5.9 `Build.bat UESpiritCodexEditor Win64 Development -Project=Z:/SCAdventurePersistence-Pq6EBN/UESpiritCodex.uproject -NoHotReloadFromIDE -NoLiveCoding -WaitMutex`. `build.log`: 63/63 actions, `Result: Succeeded`. No shared project build or editor reload.

Ran `UnrealEditor-Cmd.exe` against that copy with `-Unattended -NullRHI -NoSound -NoLiveCoding "-ExecCmds=Automation RunTests SpiritCodex.Adventure.PersistenceJourney" "-TestExit=Automation Test Queue Empty"`. `journey.log`: injected adventure-block write failed as intended; a separate reader saw no clearance or gold. Retry succeeded. After the original coordinator was destroyed, a fresh coordinator read the slot, restored position, nine taps, CH_0003 and clearance, rejected another award, and reported gold 60 and experience 120. Controller result: `Result={Success} Name={PersistenceJourney}`, one test performed. Startup log includes `Condition failed` diagnostics before the test; no claim that the entire editor log is clean.

## Outstanding

- The regression reopens a real file-backed slot in-process. No two-process relaunch, rendered title interaction, route traversal, packaging or device validation performed.
- One profile, recruit and lookout event only. No chest receipt, multi-encounter settlement, per-character XP application, mid-battle resume, or UI for save I/O failures. On victory publication failure the mode returns to title; Continue resumes the previous committed state.
- Existing two-block compatibility follows the manifest reader; no broad persistence suite rerun in this pass.
