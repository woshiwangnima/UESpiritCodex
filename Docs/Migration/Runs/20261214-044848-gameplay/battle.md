# Battle session | 20261214-044848-gameplay

## Delivered and boundaries

New files beneath `Source/UESpiritCodex/Private/`: `Domain/BattleSession/SCBattleSession.h`, `Domain/BattleSession/SCBattleSession.cpp`, `Tests/BattleSession/SCBattleSessionTests.cpp`. This report is the fourth new file. No original files modified. No editor interaction, asset changes, process closure, player saves, or progression imports.

## Evidence and requirements

Godot root: `Z:/WSW/spirit-codex`. `src/domain/combat/battle_prepare.gd` defines the local party boundary; `reserve_buff_rules.gd` reads both attack values before adding either bonus. `battle_session.gd` orders command validation, costs, resolution, gain, bookkeeping and finish. `targeting_rules.gd` and `element_point_pool.gd` are the targeting and resource reference points. This duel needs only single opposing and single friendly targets and the Earth pool. `data/data_assets/progression/{character_templates,skill_defs}.json` define CH_0003 base stats, rank-one level-one basic and active primary effects, shield types, energy and CH_0004 reserve pair. `data/data_assets/monsters/monster_archetypes.json` supplies level-one slime_small; `combat/{combat_params,battle_skills}.json` under data_assets supplies AV, pool, and SK_SLIME_BOUNCE. UE dependencies in `Private/Domain/TurnCombat` are SCActionValueTimeline, SCCombatUnit, SCDamageRules and SCShieldRules; no new module dependency.

## Integration

Include `Domain/BattleSession/SCBattleSession.h` inside the UE game module. Construct `FSCBattleSession Battle(Seed)` for the full-health duel or supply local entering HP as the second argument. While `Outcome()` is Running, inspect `CurrentActor()`. On CH_0003 submit SK_YL_BA against slime_small or SK_YL_AS against CH_0003. On slime_small submit SK_SLIME_BOUNCE against CH_0003. A manual adapter can control either actor; a solo adapter can submit the slime's sole command automatically. An empty return means success. Read `LastEvent()` after each successful submission (copy it before submitting again); read resources and both unit snapshots without mutating them. Victory/defeat is terminal, not a reward transaction. Seed drives UE crit rolls, not global RNG.

`ApplyReservePair` is a separate preparation operation for a local two-member snapshot, not a second character in the duel. Call only once when both holders participate; it neither consumes world reserve state nor writes account stats. The fixed duel has no CH_0004, so no reserve bonus by default.

## Verification and limits

Commands used for inspection: `pwd`, `ls`, `rg --files`, `rg -n`, `rg -A`, `head`; inspected original JSON, GDScript and UE headers/implementations. No UBT or automation command was executed. Next coordinated verification: build UESpiritCodexEditor once in the integration build slot, then in an isolated automation session run `Automation RunTests SpiritCodex.BattleSession.Duel`. Tests exercise an illegal friendly target, shield cost/energy, physical absorption, normal victory, wounded multi-turn defeat, terminal rejection and reserve scaling. **Compilation and test outcomes are unverified.**

This is a base-stat, neutral-multiplier duel, not full Godot parity: it excludes settlement-based progression, elemental reactions/toughness, passives, ultimates, insertions, squads, split enemies, dynamic caps and world settlement. Only normal AV selection and the two ally commands are supported. No editor/UI wiring or automated enemy policy was added. No cross-engine RNG identity claimed.
