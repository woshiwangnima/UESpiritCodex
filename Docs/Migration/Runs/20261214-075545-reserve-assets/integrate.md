# Reserve integration: partial, not gameplay acceptance

Baseline `Z:/WSW/spirit-codex`; source inputs `data/data_assets/progression/{character_templates,skill_defs}.json`. See [definitions](definitions.md) for byte hashes, [rules](rules.md) for source call sites and [party](party.md) for HUD fields.

| Template / skill | Required exploration behavior |
|---|---|
| `CH_0001` / `SK_CH_0001_RES`, `CH_0002` / `SK_CH_0002_RES` | Null world effect. Reject without cost or cooldown. |
| `CH_0003` / `SK_YL_RES` | Start player-following `world.reserve.rock_guide`; pay 1 and start 0.6 s global cooldown on start. After 0.45 s use radius min(240,150+15*(max(1,level)-1)), nearest eligible hostile primary, paid miss otherwise. |
| `CH_0004` / `SK_LCQ_RES` | Prepare sand on caster, clear gravel, arm next switch. Pay 1 and start 0.6 s cooldown on grant. Assign gravel once; on battle entry transfer partner PATK to sand MATK and partner MATK to gravel PATK at 0.30+0.01*(level-1), then consume. |

Changed `Source/UESpiritCodex/Private/Domain/ExplorationPlayer/SCExplorationReserve.cpp`: `FSession::TryActivate` now looks up both business IDs in `Data/Definitions/SCReserveDefinitions.generated.inl` instead of comparing hard-coded IDs. It consumes the generated cost, cooldown and radial parameters. Null effect and insufficient balance return before mutation. The integer argument is a rule input, not proof of a GAS debit.

## Missing live path

`Source/SCTitleEditor/Private/WorldHudAuthor.inl` constructs ReserveSkill disabled. `Private/UI/Gameplay/SCGameplayView.cpp` controls visibility. `Private/Game/Adventure/SCAdventureMode.cpp::Present` uses pickup history for points, a separate lead-to-skill map, and synthetic FullHUD values. No successful player input, spendable ASC balance, committed cooldown notification, radial encounter or battle buff is established by this change. Do not decrement `SpareCells`. Route E and click to one VM intent, resolve owned active instance and settled level on authority, stage the action, commit the ASC cost and session once on success, and publish the committed snapshot. Refresh availability on cooldown expiry; rejection must leave both values unchanged. Drive radial impact in source-scale coordinates, cancel on teardown, and forward actual switches and battle entry to preparation before claiming either effect. Party vitals not joined to live member state remain unavailable.

## Verification

- `py -3 -B Tools/Migration/Definitions/import_reserve.py --source Z:/WSW/spirit-codex --check`: unchanged. `test_import_reserve.py -v`: 6/6 passed.
- Isolated copy of main Source, Config, Content and descriptor, no Saved directory copied: `Z:/SCReserve-ebJCHi`. Win64 Development editor build succeeded (`build.log`). `tests/index.json`: `SpiritCodex.Exploration.Reserve.Activation` Success; `SC.UI.Gameplay.Intents` Fail, expected `Second opponent`, actual `Target: Second opponent`. Neither test is actual reserve input.
- Main UBT `-ProjectFiles -Game -Engine -2026`: exit 0; `py -3 Tools/Engineering/check_projects.py`: exit 0 (60 main / 55 automation projects, 130 source items).
- No FullHUD before/after capture, actual input, networking, Cook or device verification. A static preview must not be used as evidence of spending or combat. No player save or shared editor operation.
