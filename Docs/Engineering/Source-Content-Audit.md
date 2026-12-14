# Source and Content audit (UE 5.9, Windows)

Disk snapshot of `Z:/Unreal Projects/UESpiritCodex`. No `.git` here or in ancestors (`git rev-parse` failed). Tracked counts, pre-existing edits and tracking of new manifests **unknown**, not zero. No history operations. At integration compare `git ls-files -- Source Content` with disk and stage intended source/docs/manifests, not generated IDE files.

| Module files (headers / cpp) | Before | After |
|---|---:|---:|
| Public | 0 / 0 | 1 / 0 |
| Private | 43 / 57 | 52 / 58 |
| Module root | 1 / 1 | 0 / 0 |
| Total | 44 / 58 | 53 / 58 |

Both snapshots also have two private `.inl`, two target rules and one module rule. Count includes the migration-produced `Private/Data/Definitions/SCProgressionDefinitions.generated.cpp` under Source; not UHT output. Intermediate UHT products do not count as project source.

**Enum definitions:** unchanged 21 = one Blueprint UENUM + 20 native; one additional opaque declaration (`SCAnchorRoomGameMode.h:10`), no cpp definitions. Public `Enums/ExplorationPlayer/SCOrdinaryMove.h` contains only the reflected contract. UHT emits `UESPIRITCODEX_NON_ATTRIBUTED_API` for its StaticEnum specialization (verified isolated generated header); enum values need no DLL export annotation. Private/Enums holds 19 definitions: BattleSession 1, Coop 3, Gameplay UI 2, Persistence 1, Progression 2, Rest 2, TurnCombat 8. The remaining native IO-operation type stays with the private backend. Names, values and module unchanged. Combat includes now resolve via Enums/TurnCombat. Moved module entry and its private include into Private; retained rules at root. Build.cs:12-14 exposes Core/CoreUObject only; Engine, input, GAS and UI dependencies remain implementation details.

**Content:** before: no files in Content; Collections and Developers/Administrator/Collections are not project assets. After: 0 `.umap`, 0 `.uasset`, 22 Markdown files (root manifest plus 21 leaf package manifests). [Naming and ownership](../../Content/SpiritCodex/README.md). Config/DefaultEngine.ini:4 selects `/Engine/Maps/Templates/OpenWorld`, not a `/Game` map. No project-disk package found under Saved or Intermediate either. Cache, engine templates and runtime-created objects are not authored Content. No editor operation; cannot inventory unsaved packages. No other content directory changed.

## Review findings

- Medium, open: `Private/Game/Adventure/SCAdventureMode.cpp:27` adds the gameplay view directly to the viewport. Standards §2 assigns screen activation, focus and modal input to navigation; CommonUI/CommonInput are not declared by this project descriptor. Do not infer controller navigation or modal isolation from passing intent tests.
- Medium, open: `Private/Domain/Warp/SCWarp.h:3` imports Data/Persistence types. Domain now depends on the storage representation, opposite the intended adapter direction (Standards §3). Separate a domain snapshot and map it in persistence in a behavior-tested change.
- Low, fixed: the reflected move declaration was embedded at `SCExplorationPlayer.h:22` beside attributes, ASC owners and a test mode. Publishing that header would expose GAS dependencies. Extracted just the enum. Blueprint-visible classes are not automatically public C++ APIs.
- Low, fixed: the original module rules lines 12-14 propagated Engine/input to consumers; the loose module pair served only module startup. No new public implementation headers.

## On-demand project sync

Windows, matching UE 5.9 and installed VS 2026 toolchain. From project root in PowerShell:

```powershell
py Tools/Engineering/check_projects.py
$ubt = 'Z:\Epic Games\UE_5.9\Engine\Binaries\DotNET\UnrealBuildTool\UnrealBuildTool.exe'
& $ubt -ProjectFiles "-Project=$((Resolve-Path UESpiritCodex.uproject).Path)" -Game -Engine -2026
if ($LASTEXITCODE -ne 0) { throw 'Project generation failed' }
py Tools/Engineering/check_projects.py
```

