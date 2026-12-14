# Full exploration HUD capture

[UE frame](ue-full.png) · [Comparison, Godot left / UE right](side-by-side.png) · [Oracle and measurements](oracle.md) · [Runtime events](capture-events.log)

The UE half is the unmodified 1280×720 `Shot ShowUI` from `Z:/SCFullShot-lmqVZr/Saved/Screenshots/WindowsEditor/ScreenShot00001.png`. The comparison places both frames at native size. This validates the production WorldHUD widget in an editor-hosted Development game, not a packaged Shipping build or natural progression.

## Reproduce without a save

Copy only `Source`, `Content`, `Config` and `UESpiritCodex.uproject` into an empty directory. From that directory, with the UE 5.9 tools on PATH (PowerShell):

```powershell
UnrealBuildTool.exe UESpiritCodexEditor Win64 Development "-Project=$PWD/UESpiritCodex.uproject" -NoHotReload
UnrealEditor.exe "$PWD/UESpiritCodex.uproject" -game -SCFullHUD -SCFullHUDShot -windowed -ResX=1280 -ResY=720 -ForceRes -culture=zh-Hans -nosplash
```

`-SCFullHUD` enters AdventureMode's World page with walking and all eight presentation gates open. The coordinator uses a new GUID directory under AutomationTransient **before** any slot access. The presentation fixture supplies four ordered members, the selected reserve definition and current/max point values to the normal gameplay VM. It is not a four-member inventory save. `-SCFullHUDShot` issues `Shot ShowUI` five seconds after WorldHUD mounts; omit it for interactive inspection. The fixture is inactive outside Development and changes no release starting values.

## Observed at 1280×720

| Region | Final frame | Difference from oracle |
|---|---|---|
| Upper right | Five tiles from about (950,11); G, B, T, C, Z in order. | Anchoring matches within rounding. Inventory and Party remain English; icons and key badges are simplified. |
| Right center | Four cards from about (1084,240) through y=480. 岩鳞 gold/active, then 砾砗磲, 熵痕, 磐守, numbered 1–4. | Second member's fallback name was fixed and recaptured. Missing level, HP bars, ultimate gauges and active caption. |
| Bottom center | Reserve **3/5**, three full and two empty diamonds. HP **3.5/6**, three full, one partial and two empty dots. 岩 skill face around (596,634), 岩鳞 below. | Pips and row are narrower; face is rectangular. E is subdued, not enabled: the model supplies a skill ID but no cast action. |

No region is missing or clipped at this resolution. Clock and minimap are absent despite their grants. Credits and the letterboxed UE prologue world differ from the Godot scene. No input dispatch, cast, other resolution or packaged build verified.

[Final isolated build](capture-build.log) succeeded. Main project [generation](capture-refresh.log) and [metadata check](capture-check.log) each exited 0. No user editor session or real player slot was used.
