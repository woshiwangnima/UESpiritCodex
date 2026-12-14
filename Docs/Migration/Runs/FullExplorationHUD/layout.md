# Production WorldHUD layout

Acceptance reference: the [fully unlocked Godot frame](oracle.png) and [measurements](oracle.md), not the 0/9 teaching frame. **UE visual acceptance is outstanding.**

The production asset is `Content/SpiritCodex/UI/Gameplay/WBP_WorldHUD.uasset`. `Source/SCTitleEditor/Private/WorldHudAuthor.inl` authors its editable UMG tree; `SCTitleAuthorCommandlet.cpp` selects it with `-WorldHUDOnly`. `Source/UESpiritCodex/Private/UI/Gameplay/SCGameplayView.cpp` updates the World page when its VM changes. No other screen asset, VM or GameMode was edited by the layout owner.

| Region | Authored layout and data |
|---|---|
| Top right | Horizontal 88×84 tiles with 10-unit separation and 16-unit edge inset. Godot function order, independent feature gates, icon, caption and keyboard legend. Only VM-issued controls dispatch; the other functions are display-only. |
| Right center | Four editable 279×84 card slots, 8-unit gap; only occupied entries from `Exploration.Members` shown. Active entry uses gold and a filled marker. Current UE display maps the three supported character IDs; it does not use the Party menu list. |
| Bottom center | Whole row aligned to bottom center, 20-unit inset from the source builder. Reserve value/max and diamonds on the left; active initial, name and E skill face in the middle; health dots and value/max on the right. The current point caption preserves fractions. Pips distinguish empty, partial and full using glyphs, bounded to 32 per side. A nonempty skill ID shows the disabled skill face, not permission to cast. |
| Interaction | Existing localized Interact control and walk-tutorial panel placement retained. Bottom strip suppressed during the walk lesson. Clock placement is independent of the interaction panel and requires the clock gate and model. |

## Verification

Fresh disposable project `Z:/SCLayout-VvmDZD` from Source, Content, Config and descriptor only. Removed only its copied WorldHUD from the asset mount before each generation. Never launched the real editor or loaded a save. Compared the previous package before copying the generated WorldHUD alone back to production.

* Isolated UE 5.9 UBT `UESpiritCodexEditor Win64 Development -NoHotReload`: final exit 0 (`build3.log` in disposable project), after correcting a shadowed variable in the intermediate build.
* Isolated `UnrealEditor-Cmd ... -run=SCTitleAuthor -WorldHUDOnly -nullrhi -unattended -NoSound`: final exit 0 (`author2.log`). Asset SHA-256 `3722ea46c0223d03c4009dad9447aea6187a83484f7db5e217a3635259e04630`.
* Real checkout UBT `-ProjectFiles -Game -Engine -2026`: exit 0. `py -3 Tools/Engineering/check_projects.py`: exit 0; 126 source items and both module include roots.

## Pending wiring and visual differences

Use the [producer contract](model.md) to exercise all eight grants in an isolated profile. Capture UE at the oracle resolution and check localized captions, glyph availability, DPI, edge insets, clickable tutorial, menu dispatch and selection changes. No rendered UE comparison, tutorial replay, or runtime locale switch was performed in this run. The Godot screenshot is not UE evidence.

The minimap has no snapshot or renderer in this change. The clock needs a supplied ClockVM. Gacha, character, zodiac, member switching and reserve activation need real commands. A skill ID currently controls presence, not a localized skill description. Member levels, gauges and individual health are unavailable; do not synthesize them. Card styling, function glyphs, portrait face and partial-fill pips approximate rather than reproduce Godot's drawn art. New labels need translation review; existing VM-localized actions and tutorial text were retained. Compare bottom spacing to the source's final edge adjustment, not just its construction margin. No safe-area or mobile parity claim.