Run the check after adding/moving/removing files; refresh for any source, rules, plugin or module change, then recheck. Never add source only via a VS solution, edit generated XML or regenerate the `.uproject` (authored input). Coordinate one generator at a time, back up any locally customized generated companions before refresh. No editor shutdown, DLL build, cleanup, or watcher. Build/test separately. UBT's `VCProjectFileGenerator.cs:781-787` emits both formats with write-if-changed; solutions list projects, not individual headers.

All four solutions existed before. Live `-2022` attempt failed (toolchain unavailable); `-2026` succeeded. Main `.sln`/`.slnx` retained SHA-256 prefixes `52e1012d4ce9fbb2` / `f2306cf612de61e4`; descriptor `c595bef1a4ecb286` unchanged. Game vcxproj and filters have exactly all 116 Source paths, including moved private module and new public enum; compile include metadata contains Private and Public. Both main formats reference the same 60 existing projects; both automation formats the same 55 existing projects. Automation `.slnx` unchanged (`3a29827b1be1c115`); automation `.sln` was rewritten (`0a208ef648df419d` to `11e0c6914b6301f6`), so companion byte identity is **not** claimed. No before hashes of individual tool projects; verified referenced files exist, not historical byte equality.

## Opt-in ongoing project sync

From the project root in a Windows PowerShell terminal:

```powershell
py Tools/Engineering/watch_projects.py
```

Keep the terminal open; Ctrl+C stops it. No service, scheduled task or startup hook is installed. Use `--dry-run` to print batches without running UBT or the checker; `--ubt 'D:\path\to\UnrealBuildTool.exe'` overrides the audited engine location. Start from checked, current outputs: startup takes a baseline, not a catch-up pass. Use the on-demand procedure above for changes made while stopped.

Every 0.5 seconds the watcher compares file names under project and plugin Source trees, and contents of Build.cs/Target.cs rules, the project descriptor and project-local plugin descriptors. Ordinary source edits and timestamp-only saves do not regenerate. After 1.5 quiet seconds, one synchronous `-ProjectFiles -Game -Engine -2026` pass updates both solution formats, then `check_projects.py` checks project/filters and paired solutions. Solution outputs and Intermediate/Binaries/.vs are not inputs. The watcher never writes the descriptor; edit it manually only for a genuine project change.

An OS byte-range lock under `Intermediate/ProjectFiles/watch_projects.lock` rejects a second watcher (including dry-run). The OS releases it on exit; the empty file may remain. Do not delete it while watching. Stop the watcher before manual/IDE generation: external tools do not honor this watcher lock. Errors from scanning, UBT or verification appear in the terminal and stop sync with a nonzero status. After a failure or an interrupted generation, fix the cause, run on-demand generation and verification, then restart.

Validation performed for this addition (project root):

- `py -B Tools/Engineering/test_watch_projects.py`: passed, one Windows temp-fixture test using the real scanner/lock and a simulated polling clock. A rename, plugin source add, and content edits to both rules and both descriptor types coalesced into one batch; later removal produced one more. Source content edits and solution/cache/generated output writes produced none. Second lock acquisition failed as expected; dry-run launched no subprocess.
- `py Tools/Engineering/check_projects.py`: passed on existing live outputs, 116 Source items in both project and filters, both module include roots present, paired solution membership 60 main / 55 automation. No fresh live UBT run, build or editor session for this watcher change; no watcher left running.

## Build evidence and limits

Fresh `Z:/SCAudit-WKzF7w` containing Source, Config, Content and descriptor, no copied DLLs or Intermediate. `UESpiritCodexEditor Win64 Development -NoHotReloadFromIDE -NoLiveCoding -WaitMutex` succeeded (64 actions, `build.log`). `UnrealEditor-Cmd` in that copy, unattended NullRHI, `Automation RunTests SC.+SpiritCodex.` until queue empty: `tests.log` records 232 successes, 66 with SC./SpiritCodex. project paths. Broad filter includes engine tests. No live project DLL rebuild. No PIE, cook, packaged build, external native consumer build or unsaved editor-state verification. Project generation warned about skipped non-Windows SDKs, newer-than-preferred MSVC and Fab plugin metadata.
