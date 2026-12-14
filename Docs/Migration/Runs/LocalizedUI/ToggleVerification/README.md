# Title language toggle: Windows standalone verification

UE 5.9 Win64 Development Editor, `-game`, production L_Prologue and WBP_Title, 960×540. Only Source, Config, Content and the uproject were copied to `Z:/SCToggle-5vvX9p`. Built there without hot reload. Profile2 did not exist before launch 1. No shared editor input, world-save command or `.sav` in the test profile.

| Process | Before any click | After Slate click | Profile language after exit |
|---|---|---|---|
| 1 | [新的旅程](zh-before.png) | [New game](zh-after.png) | en |
| 2, same profile | [New game](en-before.png) | [新的旅程](en-after.png) | zh-Hans |

[Launch 1 evidence](zh-run.log) and [launch 2 evidence](en-run.log) include command lines, desktop coordinates, hit paths, tree and label addresses, and screenshot events. `SCLocaleBefore` selects the expected label; it does not set the culture. To repeat, build the isolated copy, choose an unused `-UserDir`, run the logged zh command, wait for exit, then run the en command with that same directory. Require stage 2 in both logs and inspect all four PNGs; do not rely on process status alone.

## Input diagnosis

The hit path from the rotated button's arranged center (1280, 740.497 desktop; about 480, 310.5 client) includes the caption, horizontal box, SButton, menu and root overlay. The backdrop is hit-test-invisible. The language button widens from 273 to 343 local units in English; neither layout is obstructed. The existing OnClicked → ToggleLanguage → Refresh path works without rebuilding WBP_Title. Language is written to GameUserSettings.ini, not a gameplay slot.

A preliminary down/up-only probe hit the correct path but did not establish pointer hover. Slate SButton's default down-and-up release checks `IsHovered()`. That run saw a later transient English frame but exited with Chinese selected; it was rejected. The delivered probe routes move, down and up at the arranged center, asserts the changed label synchronously on release, then checks the same widget tree and label again before capturing. No direct delegate invocation or test-side culture mutation.

The older external input.py fixed a foreground PID and accepted client pixel coordinates without logging the actual point, recipient, hover or callback. Its exact missed event cannot be reconstructed from the archived run. Do not attribute it to the backdrop or claim the preliminary probe proves the historical cursor position. This acceptance covers the standalone Windows title, not a packaged Shipping build, other resolutions, or keyboard/controller navigation.
