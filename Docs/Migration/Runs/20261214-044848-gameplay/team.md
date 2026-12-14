# Party / loadout handoff

**Status:** module-private C++ domain and automation source; not compiled, run, or connected to a live profile in this run. No existing files edited. No editor, build, asset, player profile or process operations. No zodiac dependencies.

## Source evidence

Relative to `Z:/WSW/spirit-codex`:

- `src/domain/team/team_state.gd`, `data/data_assets/team/team_rules.json`, `src/viewmodels/team_vm.gd`: empty new-game formation; start with one unlocked slot out of four; up to eight formations. Create from the deployed active member, retain formation-local active index, reject duplicate members within a formation, protect the last occupied slot, forbid deleting the deployed formation.
- `src/domain/progression/progression_account.gd`, `progression_defs.gd`, `progression_types.gd` (same directory): reset separately from demo seeding, template/instance identity, aptitude rolls and bounded nature sampling, specific then resonance lifeblood on duplicates.
- `src/viewmodels/inventory_vm.gd`: inventory presents existing account/equipment data. This delivery projects material quantities and equipment instances, not display catalogs.
- UE originals reused unchanged: `Private/Data/Definitions/SCProgressionDefinitions.{h,cpp}` and generated catalog; `Private/Domain/Progression/SCProgressionAccount.{h,cpp}`, `SCProgressionTypes` and curve library. `StoreEquipment`, `Equip`, `Unequip` validate and update real instances and character slots. Equipment fixtures are test-only inputs, never seeded into a new profile.

## New files

Relative to `Source/UESpiritCodex/Private`: `Domain/PartyLoadout/SCPartyLoadout.h`, `Domain/PartyLoadout/SCPartyLoadout.cpp`, `Tests/PartyLoadout/SCPartyLoadoutTests.cpp`. This handoff is the only documentation write.

## Requirements and integration

The profile owner creates one `FSCPartyLoadout`, calls `NewProfile` with the imported definitions, and retains that object. Do not create a second live progression account. `Recruit` takes a template ID, optional distinct instance ID (empty means template ID), and caller-owned random stream. Formation commands take zero-based team/slot indices and character instance IDs. `Store` accepts a real generated drop with unique ID. `ReadParty`, `ReadRoster`, `ReadInventory` return detached typed values; only ID indexes are maintained outside progression, not another item catalog. Snapshots preserve acquisition order.

For equipment, call `PreviewBinding(character, slot, item)`; empty item means unequip. The returned previous item and previous owner identify displacement. Preview runs the progression command on a disposable copy; commit validates again on the live account. Reset and successful binding changes invalidate outstanding tickets. Intended for a single serialized profile owner. Copying the profile or exposing mutable progression state outside this owner is not an integration contract.

## Commands and verification

Inspection used `pwd`, `ls -a`, `rg --files Source`, `rg --files Z:/WSW/spirit-codex/src`, targeted `rg -n` searches for recruitment, formation rules, equipment and account interfaces, and file reads. Shell `apply_patch` was unavailable and made no change; files were added through the workspace writer. No build, test executable or editor command was run. The acceptance filter for the integration owner's next isolated sequential build is `Automation RunTests SpiritCodex.PartyLoadout.ProfileAndBinding`. It checks empty start, distinct IDs, duplicate rewards, locked/duplicate slots, active member inheritance, materials, preview isolation, stale replay and transfer ownership.

## Limitations

No persistence, UI, encounter adapter, weapon refinement/catalog, inventory display filters, awakening progression, HP/gauge or spare-point simulation is implemented here. Duplicate currency assumes unawakened characters and the source fallback cap of six; per-template awakening limits and aptitude bounds are not exposed in the current UE catalog. UE random draws match the range/rule, not Godot's seed sequence. Equipment preview copies the account; cost at large inventory sizes is unmeasured. This is not a claim of full inventory/UI parity. Integrators need to coordinate the existing runtime progression owner before wiring rewards/settlement. No test pass, compile result, live integration or save compatibility is claimed.
