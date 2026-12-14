# Prologue art and battle acceptance

In a fresh `Z:/SCPrologue-vwwH0c` copy of Source, Config, Content and the uproject (no Saved directory copied), built UE 5.9 Win64 Development Editor. Started `/Game/SpiritCodex/World/Maps/L_Prologue -game -windowed -ResX=960 -ResY=540`. New Game used the disposable project's `Saved/Persistence/V1` adventure slot. Only the test copy of SCAdventureMode.cpp staged nine taps, saved progress and recruited at the existing Lookout position; its only other modification logged input skill and target. Normal proximity check, battle widget, duel and settlement ran unchanged. Not an acceptance of traversal or recruitment input.

| Shot ShowUI | Observed |
|---|---|
| [Battle](ScreenShot00000.png) | `/Game/SpiritCodex/UI/Gameplay/WBP_Battle.WBP_Battle_C` mounted. HP 160, Slime 40, Earth 3. |
| [Target](ScreenShot00001.png) | Clicked Attack, then the first target button. Caption appeared blank; Cancel visible. Target identity verified by command log, not by a readable label. |
| [After first attack](ScreenShot00002.png) | `SK_YL_BA` on `slime_small`; HP 156, Slime 34, Earth 4. |
| [Victory](ScreenShot00003.png) | Seven attack submissions total. WorldHUD remounted and displayed **Lookout defeated**. Round shield visible just left of the pawn. |

[Runtime log excerpt](battle.log). No claim for guard/cancel input, reload, packaged build, network or touch.

## Asset provenance

`https://kenney.nl/assets/tiny-town` returned [403 Forbidden](upstream/kenney-403.html). Fallback: Godot Engine's upstream demo repository pinned to `64e8cd6dd1495acf1dfa1461d632b9b18abeab0e`. Raw URL base: `https://raw.githubusercontent.com/godotengine/godot-demo-projects/64e8cd6dd1495acf1dfa1461d632b9b18abeab0e/`. Append these exact paths:

- `mobile/android_iap/assets/kenney_scribble-platformer/PNG/Default/item_shieldRound.png`: 64x64 shield by Kenney, from Scribble Platformer.
- `mobile/android_iap/assets/kenney_scribble-platformer/License.txt`: [pack-specific CC0 notice](upstream/Kenney-License.txt). [CC0 legal text](upstream/CC0-1.0.txt) from `https://creativecommons.org/publicdomain/zero/1.0/legalcode.txt`.
- `2d/screen_space_shaders/shaders/pixelize.gdshader`: inspected as text only. Godot demo software [MIT notice](upstream/Godot-License.md) from `LICENSE.md`, copyright Godot Engine contributors, Juan Linietsky and Ariel Manzur. Screen-space quantization would affect the entire scene rather than just the marker. Not ported or imported. No downloaded scripts executed.

[Local import script](import_marker.py) loaded the copied level, imported the PNG as a texture, connected RGB and alpha to a two-sided unlit masked material, and assigned it to a non-colliding plane named `Lookout shield marker`. [Editor commandlet log](import.log): zero errors/warnings. Render validation used the saved map in the isolated game window, not a thumbnail.

## Published paths and integrity

- `Content/SpiritCodex/World/Maps/L_Prologue.umap` (edited existing map; source and initial copy SHA-256 both `c991b66eeb95a36cf825d455ad53d042b51f2f48fca187af60a63d148f88fec2`, rechecked shared source immediately before publication).
- `Content/SpiritCodex/World/Maps/Prologue/Lookout/T_LookoutShield.uasset` and `M_LookoutShield.uasset` in the same newly created folder. Checked folder absent before publication.
- `Docs/Migration/Replication-Status.md`: Fight a lookout row.
- `Docs/Migration/Runs/PrologueArtBattle/`: this handover, four captures, `battle.log`, `import.log`, `import_marker.py`, `sha256.txt`, and `upstream/` evidence. [SHA-256 manifest](sha256.txt) lists individual upstream files, published packages and screenshots; checked against the shared files after copying. No shared code, saves, editor settings, or widget assets published. Existing editor not closed or reloaded.
