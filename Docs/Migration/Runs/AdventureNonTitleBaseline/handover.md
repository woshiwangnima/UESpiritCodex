# Adventure non-title baseline

Isolated Windows project: `Z:/SCNonTitle-D7ZPrC`. Copied Config, Content, Source and the uproject; no Saved directory or user profile was copied. The shared editor was not used.

## Observed evidence

- UE 5.9 Win64 Development Editor build succeeded (`Z:/SCNonTitle-D7ZPrC/build.log`).
- UnrealEditor-Cmd, unattended, NullRHI: `SC.UI.Gameplay.Intents` and `SpiritCodex.Adventure.PersistenceJourney` both logged `Result={Success}` (`Z:/SCNonTitle-D7ZPrC/tests.log`). These tests establish the pre-change baseline only.
- `SCGameplayView.cpp`: RebuildWidget creates the scroll and column hierarchy; Refresh constructs labels and buttons. The source is not a Designer page implementation.

## Acceptance matrix

| Page | Current evidence | Missing runtime evidence from L_Prologue |
|---|---|---|
| WorldHUD | Native renderer, world controls and party rows in source | Loaded WBP class, Shot ShowUI, interaction and focus after menu return |
| Battle | Skill controls in view model | Loaded WBP class, Shot ShowUI, actual skill and target selection |
| Party | Party controls in view model | Loaded WBP class, Shot ShowUI, member click and Back |
| Inventory/Warp | Inventory controls in view model | Loaded WBP class, Shot ShowUI, item/warp click and Back |

No page migration, per-player layer root, verified art import, solution comparison or visual acceptance was delivered by this baseline run. Do not infer Godot system parity from presence of a control or a passing intent test.
