# Player-facing result: Yanlin exploration reserve

On a recruited `CH_0003` lead, pressing E or pressing `ReserveSkill` in `/Game/SpiritCodex/UI/Gameplay/WBP_WorldHUD.WBP_WorldHUD_C` requests `SK_YL_RES`. Both use the current VM revision, world page and selected skill. The host coordinator resolves the owned lead serial, stages the imported rule, publishes the debit, and only then installs the charge. The button listens to press only, not release/click. Pickup history is unchanged. Current points are the source initial 2 plus collected capacity increases minus committed `reserve.spent`; a failed publication leaves charge, cooldown and spend unchanged. There is no second VM or GAS debit.

## Disposable Win64 input evidence

Isolated project `Z:/ReservePlayerCheck/UESpiritCodex.uproject`; only its `Saved/Persistence/V1` slot was used for input. First title navigation attempt mounted WorldHUD without a confirmed cast (`input.log`). For the retry, copy-only `-FixtureContinue` setup used coordinator NewProfile, tutorial completion, Recruit and Continue at the prologue spawn. No FullHUD preview. OS messages were directed to the isolated 960x540 game window only; fixture setup did not invoke cast. `Z:/ReservePlayerCheck/input2.log`:

| Input | Active instance | Points before → after | Charge / cooldown on commit |
|---|---|---|---|
| E down/up | Yanlin #1 | 2 → 1 | 0.45 / 0.60 s at 00:12:13.590 |
| Bottom-center HUD mouse press/release after cooldown | Yanlin #1 | 1 → 0 | 0.45 / 0.60 s at 00:12:15.687 |

Only two casts were logged across the key and subsequent mouse inputs. No screenshot or live target-hit evidence. No shared editor operation or real profile access.

## Implementation and checks

Source baseline `Z:/WSW/spirit-codex`: `data/data_assets/team/team_rules.json` (initial/cap 2), `data/data_assets/progression/{character_templates,skill_defs}.json`, `src/views/game/game_root.gd::_use_reserve_skill`, `src/domain/combat/reserve_skill_rules.gd::world_effect`. [Definition hashes](definitions.md) and [rule details](rules.md).

UE paths relative to `Source/UESpiritCodex/Private/`:

- `Game/Adventure/SCAdventureMode.{h,cpp}`: E pressed, host world gate, real exploration snapshot, advancing charge, proximity or radial lookout battle entry.
- `Game/Adventure/SCAdventureCoordinator.{h,cpp}`: owned lead, durable debit, staged session and impact; calls `Domain/ExplorationPlayer/SCExplorationReserve.{h,cpp}` with the selection from `Data/Definitions/SCReserveDefinitions.generated.inl`.
- `Enums/Gameplay/SCGameplayViewModelEnums.h`, `UI/Gameplay/SCGameplayViewModel.{h,cpp}`, `UI/Gameplay/SCGameplayView.cpp`: `CastReserve`, readiness, pressed intent on the existing `Content/SpiritCodex/UI/Gameplay/WBP_WorldHUD.uasset` tree; no asset reauthoring.
- `Tests/Persistence/SCAdventureJourney.cpp` and `Tests/GameplayUI/SCGameplayViewTests.cpp`: wrong skill, failed publication, repeat spend, single impact, press vs click, stale revision. Isolated editor build succeeded (`Z:/ReservePlayerCheck/build.log`). `Z:/ReservePlayerCheck/tests/index.json`: `SpiritCodex.Adventure.PersistenceJourney`, `SpiritCodex.Exploration.Reserve.Activation`, `SC.UI.Gameplay.Intents` all passed.
- Main project UBT `-ProjectFiles -Game -Engine -2026`: exit 0 (`Z:/ReservePlayerCheck/main-projects.log`). `py -3 Tools/Engineering/check_projects.py`: exit 0, 60 main / 55 automation projects, 130 source items.

## Outstanding effects and vitals

Only level-1 Yanlin on the prologue route is connected. Impact tests the lookout in the X/Z plane; another attack near the same target uses the existing battle owner. The player-following debug ring is not production VFX. No generic hostile list, progression skill-level scaling in the live coordinator, GAS resource attribute integration, breakable refill, CH_0004 preparation/battle transfer, network-client input, or shipping/device verification. Party instance level, current/max HP and ultimate gauge are still unavailable in the live adventure snapshot; exploration health cells are not member vitals. [Party projection notes](party.md). [Earlier integration baseline](integrate.md) predates the input results above.
