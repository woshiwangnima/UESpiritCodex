# Fully unlocked exploration HUD | Godot reference

[Rendered frame](oracle.png) · [state](state.json) · [control measurements](measurements.json) · [fixture](oracle_fixture.gd) · [render log](capture.log)

The reference is `explore` in `start_room`, desktop keyboard, `zh_CN`, 1280×720. All eight exploration HUD gates are open: minimap, world clock, team panel and all five functions. Walk is unlocked. Four occupied slots, 岩鳞 active, reserve **3/5**, HP **3.5/6**, reserve skill enabled (`E`). The previous HUDVisualParity handover documents the prologue; neither of its Godot frames was used here.

## Placement in the image

Origin top left; rects are `(x,y,width,height)`, in screenshot pixels, rounded below. The JSON retains fractions: `rect` is the live 1920×1080 Godot design canvas; `rect_px` is that rect × 2/3. These are layout bounds, not bounds of opaque pixels. It includes 128 visible controls, with paths, scripts and label text.

| Group | Measured placement and contents |
|---|---|
| Upper right | Five buttons start at x=949.3, 1014.7, 1080, 1145.3, 1210.7; y=10.7. Each 58.7×56; gap 6.7; right margin 10.7. Left to right: stacked cards/star 抽卡 G, bag 背包 B, three dots 队伍 T, bust 角色 C, concentric dial 人物 Z (ID `zodiac`). Icon control height 21.3, caption y=34.7, circular key badge y=55.3, 18×18: badge extends below the button face. |
| Center right | Party `(1083.3,240,186,240)`, center y=360. Four 186×56 cards start at y=240, 301.3, 362.7, 424; gaps 5.3; right margin 10.7. Each has a left circular ultimate gauge, name/level over a red HP bar, numbered key badge on right. Active first card has gold outline and 出战; second gauge reads SP. Long inactive names scroll inside their clips. |
| Bottom center | Whole strip `(501.3,632,277.3,77.3)`, centered on x=640, bottom margin 10.7. Left to right: right-aligned reserve number/maximum, diamonds, active character skill, HP dots, left-aligned HP number/maximum. Pip controls start at x=520.7 and 663.3; centers y=670.7, nominal diameter 9.3 and gap 4.0. Gap between each pip group and the skill column is 10.7. Skill rect `(594,632,58.7,58.7)` with 岩 in a rarity-colored disc, `E` at `(630,670.7,18.7,17.3)` and 岩鳞 Lv.1 below. **The row is centered, not the disc**: unequal groups put the disc center at x=623.3. Current numerals align with pip centers; smaller maxima below. |

## Source definitions

Paths relative to `Z:/WSW/spirit-codex` at `987c87d5a0298ba64bef40f56f95c486b1f2f1ea`:

* `src/views/world/exploration_hud_view.gd`: `FUNCTIONS` (IDs, literal captions, keys, icon kinds, signals); `_sync_hud_features`, `_build_function_bar`, `_build_team_panel`, `_layout_hud_edges` (visibility, order and alignment); `_build_bottom_bar`, `_value_stack`, `_layout_value_stack`, `_render_team`, `_render_player` (strip layout, active initial, value labels and pip data).
* Under `src/views/world/widgets/`: `hud_function_button.gd::setup` builds the icon/caption/key stack; `function_icon.gd::_draw` draws the five glyphs from primitives. `team_side_panel.gd::render` creates the party list; `team_member_card.gd::_rebuild`, `_refresh`, `_apply_panel_style` and `_bar` define row contents, active treatment and HP; `ultimate_gauge.gd::_draw`, `_draw_liquid`, `_draw_special` distinguish gauge types. `resource_pips_widget.gd::pip_center`, `_draw`, `_draw_pip` implement spacing, partial charge and diamond vs circle.
* `src/views/ui/character_avatar.gd::paint`, `rarity_color` supply the skill disc and initial. `src/views/ui/ui_key_badge.gd` binds the actual badge art `assets/art/ui/key_badge_circle.svg` and `key_badge_capsule.svg`. Character initials and key letters are not baked into the five function icons.
* `src/views/world/widgets/hud_style.gd`, constants (normalized RGB; alpha 1 unless noted): `TEXT` (.96,.97,.99), `MUTED` (.62,.67,.74), `GOLD` (.96,.80,.42), `GOLD_DIM` (.55,.44,.24), `PANEL_BG` (.05,.06,.09,.84), `PANEL_EDGE` (.24,.27,.35,.90), `SPARE_COLOR` (.62,.92,1), `HP_COLOR` (.93,.36,.40), `EMPTY_PIP` (.18,.20,.25), `ENERGY_COLOR` (.40,.78,1), `SPECIAL_COLOR` (.78,.50,1). Use these authored colors, not a solid fill sampled through a translucent panel. Current resource text is gold; maximum and avatar caption muted.

## Capture and limits

Clean `git archive HEAD` of the source in `Z:/FullHUD-aiquej/godot`; import in that copy only. Process-local `APPDATA=Z:\FullHUD-aiquej\profile`; log confirms `user://` resolved underneath it. Added the linked fixture only to the copy's `tests/`. Godot 4.7.2 stable, Forward+, D3D12, RTX 5070. After `--headless --path godot --import`, rendered with:

```
Godot_v4.7.2-stable_win64_console.exe --path godot --resolution 1280x720 --locale zh_CN --rendering-driver d3d12 --quit-after 1200 --script res://tests/oracle_fixture.gd -- Z:/FullHUD-aiquej
```

Fixture enters the production GameRoot exploration screen directly, calls `hud.unlock.all`, sets level/party/vitals through VMs, waits for layout and draw, and saves the viewport texture (PNG result 0). SHA-256 `7215ddd0312672ef416ee9232c1ee751f7e4867566a5a9eb410e4d1c1e7af9bd`. This is a presentation fixture, not proof of natural unlock progression, save/load, or command behavior. The unretouched debug readout, clock, monsters, VFX and marquee phase are incidental and can vary on rerun. One desktop resolution/input state only. Log reports 13 ObjectDB instances leaked at exit after capture; no clean-shutdown claim. No UE comparison, build, editor operation, production edit or default save required.
