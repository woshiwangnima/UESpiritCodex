#include "Domain/TurnCombat/SCActionValueTimeline.h"

#include "Domain/TurnCombat/SCBuffRules.h"
#include "Domain/TurnCombat/SCCombatUnit.h"
#include "Domain/TurnCombat/SCDamageRules.h"
#include "Misc/AutomationTest.h"
#include "Tests/TurnCombat/SCTurnCombatFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	struct FReplayResult
	{
		TArray<FString> Events;
		double AllyHP = 0.0;
		double EnemyHP = 0.0;
		double Elapsed = 0.0;
		int32 AllyPoisonTurns = -1;
		int32 EnemyPoisonStacks = -1;
	};

	FReplayResult RunFixedCombatReplay()
	{
		FReplayResult Result;
		const FSCCombatParameters Parameters;
		const FSCBuffDefinitionCatalog Catalog = FSCTurnCombatFixtures::MakeSourceStatusCatalog();
		FSCCombatUnit Ally = FSCTurnCombatFixtures::MakeUnit(TEXT("ally_0"), ESCCombatSide::Ally, 0);
		FSCCombatUnit Enemy = FSCTurnCombatFixtures::MakeUnit(TEXT("enemy_0"), ESCCombatSide::Enemy, 0);
		Ally.MaxHP = Ally.HP = 500.0;
		Enemy.MaxHP = Enemy.HP = 500.0;
		Ally.SPD = 120.0;
		Enemy.SPD = 60.0;
		Ally.CritRate = Enemy.CritRate = 0.5;
		FSCBuffApplyOptions Poison;
		Poison.Stacks = 2;
		Poison.SourceUnitId = Ally.UnitId;
		FSCBuffRules::Apply(Enemy, Catalog, TEXT("poison"), Poison);
		FSCShieldRules::Apply(Ally, 60, 2, TEXT("fixture_shield"), TEXT("护盾"), TEXT("generic"));

		TArray<FSCCombatUnit*> Units = {&Ally, &Enemy};
		FSCActionValueTimeline Timeline;
		Timeline.SetStatusDefinitions(&Catalog);
		Timeline.Setup(Units, ESCCombatAdvantage::None, Parameters);
		const TArray<double> Rolls = {0.10, 0.90, 0.20, 0.80, 0.30, 0.70, 0.40, 0.60};
		for (int32 Action = 0; Action < Rolls.Num(); ++Action)
		{
			FSCActionValueNext Next = Timeline.Next(Units);
			if (!Next.Unit)
			{
				break;
			}
			FSCCombatUnit& Source = *Next.Unit;
			// battle_session.gd consumes the selected card before resolving the action.
			Timeline.Consume(&Source);
			FSCCombatUnit& Target = Source.UnitId == Ally.UnitId ? Enemy : Ally;
			const FSCDamageHitResult Hit = FSCDamageRules::ResolveHit(
				&Source, &Target, 1.0, ESCDamageType::Physical, 1.0, Parameters, Rolls[Action]);
			const FSCDamageApplication Applied = FSCDamageRules::ApplyDamage(&Target, Hit.Amount, TEXT("physical"));
			Result.Events.Add(
				FString::Printf(
					TEXT("%d|hit|%s|%s|%d|%d|%d"),
						Action + 1,
						*Source.UnitId,
						*Target.UnitId,
						Hit.Amount,
						Applied.Absorbed,
						Applied.HPLoss));
			for (FSCCombatUnit* Unit : Units)
			{
				const TArray<FSCBuffElapsedEvent> Elapsed = FSCBuffRules::ProcessTurnElapsed(*Unit, Catalog, &Source);
				for (const FSCBuffElapsedEvent& Event : Elapsed)
				{
					Result.Events.Add(
						FString::Printf(
							TEXT("%d|buff|%s|%d|%d"), Action + 1, *Event.BuffId, Event.Stacks, Event.Turns));
				}
				const TArray<FSCShieldLayer> Expired = FSCShieldRules::Tick(*Unit, &Source);
				for (const FSCShieldLayer& Layer : Expired)
				{
					Result.Events.Add(FString::Printf(TEXT("%d|shield|%s"), Action + 1, *Layer.SourceKey));
				}
			}
		}
		Result.AllyHP = Ally.HP;
		Result.EnemyHP = Enemy.HP;
		Result.Elapsed = Timeline.GetElapsed();
		Result.EnemyPoisonStacks = Enemy.GetStatusStacks(TEXT("poison"));
		return Result;
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCActionValueSetupTest,
	"SC.Domain.TurnCombat.ActionValue.OpeningAndRoundBoundaries",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCActionValueSetupTest::RunTest(const FString& Parameters)
{
	FSCCombatUnit Fast = FSCTurnCombatFixtures::MakeUnit(TEXT("ally_0"), ESCCombatSide::Ally);
	FSCCombatUnit Slow = FSCTurnCombatFixtures::MakeUnit(TEXT("enemy_0"), ESCCombatSide::Enemy);
	Fast.SPD = 120.0;
	Slow.SPD = 60.0;
	TArray<FSCCombatUnit*> Units = {&Fast, &Slow};
	const FSCCombatParameters Params;
	FSCActionValueTimeline Timeline;
	Timeline.Setup(Units, ESCCombatAdvantage::None, Params);
	TestTrue(
		TEXT("Fast opening AV is cost minus fifty"), FMath::IsNearlyEqual(Fast.AVRemaining, 10000.0 / 120.0 - 50.0));
	TestTrue(
		TEXT("Slow opening AV is cost minus fifty"), FMath::IsNearlyEqual(Slow.AVRemaining, 10000.0 / 60.0 - 50.0));
	TestTrue(
		TEXT("The first round marker starts at 100 AV"), FMath::IsNearlyEqual(Timeline.NextRoundMarker().AV, 100.0));
	const FSCActionValueNext First = Timeline.Next(Units);
	TestEqual(TEXT("The faster unit acts first"), First.Unit, static_cast<FSCCombatUnit*>(&Fast));
	TestEqual(TEXT("Opening does not leap to round two"), First.Round, 1);
	TestTrue(TEXT("99.999 is round one"), Timeline.RoundOf(99.999) == 1);
	TestTrue(TEXT("100 is round two"), Timeline.RoundOf(100.0) == 2);
	TestTrue(TEXT("249.999 is round two"), Timeline.RoundOf(249.999) == 2);
	TestTrue(TEXT("250 is round three"), Timeline.RoundOf(250.0) == 3);

	Timeline.Setup(Units, ESCCombatAdvantage::Player, Params);
	TestTrue(
		TEXT("Player advantage shifts ally cost earlier"),
			FMath::IsNearlyEqual(Fast.AVRemaining, (10000.0 / 120.0) * 0.7 - 50.0));
	TestTrue(
		TEXT("Player advantage shifts enemy cost later"),
			FMath::IsNearlyEqual(Slow.AVRemaining, (10000.0 / 60.0) * 1.3 - 50.0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCActionValueTiebreakTest,
	"SC.Domain.TurnCombat.ActionValue.TiebreakAndStatusSpeed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCActionValueTiebreakTest::RunTest(const FString& Parameters)
{
	FSCCombatUnit Enemy = FSCTurnCombatFixtures::MakeUnit(TEXT("enemy_0"), ESCCombatSide::Enemy, 0);
	FSCCombatUnit Ally = FSCTurnCombatFixtures::MakeUnit(TEXT("ally_0"), ESCCombatSide::Ally, 0);
	TArray<FSCCombatUnit*> Units = {&Enemy, &Ally};
	FSCActionValueTimeline Timeline;
	Timeline.Setup(Units, ESCCombatAdvantage::None, FSCCombatParameters());
	TestEqual(
		TEXT("Ally wins an exact AV and SPD tie regardless of input order"),
			Timeline.Next(Units).Unit,
			static_cast<FSCCombatUnit*>(&Ally));

	FSCBuffDefinition Haste;
	Haste.BuffId = TEXT("test_haste");
	Haste.DurationTurns = 2;
	Haste.Modifiers.Add(TEXT("SPD_RATIO"), 0.25);
	FSCBuffDefinitionCatalog Catalog;
	Catalog.SetDefinitions({Haste});
	FSCBuffRules::Apply(Ally, Catalog, Haste.BuffId);
	Timeline.SetStatusDefinitions(&Catalog);
	TestTrue(TEXT("Effective SPD includes buff modifiers"), FMath::IsNearlyEqual(Timeline.SpeedOf(Ally), 125.0));
	TestTrue(TEXT("AV cost uses effective rather than raw SPD"), FMath::IsNearlyEqual(Timeline.CostOf(Ally), 80.0));
	Timeline.Setup(Units, ESCCombatAdvantage::None, FSCCombatParameters());
	TestTrue(TEXT("Setup also uses modified SPD"), FMath::IsNearlyEqual(Ally.AVRemaining, 30.0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCActionValueInsertionTest,
	"SC.Domain.TurnCombat.ActionValue.InsertDelayAndSideEffectFreePreview",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCActionValueInsertionTest::RunTest(const FString& Parameters)
{
	FSCCombatUnit Ally = FSCTurnCombatFixtures::MakeUnit(TEXT("ally_0"), ESCCombatSide::Ally);
	FSCCombatUnit Enemy = FSCTurnCombatFixtures::MakeUnit(TEXT("enemy_0"), ESCCombatSide::Enemy);
	TArray<FSCCombatUnit*> Units = {&Ally, &Enemy};
	FSCActionValueTimeline Timeline;
	Timeline.Setup(Units, ESCCombatAdvantage::None, FSCCombatParameters());
	const double AllyBefore = Ally.AVRemaining;
	const double EnemyBefore = Enemy.AVRemaining;
	const TArray<FSCActionValueEntry> Preview = Timeline.Preview(Units, 6);
	const TArray<FSCActionValueEntry> Upcoming = Timeline.Upcoming(Units, 2);
	TestEqual(TEXT("Preview returns six cards"), Preview.Num(), 6);
	TestEqual(TEXT("Upcoming returns two cards per living unit"), Upcoming.Num(), 4);
	TestTrue(TEXT("Preview does not mutate ally AV"), FMath::IsNearlyEqual(Ally.AVRemaining, AllyBefore));
	TestTrue(TEXT("Upcoming does not mutate enemy AV"), FMath::IsNearlyEqual(Enemy.AVRemaining, EnemyBefore));
	TestTrue(TEXT("Preview does not advance elapsed time"), FMath::IsNearlyEqual(Timeline.GetElapsed(), 0.0));

	Timeline.Insert(&Enemy);
	TestTrue(TEXT("Insertion is tracked independently"), Timeline.IsInserted(Enemy.UnitId));
	const FSCActionValueNext Inserted = Timeline.Next(Units);
	TestEqual(TEXT("Inserted enemy acts next"), Inserted.Unit, static_cast<FSCCombatUnit*>(&Enemy));
	TestTrue(TEXT("Insertion consumes zero global AV"), FMath::IsNearlyEqual(Inserted.Delta, 0.0));
	TestTrue(TEXT("Insertion does not advance elapsed time"), FMath::IsNearlyEqual(Timeline.GetElapsed(), 0.0));
	Timeline.Consume(&Enemy);
	TestFalse(TEXT("Consuming the extra action clears insertion"), Timeline.IsInserted(Enemy.UnitId));
	TestTrue(TEXT("Consume restores one full cost"), FMath::IsNearlyEqual(Enemy.AVRemaining, 100.0));
	TestTrue(TEXT("Delay adds ratio times full cost"), FMath::IsNearlyEqual(Timeline.Delay(&Enemy, 0.25), 25.0));
	TestTrue(TEXT("Delayed AV is 125"), FMath::IsNearlyEqual(Enemy.AVRemaining, 125.0));
	TestTrue(TEXT("Negative delay is ignored"), FMath::IsNearlyEqual(Timeline.Delay(&Enemy, -1.0), 0.0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCTurnCombatDeterministicReplayTest,
	"SC.Domain.TurnCombat.FixedInputReplayMatchesEventsAndFinalState",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCTurnCombatDeterministicReplayTest::RunTest(const FString& Parameters)
{
	const FReplayResult A = RunFixedCombatReplay();
	const FReplayResult B = RunFixedCombatReplay();
	TestTrue(TEXT("The real-fixture replay produces combat events"), A.Events.Num() > 8);
	TestTrue(TEXT("Identical commands and critical rolls produce identical events"), A.Events == B.Events);
	TestTrue(TEXT("Final ally HP matches"), FMath::IsNearlyEqual(A.AllyHP, B.AllyHP));
	TestTrue(TEXT("Final enemy HP matches"), FMath::IsNearlyEqual(A.EnemyHP, B.EnemyHP));
	TestTrue(TEXT("Final AV elapsed matches"), FMath::IsNearlyEqual(A.Elapsed, B.Elapsed));
	TestEqual(TEXT("Final poison stacks match"), A.EnemyPoisonStacks, B.EnemyPoisonStacks);
	return true;
}

#endif
