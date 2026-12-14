# Startup diagnostics | installed UE 5.9 | 2026-12-14

## Project change and verification

`Config/DefaultGame.ini` adds `/Game/SpiritCodex/World/Effects/Cues` under `[/Script/GameplayAbilities.AbilitySystemGlobals]`. This is the existing (currently empty) cue directory designated by `Docs/Engineering/Standards/Content-Layout.md`. World owns GAS; TurnCombat presentation and shared Niagara assets are not cue libraries. A case-insensitive search of Source/Config found no prior cue references; a binary-inclusive search across Content found no GameplayCue references (26 .uasset/.umap packages). The before/after runtime cue maps show no mapped project cue lost. Add an explicit root if a future feature actually owns cues elsewhere.

`AbilitySystemGlobals.cpp:181` merges configured path sources; at :646 an empty effective list triggers the whole-/Game fallback. The editor need not instantiate the manager at the exact moment of launch: the shared log recorded the warning at line 2810, later than the frame-zero smoke tests. Both isolated runs explicitly executed `GameplayCue.PrintGameplayCueNotifyMap` to exercise initialization. Both printed `Processing InitializeRuntimeObjectLibrary` and `GameplayCue.Test -> index not found`; the latter is an unmapped engine test tag (`GameplayEffectTests.cpp:33`), already present with all of /Game searchable.

Raw local evidence: `Z:/SCStartup-oAgOzR/{before,after,diag,en,struct}.log`. Copies of current Config, Content, Source, Binaries and uproject, no copied Saved folder; separate fresh `-UserDir` per launch. Editor command: `UnrealEditor-Cmd.exe <copy.uproject> -unattended -NullRHI -NoLiveCoding -UserDir=<fresh> -abslog=<log> -ExecCmds="GameplayCue.PrintGameplayCueNotifyMap,QUIT_EDITOR"`. Baseline used `quit`, which did not close the editor before the runner timeout; compare through the map dump, not by uptime.

| Exact observation (through cue map dump) | Before | After |
|---|---:|---:|
| No GameplayCueNotifyPaths | 1 | 0 |
| LogAutomationTest: Error: Condition failed | 13 | 13 |
| serialize Var v-1: NOT FOUND for None | 1 | 1 |
| GameplayCue.Test -> index not found | 1 | 1 |
| LogHttp warning lines containing generate_204 | 0 | 0 |

Across the *full* unequal-duration logs there were 11 vs 0 HTTP URL warning lines, including retries, not 11 distinct probes. This is not an HTTP fix. Post-change run exited normally. Main project: official UBT `-ProjectFiles -Project=<main.uproject> -Game -Engine -2026` exit 0; `py -3 Tools/Engineering/check_projects.py` exit 0 (60 main and 55 automation projects in both formats, 160 source items).

## Engine startup smoke tests: 13 errors, three tests

Shared log lines 1916-1928 reproduce exactly in the isolated editor. `LaunchEngineLoop.cpp:4528` runs `RunSmokeTests`; `Core/Private/Misc/AutomationTest.cpp:578-600` runs the filtered tests and dumps collected results. `DumpAutomationTestExecutionInfo` (:1385-1398) prints each test name at Log level followed by its recorded errors at Error level. `Core/Public/Misc/LowLevelTestAdapter.h:135` turns a failed `CHECK` into `AddError("Condition failed")` without the predicate. This is a result dump, not 13 successive failures in the preceding serializer.

A third isolated launch with only `-LogCmds="LogAutomationTest VeryVerbose"` added for visibility exposed the group headers (`diag.log:2063,2071,2103`):

| Test | Failed CHECKs | Installed Core/Tests source |
|---|---:|---|
| FUnifiedErrorTest_CreateErrorMessage | 7 | Experimental/UnifiedError/UnifiedErrorTests.cpp:480; all seven compare rendered FText to English literals |
| FUnifiedErrorTest_CreateErrorMessageWithContext | 4 | same file :513; four English string comparisons |
| FStructuredLogFormatTest | 2 | Logging/StructuredLogFormatTest.cpp:22; formatted output comparisons, individual two predicates not captured |

`diag.log:1797` shows actual translated error text. Changing only the process culture to English for a fresh diagnostic launch (`-culture=en`, `en.log:2050,2051,2079`) gave Success for all three and zero generic errors; TextureGraph still warned once. Strong evidence of culture-sensitive engine tests, not a reason to change project or user locale. No engine patch or filtering applied.

## TextureGraph: a separate passing test

`struct.log:2514,2521,2525,2526`: after startup, `Automation RunTests UObject.Class FindUndeclaredObjectReferencesInStructSerializers` selected exactly one test, emitted the same warning inside that test and completed with Success. The test is registered as SmokeFilter in `CoreUObject/Private/UObject/Class.cpp:4890`; its helper serializes temporary struct memory via `Struct->SerializeItem` (:4838). TextureGraph `Public/TG_GraphEvaluation.h:15-43` registers a native serializer for `FVarArgument` that calls `Var.Serialize(Ar, FTG_Id(), Argument)`. `Private/TG_Var.cpp:811-834` looks up a persistent self-var's CPP type in `DefaultArchiveSerializers`; no entry for `None` takes the warning branch. `LogHead()` (:216) prefixes the ID with `v`; `v-1` is an unset ID, not an archive version. High confidence in the temporary/default struct path from the isolated named reproduction and matching source; no native stack captured. No project asset is named or implicated.

## generate_204: editor Home Screen, not a project plugin

`Engine/Source/Editor/MainFrame/Private/HomeScreen/SHomeScreen.cpp:86,940-967,1172-1201`: widget construction starts the connectivity timer; `CheckInternetConnection` creates a retry request with limit 3 and relative timeout 3 seconds, sets the literal Google URL and GET verb, and processes it. Timer interval is 5 seconds with less frequent retries while disconnected (`SHomeScreen.h:195`). `MainFrameModule.cpp:55` registers read-only config CVar `HomeScreen.EnableHomeScreen` (default true), a control for the entire Home Panel, not an endpoint setting. The URL is hard-coded at this call site. `LogHttp` reports transport outcomes; it is not the initiating feature. Network failure itself was not repaired or attributed to any particular proxy/certificate. No Engine, plugin, MCP, SSL, network or real-save changes; shared editor was not restarted.
