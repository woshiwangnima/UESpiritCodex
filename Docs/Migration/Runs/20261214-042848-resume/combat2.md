# TurnCombat shield assertion

In `Source/UESpiritCodex/Private/Tests/TurnCombat/SCDamageShieldTests.cpp:76`, changed the expected shield amount in `FSCDamageCriticalAndModifiersTest` from `30` to `60`. The fixture, call arguments and runtime code are unchanged.

Source check: `Z:/WSW/spirit-codex/src/domain/combat/damage_rules.gd`, `shield_amount`, scales the effective ratio stat by the ratio and shield power bonus. The test supplies PATK 100, ratio 0.5 and shield power 0.2, with no source modifiers: `floor(100 * 0.5 * (1 + 0.2)) = 60`.

Verification: source and fixture inspection only. No shared build, UE automation run or child agent was started. The corrected assertion has not been run.
