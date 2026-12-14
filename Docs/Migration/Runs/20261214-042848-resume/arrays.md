# Persistence: array assertion and archive protection

- Evidence: `Saved/MigrationRuns/20261214-042848-resume/SC.Integration.log:2483` reports the Array.h:2168 address check. The first project frame at log line 2494 is `FSCCodecValidationTest::RunTest`, `SCPersistenceTests.cpp:469` in the failing build.
- `Source/UESpiritCodex/Private/Tests/Persistence/SCPersistenceTests.cpp`: copy cooldown 0 to an independent `FSCMonsterCooldown` before appending. The fixture still contains a duplicate and exercises the original validation assertion.
- `Source/UESpiritCodex/Private/Data/Persistence/SCSaveSlotStore.cpp`: `FindManifests` returns `UnsupportedVersion` immediately for an unsupported manifest envelope or descriptor version in either bank. Previously a readable sibling masked the error and publication could replace the unsupported bank and clean up its blocks. Metadata/read and publish now fail closed for this mixed slot. Ordinary corrupt-bank fallback is unchanged.
- Same test file: `SC.Integration.Persistence.UnsupportedBankPreventsPublish` seeds a readable bank, installs a sibling with version 1 or 99, requests publication against the seed, and checks the error and protected file bytes. This checks the envelope policy; the mutated envelope is not a historical SHA-256 fixture.

## SHA-256 compatibility review

The project format used SHA-256 in schema 1; schema 2 uses BLAKE3 for the same 64-hex field. Do not substitute BLAKE3 or skip integrity checks for schema 1. Installed UE 5.9 Core's `GenericPlatformMisc.cpp:2038` implements `GetSHA256Signature` with `checkf(false, ...)`; no Windows override found in Runtime/Core. The engine's experimental `PlatformCrypto` plugin exposes `CalcSHA256` in `EncryptionContextOpenSSL.h`, but is not a declared project module dependency. Adding it requires integration-owner approval outside the assigned paths. No schema-1 reader was restored and no on-disk archive was rewritten. No `.scm` fixture was found under `Saved` during inspection.

## Verification and gaps

Static inspection only; no compilation, editor automation, or other agent started. After an authorized rebuild, run `SC.Integration.Persistence.CodecValidationAndVersioning`, `SC.Integration.Persistence.UnsupportedBankPreventsPublish`, then the full `SC.Integration` group. Check duplicate validation completes and ordinary corruption still uses last-good. For real schema-1 read support, approve a portable SHA-256 dependency and test a project-produced archive including block tampering, metadata schema reporting, and subsequent schema-2 publication. The guard here relies on readable manifest envelopes; it does not establish the version of a manifest that the backend cannot read.
