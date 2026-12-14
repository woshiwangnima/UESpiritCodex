# Warp economy | 20261214-044848-gameplay

Scope: native gameplay rules and ledger transaction preparation. No prior UE files modified. No editor, process control, builds, save import, or unrelated content changes.

## Originals and requirements

Read-only baseline `Z:/WSW/spirit-codex`: `data/data_assets/gacha/{gacha_banners,gacha_resources}.json`, `src/domain/gacha/{gacha_banner_defs,gacha_pull_rules,gacha_rules}.gd`, `src/domain/progression/progression_account.gd`, `tests/{gacha_smoke,gacha_resources_smoke}.gd`. UE contract: `Private/Data/Persistence/{SCPersistenceTypes,SCWorldPersistence}` and `Private/Domain/Progression/SCProgressionAccount.h`. Engineering requirement: one resource owner; spend, duplicate conversion, pity and RNG advancement must publish or fail together.

## New files

- `Source/UESpiritCodex/Private/Domain/Warp/SCWarp.{h,cpp}`: batch size 1..10, independent pool counters and featured guarantees, five-before-four resolution, material amounts, ticket exchange and duplicate conversion. No account object or mutable singleton.
- `Source/UESpiritCodex/Private/Domain/Warp/SCWarpCatalog.inl`: compiled source rates, banner IDs, ordered lists including inherited standard rewards, ticket IDs, exchange costs and material ranges; source hashes embedded.
- `Tools/Migration/Warp/catalog.py`: offline generation/check; Python 3, baseline checkout. Runtime has no dependency on source drive or JSON parsing.
- `Source/UESpiritCodex/Private/Tests/Warp/SCWarpTests.cpp`: UE automation `SpiritCodex.Warp.SourceRules`, covering exchange boundary, rejected batch, hard pity precedence, guaranteed character and saturated specific lifeblood.
- This run record.

## Integration contract

A serialized host use case supplies the current committed ledger, stable transaction GUID/operator ID, disposable seeded FRandomStream and ownership query. Query Remaining = max awakening minus current awakening (or max refinement minus highest owned refinement); for unowned templates return the capacity of a new instance. Do not subtract held materials in the query: the rule compares the staged specific balance itself. `Pull` / `Exchange` return an `FPlan` only on success. Submit `Plan.Request` unchanged via `FSCWorldPersistence::ApplyResourceTransaction`, reusing the same request on retry. Do not interleave ledger or ownership writes between planning and submission (request format has no expected-base field). Present drops only after successful commit; suppress duplicate presentation on replay.

A first acquisition is a durable `claim.<template>` entitlement. Outstanding claims participate in duplicate decisions in the same batch and later batches. The instance owner must redeem a claim and create the character/weapon in one publication; no local roster is maintained. This cross-owner redemption and runtime UI/host binding are **not integrated**. Do not independently grant a second balance or consume a claim before the instance is durable. Receipt records net deltas, not ordered drop presentation history.

## Commands and verification

From UE root: `py -3 Tools/Migration/Warp/catalog.py Z:/WSW/spirit-codex`, then `py -3 Tools/Migration/Warp/catalog.py Z:/WSW/spirit-codex --check`. Both exited 0. Generation validates the current two open single-banner pools; multiple rotations or multiple material entries require extending the compiler, not selecting a fallback. Inspection used `rg`, `ls` and file reads against the two trees.

No UE compile, automation, cook or persistence replay was run. Queue `SpiritCodex.Warp.SourceRules` after the integration owner's coordinated build. Seed determinism targets UE FRandomStream, not bitwise Godot RNG parity. Full instance defaults, awakening/refinement metadata queries, ordered results after restart, crash recovery during redemption and UI inventory projection remain integration checks. No player save was accessed.
