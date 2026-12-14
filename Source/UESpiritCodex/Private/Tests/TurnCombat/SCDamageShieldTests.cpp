#include "Domain/TurnCombat/SCDamageRules.h"

#include "Domain/TurnCombat/SCBuffRules.h"
#include "Misc/AutomationTest.h"
#include "Tests/TurnCombat/SCTurnCombatFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCDamageSourceFormulaTest,
	"SC.Domain.TurnCombat.Damage.SourceFormulaAndLegacyScalarShield",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCDamageSourceFormulaTest::RunTest(const FString& Parameters)
{
	const FSCCombatParameters Params;
	FSCCombatUnit Attacker = FSCTurnCombatFixtures::MakeUnit(TEXT("ally_0"), ESCCombatSide::Ally);
	Attacker.PATK = 100.0;
	Attacker.CritRate = 0.0;
	FSCCombatUnit Defender = FSCTurnCombatFixtures::MakeUnit(TEXT("enemy_0"), ESCCombatSide::Enemy);
	Defender.PDEF = 60.0;
	Defender.MaxHP = Defender.HP = 500.0;

	const FSCDamageHitResult Hit =
		FSCDamageRules::ResolveHit(&Attacker, &Defender, 1.0, ESCDamageType::Physical, 1.0, Params, 0.0);
	TestTrue(TEXT("Hit resolves"), Hit.bSucceeded);
	TestTrue(TEXT("Level ten defense mitigation is 240/(240+60)"), FMath::IsNearlyEqual(Hit.Mitigation, 0.8));
	TestEqual(TEXT("Source fixture deals exactly eighty"), Hit.Amount, 80);
	TestFalse(TEXT("Zero crit rate cannot crit even with a zero roll"), Hit.bCritical);

	FSCDamageApplication Applied = FSCDamageRules::ApplyDamage(&Defender, 100);
	TestEqual(TEXT("Unshielded damage removes 100 HP"), Applied.HPLoss, 100);
	TestTrue(TEXT("HP becomes 400"), FMath::IsNearlyEqual(Defender.HP, 400.0));
	Defender.Shield = 30.0;
	Defender.ShieldTurns = 2;
	Applied = FSCDamageRules::ApplyDamage(&Defender, 50);
	TestEqual(TEXT("Legacy scalar shield absorbs 30"), Applied.Absorbed, 30);
	TestEqual(TEXT("Overflow removes 20 HP"), Applied.HPLoss, 20);
	TestEqual(TEXT("Legacy scalar is promoted to one layer"), Defender.Shields.Num(), 0); // fully consumed and removed
	TestTrue(TEXT("Shield overflow leaves 380 HP"), FMath::IsNearlyEqual(Defender.HP, 380.0));
	TestEqual(TEXT("Healing clamps at max HP"), FSCDamageRules::ApplyHeal(&Defender, 1000), 120);
	TestTrue(TEXT("Healing restores exactly 500 HP"), FMath::IsNearlyEqual(Defender.HP, Defender.MaxHP));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCDamageCriticalAndModifiersTest,
	"SC.Domain.TurnCombat.Damage.InjectedCritBreakAndStatusModifiers",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCDamageCriticalAndModifiersTest::RunTest(const FString& Parameters)
{
	const FSCCombatParameters Params;
	FSCCombatUnit Attacker = FSCTurnCombatFixtures::MakeUnit(TEXT("ally_0"), ESCCombatSide::Ally);
	Attacker.PATK = 100.0;
	Attacker.CritRate = 1.0;
	Attacker.CritDamage = 0.5;
	FSCCombatUnit Defender = FSCTurnCombatFixtures::MakeUnit(TEXT("enemy_0"), ESCCombatSide::Enemy);
	Defender.PDEF = 60.0;
	Defender.bBroken = true;
	FSCDamageHitResult Hit =
		FSCDamageRules::ResolveHit(&Attacker, &Defender, 1.0, ESCDamageType::Physical, 1.0, Params, 0.25);
	TestTrue(TEXT("Injected roll below rate crits"), Hit.bCritical);
	TestEqual(TEXT("Crit and broken vulnerability deal floor(80*1.5*1.1)"), Hit.Amount, 132);
	Hit = FSCDamageRules::ResolveHit(&Attacker, &Defender, 1.0, ESCDamageType::Physical, 1.0, Params);
	TestFalse(TEXT("No injected RNG means no critical hit"), Hit.bCritical);

	const FSCBuffDefinitionCatalog Catalog = FSCTurnCombatFixtures::MakeSourceStatusCatalog();
	FSCBuffRules::Apply(Defender, Catalog, TEXT("rock_guard"));
	const TMap<FString, double> DefenderMods = FSCBuffRules::CollectModifiers(Defender, Catalog);
	Hit = FSCDamageRules::ResolveHit(
		&Attacker, &Defender, 1.0, ESCDamageType::Physical, 1.0, Params, 0.25, {}, DefenderMods);
	TestEqual(TEXT("Real rock_guard caps damage reduction at ninety percent"), Hit.Amount, 13);
	TestEqual(TEXT("True damage uses MATK and coefficient"), FSCDamageRules::TrueDamage(&Attacker, 0.5), 20);
	TestEqual(TEXT("Healing uses MATK and coefficient"), FSCDamageRules::HealAmount(&Attacker, 0.5), 20);
	Attacker.ShieldPower = 0.2;
	TestEqual(
		TEXT("Shield amount includes shield power"), FSCDamageRules::ShieldAmount(&Attacker, TEXT("PATK"), 0.5), 60);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCShieldLayerRulesTest,
	"SC.Domain.TurnCombat.Shield.NewestCompatibleLayerRefreshCapAndExpiry",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCShieldLayerRulesTest::RunTest(const FString& Parameters)
{
	FSCCombatUnit Unit = FSCTurnCombatFixtures::MakeUnit(TEXT("ally_0"), ESCCombatSide::Ally);
	FSCCombatUnit Enemy = FSCTurnCombatFixtures::MakeUnit(TEXT("enemy_0"), ESCCombatSide::Enemy);
	TestTrue(
		TEXT("Generic shield applies"),
			FSCShieldRules::Apply(Unit, 20, 2, TEXT("generic"), TEXT("护盾"), TEXT("generic")).bSucceeded);
	TestTrue(
		TEXT("Typed shield applies"),
			FSCShieldRules::ApplyTyped(
				Unit, 30, 50, 3, TEXT("physical"), TEXT("物理护盾"), TEXT("physical"), TEXT("physical")).bSucceeded);
	const FSCShieldAbsorbResult Absorbed = FSCShieldRules::Absorb(Unit, 40, TEXT("physical"));
	TestEqual(TEXT("Latest compatible layers absorb forty"), Absorbed.Absorbed, 40);
	TestEqual(TEXT("Two layers were consumed"), Absorbed.Consumed.Num(), 2);
	TestEqual(
		TEXT("Newest physical layer is consumed first"), Absorbed.Consumed[0].SourceKey, FString(TEXT("physical")));
	TestEqual(TEXT("Physical layer absorbs thirty"), Absorbed.Consumed[0].Amount, 30);
	TestEqual(TEXT("Older generic layer absorbs overflow"), Absorbed.Consumed[1].Amount, 10);
	TestTrue(TEXT("Ten generic shield remains"), FMath::IsNearlyEqual(Unit.Shield, 10.0));

	const FSCShieldApplyResult Refreshed =
		FSCShieldRules::Apply(Unit, 5, 1, TEXT("generic"), TEXT("新护盾"), TEXT("new"));
	TestTrue(TEXT("Same source key refreshes"), Refreshed.bRefreshed);
	TestTrue(
		TEXT("Ordinary refresh keeps the larger value instead of adding"), FMath::IsNearlyEqual(Unit.Shield, 10.0));
	TestEqual(TEXT("Ordinary refresh keeps the longer remaining duration"), Unit.Shields[0].Turns, 2);
	TestEqual(TEXT("Latest display metadata wins"), Unit.Shields[0].ColorKey, FString(TEXT("new")));

	FSCCombatUnit Typed = FSCTurnCombatFixtures::MakeUnit(TEXT("typed"), ESCCombatSide::Ally);
	FSCShieldRules::ApplyTyped(Typed, 40, 50, 2, TEXT("ward"), TEXT("ward"), TEXT("generic"), TEXT("magical"));
	FSCShieldRules::ApplyTyped(Typed, 20, 50, 3, TEXT("ward"), TEXT("ward"), TEXT("generic"), TEXT("magical"));
	TestTrue(TEXT("Typed refresh stacks up to its provider cap"), FMath::IsNearlyEqual(Typed.Shield, 50.0));
	const FSCShieldAbsorbResult Ignored = FSCShieldRules::Absorb(Typed, 20, TEXT("physical"));
	TestEqual(TEXT("Magical shield ignores physical damage"), Ignored.Absorbed, 0);
	TestTrue(TEXT("Ignored typed shield remains intact"), FMath::IsNearlyEqual(Typed.Shield, 50.0));

	FSCCombatUnit Capped = FSCTurnCombatFixtures::MakeUnit(TEXT("capped"), ESCCombatSide::Ally);
	for (int32 Index = 0; Index < 7; ++Index)
	{
		FSCShieldRules::Apply(Capped, 1, 2, FString::Printf(TEXT("s%d"), Index), TEXT("护盾"), TEXT("generic"));
	}
	TestEqual(TEXT("At most six shield layers remain"), Capped.Shields.Num(), FSCShieldRules::MaxLayers);
	TestEqual(TEXT("The oldest layer is trimmed"), Capped.Shields[0].SourceKey, FString(TEXT("s1")));

	FSCShieldRules::Apply(Unit, 4, 1, TEXT("short"), TEXT("short"), TEXT("generic"));
	const int32 BeforeOtherActor = Unit.Shields.Num();
	TestTrue(TEXT("Another unit's action does not tick shields"), FSCShieldRules::Tick(Unit, &Enemy).IsEmpty());
	TestEqual(TEXT("Other actor leaves shield layers unchanged"), Unit.Shields.Num(), BeforeOtherActor);
	const TArray<FSCShieldLayer> Expired = FSCShieldRules::Tick(Unit, &Unit);
	TestEqual(TEXT("Owner action expires the one-turn layer"), Expired.Num(), 1);
	TestEqual(TEXT("Expired layer identity is returned"), Expired[0].SourceKey, FString(TEXT("short")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCTrueDamageAndLethalTest,
	"SC.Domain.TurnCombat.Damage.TrueDamageBypassesShieldAndLethalClears",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCTrueDamageAndLethalTest::RunTest(const FString& Parameters)
{
	FSCCombatUnit Target = FSCTurnCombatFixtures::MakeUnit(TEXT("enemy_0"), ESCCombatSide::Enemy);
	Target.HP = 50.0;
	FSCShieldRules::Apply(Target, 100, 3, TEXT("ward"), TEXT("护盾"), TEXT("generic"));
	FSCDamageApplication Applied = FSCDamageRules::ApplyTrueDamage(&Target, 20);
	TestEqual(TEXT("True damage bypasses all shield"), Applied.Absorbed, 0);
	TestEqual(TEXT("True damage removes HP directly"), Applied.HPLoss, 20);
	TestTrue(TEXT("Bypassed shield remains"), FMath::IsNearlyEqual(Target.Shield, 100.0));
	Applied = FSCDamageRules::ApplyTrueDamage(&Target, 100);
	TestEqual(TEXT("HP loss clamps to remaining health"), Applied.HPLoss, 30);
	TestTrue(TEXT("Lethal damage marks the unit dead"), Applied.bLethal && !Target.IsAlive());
	TestTrue(TEXT("Lethal damage clears shield layers"), Target.Shields.IsEmpty() && Target.Shield == 0.0);
	TestEqual(TEXT("Dead units cannot be healed"), FSCDamageRules::ApplyHeal(&Target, 10), 0);
	return true;
}

#endif
