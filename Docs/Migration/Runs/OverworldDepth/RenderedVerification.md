# L_Prologue: rendered parallax observed

Both original PNGs are from one windowed Win64 UnrealEditor `-game` process using `Z:/SCDepthValidation/UESpiritCodex.uproject`. See [DepthVerified.log](DepthVerified.log) for command line, map load, camera samples and same-frame screenshot traces. In Git Bash set `MSYS2_ARG_CONV_EXCL='*'` so `/Game/SpiritCodex/World/Maps/L_Prologue` reaches UE literally. The prebuilt isolated camera probe calls `FScreenshotRequest::RequestScreenshot` after 5 and 10 seconds of world time; between 6 and 9 seconds it sweeps the owner along +X. No viewport input or desktop focus required. Same scene and lighting settings throughout; eye adaptation disabled before either sample. The backdrop is unlit. No relight, map reload or manual image processing.

| Original UE capture | Log frame | Camera X | Camera Z | Moving on ground |
|---|---:|---:|---:|---:|
| [player0.png](player0.png) | 938 | -8400.000000 | -611.849999 | 0 |
| [player1.png](player1.png) | 994 | -8099.746610 | -611.849999 | 0 |

Both screenshot traces report 960 x 540. Delta X = +300.253390 UE units, delta Z = 0; camera Y was not logged. Player appears just above the horizontal platform; do not infer grounded locomotion from the image.

| Matched image landmark (approximate pixel coordinates from top left) | Before X | After X | Shift | Absolute px / camera unit |
|---|---:|---:|---:|---:|
| Far cloud right tip near y=132 | 373 | 343 | -30 | 0.100 |
| Middle tall roof right eave near y=344 | 396 | 300 | -96 | 0.320 |
| Near long pendant tree tip near y=91 | 240 | 53 | -187 | 0.623 |

The central gray player stays near x=480 while all three matched features move left at different rates. The near match uses the long tip, not the adjacent short tip in the repeating art. These are measured displacements, consistent with (not inferred from) the material's 0.10/0.32/0.62 coefficients. Edge picking is approximate and the near layer has time-driven sway. This establishes horizontal parallax for this pair only, not vertical response, a grounded walk, or photometric identity of every pixel.

Earlier `capture.ps1` used foreground-window F9/D input; DepthGame.log confirms map entry but no screenshot trace was found, so no frame from that attempt was accepted. The exact input failure is unknown. The earlier isolated Probe.log instead shows a rewritten `Z:/Git/Git/Game/...` map path and failed level entry. The Godot stress PNG and source textures are not UE capture evidence.

SHA-256: `player0.png` `7b9287a3c75d8cb6d0ed25d3d8a72f91dc99bc864bf39c5b9363368a11e0a038`; `player1.png` `fe29fdbae9bed7ca84b5262a177fe5faf02959e976dc463deaff5938a852acd8`.

Evidence only. No project source, assets, settings or build metadata changed in this verification; no project regeneration needed.
