# Adventure integration handover, 2026-12-14 05:04:56 local

Only runtime edit: `Source/UESpiritCodex/Private/World/ExplorationPlayer/SCExplorationPlayer.cpp`. Renamed the replication parameter and Super argument to OutLifetimeProps and the constructor's local mesh finder to BodyAsset. SHA-256 in both shared checkout and isolated build input: `0f0baa96bf20508fca439670ed71cad8b36479503ef08f02798c1ead46678cc9`.

Fresh build root `Z:/SCJourney-pjm7fW` contained copies of Source, Config, Content and the uproject; no shared Saved, Intermediate or Binaries were copied. UESpiritCodexEditor Win64 Development with -WaitMutex -NoHotReloadFromIDE linked successfully (`build.log`, Result: Succeeded). No shared editor shutdown or real-save operation.

`suite.log` at the build root: UnrealEditor-Cmd, NullRHI, `Automation RunTests SC.Domain+SC.Integration+SC.UI+SpiritCodex`, TestExit on queue empty. 64 Success records and 64 performed: 43 Domain, 16 Integration, 1 SC.UI.Gameplay.Intents, 4 SpiritCodex (Duel, ProfileAndBinding, SourceRules, AvatarAndUnlocks). No new journey test ran.

Adventure still initializes transient FProgress on New, creates the duel on proximity, and only sets bWon on victory. Present does not enable Continue. Party, persistence and ledger tests do not demonstrate Adventure uses those APIs. No new MVVM binding, recruit flow, reward publication, durable Adventure snapshot or restart restoration was delivered here. Next: wire host victory, encounter receipt and profile changes into one atomic publication; drive the actual VM and mode in a temporary project and verify a second process restores location, unlocks, roster and credits without granting again. No manual or packaged play evidence.
