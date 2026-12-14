# Persistence hash repair

- `Source/UESpiritCodex/Private/Data/Persistence/SCPersistenceCodec.cpp`: replaced the platform SHA-256 hook and narrowed length with UE Core `FBlake3::HashBuffer` and `LexToString`.
- `SCPersistenceCodec.h` and manifest serialization: renamed the descriptor digest from `Sha256` to `Blake3`.
- `SCPersistenceTypes.h`: manifest schema 1 -> 2; SHA-256 manifests are unsupported, not silently interpreted as BLAKE3. World and resource block versions are unchanged.
- `SCSaveSlotStore.cpp`: updated digest references and mismatch diagnostic. Byte counts, 64-hex validation, full digest comparison before decode, and fallback logic remain in place.
- `Source/UESpiritCodex/Private/Tests/Persistence/SCPersistenceTests.cpp`: updated metadata schema expectation and added the BLAKE3 `abc` known-answer check to `SC.Integration.Persistence.CodecValidationAndVersioning`.

Verification: inspected installed UE 5.9 `Hash/Blake3.h` for the pointer/uint64 overload and `LexToString`; searched persistence sources for stale hash calls and descriptor references. No build, editor automation, or recursive agent was run. Compilation and persistence automation remain unverified.
