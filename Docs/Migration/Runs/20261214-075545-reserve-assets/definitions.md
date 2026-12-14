# Reserve definitions: data handoff

Baseline: `Z:/WSW/spirit-codex`, HEAD `987c87d5a0298ba64bef40f56f95c486b1f2f1ea`. Adventure's selectable list in `Source/UESpiritCodex/Private/Game/Adventure/SCAdventureMode.cpp` references 0001–0003; its HUD sample also lists 0004. A catalog entry does not grant ownership, unlock a slot or make a cast legal.

| Character ID | Reserve skill ID | Source world effect | Spare points | Cooldown (seconds) |
|---|---|---|---:|---:|
| CH_0001 | SK_CH_0001_RES | No world_effect; unavailable | absent | absent |
| CH_0002 | SK_CH_0002_RES | No world_effect; unavailable | absent | absent |
| CH_0003 | SK_YL_RES | radial_attack | 1 | 0.6 |
| CH_0004 | SK_LCQ_RES | prepare_buff | 1 | 0.6 |

The two example characters have real skill records but no cast, not zero-cost attacks. `src/domain/combat/reserve_skill_rules.gd::world_effect` returns an empty dictionary for absent world effects. For the radial attack the source radius is `clamp(150 + 15 * (max(1, level)-1), 150, 240)` in Godot world units (225 at level 6); telegraph duration 0.45 s, binding `world.reserve.rock_guide`. The cast starts before hit resolution; a hit can request an encounter, not every cast. `src/views/game/game_root.gd::_use_reserve_skill` checks gameplay focus, shared reserve cooldown, active character and available points; charges and starts cooldown only after telegraph startup or successful buff grant. No refund on a radial miss is implied.

Preparation grants B1 to the caster and arms B2 for the next active-character change. At the next battle, B1 gains MATK from B2 holder PATK; B2 gains PATK from B1 holder MATK, ratio `0.30 + 0.01*(ReserveLv-1)` from the skill's battle.prepare_buff payload. Snapshot the two holders before applying changes and consume preparation once on battle entry; see `src/domain/combat/reserve_buff_rules.gd` and `game_root.gd::_consume_reserve_buffs`. These are source behaviors, not UE gameplay verified by this import.

## Authority and provenance

SHA-256 of source working-tree bytes (paths relative to baseline):

| File | SHA-256 |
|---|---|
| `data/data_assets/progression/character_templates.json` (v1; character name, ID and typed links) | `ced5a45e7662e040a48f676f7c5b152062d1a0ef60e886a8804f7cc85a20e2db` |
| `data/data_assets/progression/skill_defs.json` (v2; skill name, owner, world and preparation fields) | `5cf9cfb699ea8fb3a5f7cc55790ee17f9a2d577e1660fabb96af814f33b357ab` |
| `src/domain/combat/reserve_skill_rules.gd` (behavior reference, not generated input) | `9df519a7efa79e42b555af8ea33e1f283de2f55420fcd361a8a075d3f04144a5` |
| `src/domain/combat/reserve_buff_rules.gd` (behavior reference) | `8443f9be77c2eade0d8335718a39292260dea455cb7834895cee86fa7b5d0070` |

## Integration and verification

`Tools/Migration/Definitions/import_reserve.py` reuses `import_definitions.py` revision, parsing, numeric validation, text literal and atomic-write helpers. Existing `SCProgressionDefinitions.generated.cpp` remains the owner of character progression numbers. The additive output is `Source/UESpiritCodex/Private/Data/Definitions/SCReserveDefinitions.generated.inl`; include `Data/Definitions/SCReserveDefinitions.generated.inl` in a private runtime adapter and join `SCReserveDefinitions::Rows` by business ID, not array index or display text. A null `Effect` means reject without spending. Non-null effects carry kind-specific payloads. Keep per-player ownership, actual skill level, resource and cooldown state outside definitions. Resolve the source VFX binding and map source distances to UE units explicitly. No .uasset, staged JSON or source checkout required at runtime once compiled into a consumer.

Run from UE project root:

```powershell
py -3 -B Tools/Migration/Definitions/import_reserve.py --source Z:/WSW/spirit-codex
py -3 -B Tools/Migration/Definitions/import_reserve.py --source Z:/WSW/spirit-codex --check
py -3 -B Tools/Migration/Definitions/test_import_reserve.py -v
```

Observed: generated once, then `--check` reported unchanged. Six tests passed: missing character, missing referenced skill, duplicate character, duplicate skill, owner mismatch, and reordered inputs/no-op publication (same bytes and mtime). Import validates exactly one reserve link per selected character and checks target type and owner before replacing output. Reordering actual source files changes provenance hashes intentionally.

Not verified: compilation in a consumer, source-to-UE distance mapping, actual VFX, runtime cast/encounter/buff parity, editor/PIE, multiplayer, Windows/Android Cook. No project generation or build performed; integration owner to run project sync and project check serially (exit codes not obtained). No editor operation, save IO or coordinator/UI edits.
