#include "Domain/TurnCombat/SCBuffRules.h"

#include "Domain/TurnCombat/SCCombatUnit.h"
#include "Misc/AutomationTest.h"
#include "Tests/TurnCombat/SCTurnCombatFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCBuffSourceDefinitionsTest,
	"SC.Domain.TurnCombat.Buff.SourceDefinitionsAndLegacyStacking",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCBuffSourceDefinitionsTest::RunTest(const FString& Parameters)
{
	const FSCBuffDefinitionCatalog Catalog = FSCTurnCombatFixtures::MakeSourceStatusCatalog();
	TestEqual(TEXT("The pinned status table has fourteen rows"), Catalog.GetOrderedIds().Num(), 14);
	TestTrue(TEXT("The real table passes validation"), Catalog.Validate().IsEmpty());
	TestEqual(TEXT("Poison uses three stacks"), Catalog.GetMaxStacks(TEXT("poison")), 3);
	TestEqual(
		TEXT("Taunt uses creator duration"),
			static_cast<int32>(
				Catalog.Find(TEXT("taunt"))->DurationType), static_cast<int32>(ESCBuffDurationType::Creator));

	FSCCombatUnit Unit = FSCTurnCombatFixtures::MakeUnit(TEXT("enemy_0"), ESCCombatSide::Enemy);
	FSCBuffApplyOptions Options;
	Options.SourceUnitId = TEXT("ally_0");
	Options.Turns = 2;
	FSCBuffApplyResult Applied = FSCBuffRules::Apply(Unit, Catalog, TEXT("poison"), Options);
	TestTrue(TEXT("The first poison application succeeds"), Applied.bSucceeded && Applied.bCreated);
	TestEqual(TEXT("The first stack uses the override"), Applied.Turns, 2);
	const int64 StableInstanceId = Applied.InstanceId;

	Options.Turns = 3;
	Applied = FSCBuffRules::Apply(Unit, Catalog, TEXT("poison"), Options);
	TestEqual(TEXT("Repeated poison adds a stack"), Applied.Stacks, 2);
	TestEqual(TEXT("Legacy stack_mode still refreshes rather than adding duration"), Applied.Turns, 3);
	TestEqual(TEXT("Stacking preserves instance identity"), Applied.InstanceId, StableInstanceId);

	Options.Stacks = 4;
	Applied = FSCBuffRules::Apply(Unit, Catalog, TEXT("poison"), Options);
	TestEqual(TEXT("Poison clamps at three stacks"), Applied.Stacks, 3);
	TestTrue(TEXT("The legacy refreshed-field comparison is retained"), Applied.bRefreshed);

	const TMap<FString, double> Modifiers = FSCBuffRules::CollectModifiers(Unit, Catalog);
	TestTrue(TEXT("Unknown poison modifiers are not invented"), Modifiers.Num() == 0);
	FSCBuffRules::Apply(Unit, Catalog, TEXT("rock_resonance"), Options);
	TestEqual(
		TEXT("A real infinite buff contributes per-stack PATK"),
			FSCBuffRules::CollectModifiers(Unit, Catalog).FindRef(TEXT("PATK_RATIO")), 0.12);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCBuffAddRuleMatrixTest,
	"SC.Domain.TurnCombat.Buff.AddStackDurationMatrix",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCBuffAddRuleMatrixTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("stack adds turns"), FSCBuffRules::MergeTurns(ESCBuffAddStackRule::Stack, 2, 3), 5);
	TestEqual(TEXT("refresh replaces turns"), FSCBuffRules::MergeTurns(ESCBuffAddStackRule::Refresh, 2, 3), 3);
	TestEqual(TEXT("keep preserves turns"), FSCBuffRules::MergeTurns(ESCBuffAddStackRule::Keep, 2, 3), 2);
	TestEqual(TEXT("max takes the longer duration"), FSCBuffRules::MergeTurns(ESCBuffAddStackRule::Max, 2, 3), 3);
	TestEqual(TEXT("min takes the shorter duration"), FSCBuffRules::MergeTurns(ESCBuffAddStackRule::Min, 2, 3), 2);
	TestEqual(
		TEXT("negative stacked duration clamps to zero"),
			FSCBuffRules::MergeTurns(ESCBuffAddStackRule::Stack, 1, -3),
			0);

	FSCBuffDefinition Legacy = *FSCTurnCombatFixtures::MakeSourceStatusCatalog().Find(TEXT("poison"));
	Legacy.DurationOnAddStack.Reset();
	Legacy.LegacyStackMode = TEXT("refresh");
	TestEqual(
		TEXT("Legacy refresh also maps to refresh"),
			static_cast<int32>(FSCBuffRules::ResolveAddRule(Legacy)),
			static_cast<int32>(ESCBuffAddStackRule::Refresh));
	Legacy.LegacyStackMode = TEXT("keep");
	TestEqual(
		TEXT("Direct legacy keep passes through like buff_rules.gd"),
			static_cast<int32>(FSCBuffRules::ResolveAddRule(Legacy)),
			static_cast<int32>(ESCBuffAddStackRule::Keep));
	Legacy.LegacyStackMode = TEXT("max");
	TestEqual(
		TEXT("Direct legacy max passes through like buff_rules.gd"),
			static_cast<int32>(FSCBuffRules::ResolveAddRule(Legacy)),
			static_cast<int32>(ESCBuffAddStackRule::Max));
	Legacy.LegacyStackMode = TEXT("min");
	TestEqual(
		TEXT("Direct legacy min passes through like buff_rules.gd"),
			static_cast<int32>(FSCBuffRules::ResolveAddRule(Legacy)),
			static_cast<int32>(ESCBuffAddStackRule::Min));
	Legacy.DurationOnAddStack = ESCBuffAddStackRule::Keep;
	TestEqual(
		TEXT("An explicit new rule takes precedence"),
			static_cast<int32>(FSCBuffRules::ResolveAddRule(Legacy)),
			static_cast<int32>(ESCBuffAddStackRule::Keep));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCBuffDurationOwnershipTest,
	"SC.Domain.TurnCombat.Buff.DurationOwnershipMatrix",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCBuffDurationOwnershipTest::RunTest(const FString& Parameters)
{
	FSCCombatUnit Bearer = FSCTurnCombatFixtures::MakeUnit(TEXT("ally_0"), ESCCombatSide::Ally, 0);
	FSCCombatUnit Ally = FSCTurnCombatFixtures::MakeUnit(TEXT("ally_1"), ESCCombatSide::Ally, 1);
	FSCCombatUnit Foe = FSCTurnCombatFixtures::MakeUnit(TEXT("enemy_0"), ESCCombatSide::Enemy, 0);
	FSCCombatUnit OtherFoe = FSCTurnCombatFixtures::MakeUnit(TEXT("enemy_1"), ESCCombatSide::Enemy, 1);
	const TArray<FSCCombatUnit*> Actors = {&Bearer, &Ally, &Foe, &OtherFoe};
	struct FCase
	{
		ESCBuffDurationType Type;
		TArray<bool> Expected;
	};
	const TArray<FCase> Cases = {
		{ESCBuffDurationType::Owner, {true, false, false, false}},
		{ESCBuffDurationType::Character, {true, true, true, true}},
		{ESCBuffDurationType::Creator, {false, false, true, false}},
		{ESCBuffDurationType::Friendly, {true, true, false, false}},
		{ESCBuffDurationType::Enemy, {false, false, true, true}}};
	FSCBuffInstance Instance(TEXT("poison"), 1, 3, TEXT("enemy_0"));
	for (const FCase& Case : Cases)
	{
		FSCBuffDefinition Definition;
		Definition.DurationType = Case.Type;
		for (int32 Index = 0; Index < Actors.Num(); ++Index)
		{
			TestEqual(
				FString::Printf(
					TEXT("Duration %d actor %d"), static_cast<int32>(Case.Type), Index),
					FSCBuffRules::ShouldTick(Definition, Instance, &Bearer, Actors[Index]),
					Case.Expected[Index]);
		}
	}

	FSCBuffDefinition Friendly;
	Friendly.DurationType = ESCBuffDurationType::Friendly;
	TestTrue(
		TEXT("Friendly on an enemy still ticks on an ally action"),
			FSCBuffRules::ShouldTick(Friendly, Instance, &Foe, &Ally));
	TestFalse(
		TEXT("Friendly on an enemy does not tick on an enemy action"),
			FSCBuffRules::ShouldTick(Friendly, Instance, &Foe, &Foe));

	FSCBuffDefinition Infinite = *FSCTurnCombatFixtures::MakeSourceStatusCatalog().Find(TEXT("rock_guard"));
	TestFalse(
		TEXT("Infinite definitions never elapse"), FSCBuffRules::ShouldTick(Infinite, Instance, &Bearer, &Bearer));
	Instance.bLockedTurns = true;
	Friendly.bInfinite = false;
	TestFalse(TEXT("Locked turns never elapse"), FSCBuffRules::ShouldTick(Friendly, Instance, &Bearer, &Bearer));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCBuffExpiryMatrixTest,
	"SC.Domain.TurnCombat.Buff.LastTurnReduceHalveAndRestart",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCBuffExpiryMatrixTest::RunTest(const FString& Parameters)
{
	const FSCBuffDefinitionCatalog Catalog = FSCTurnCombatFixtures::MakeSourceStatusCatalog();
	FSCCombatUnit Unit = FSCTurnCombatFixtures::MakeUnit(TEXT("enemy_0"), ESCCombatSide::Enemy);
	FSCBuffApplyOptions Options;
	Options.Stacks = 3;
	Options.Turns = 1;
	FSCBuffRules::Apply(Unit, Catalog, TEXT("poison"), Options);

	TArray<FSCBuffElapsedEvent> Events = FSCBuffRules::ProcessTurnElapsed(Unit, Catalog, &Unit);
	TestEqual(TEXT("The final turn emits one event"), Events.Num(), 1);
	TestFalse(TEXT("Reduce does not clear a multi-stack poison"), Events[0].bExpired);
	TestEqual(TEXT("Poison loses exactly one stack"), Events[0].Stacks, 2);
	TestEqual(TEXT("The retained poison restarts at its defined three turns"), Unit.GetStatusTurns(TEXT("poison")), 3);

	Unit.FindStatus(TEXT("poison"))->RemainingTurns = 1;
	Events = FSCBuffRules::ProcessTurnElapsed(Unit, Catalog, &Unit);
	TestEqual(TEXT("The next expiry reduces to one stack"), Unit.GetStatusStacks(TEXT("poison")), 1);
	Unit.FindStatus(TEXT("poison"))->RemainingTurns = 1;
	Events = FSCBuffRules::ProcessTurnElapsed(Unit, Catalog, &Unit);
	TestTrue(TEXT("The last stack expires"), Events[0].bExpired);
	TestTrue(TEXT("An expired final stack is removed"), Unit.Statuses.IsEmpty());

	FSCBuffDefinition Definition;
	FSCBuffInstance ThreeStacks(TEXT("test"), 3, 0, TEXT(""));
	Definition.StackOnDurationEnd = ESCBuffDurationEndRule::HalveCeil;
	TestEqual(TEXT("Odd stacks halve upward"), FSCBuffRules::OnDurationEnd(Definition, ThreeStacks).Stacks, 2);
	Definition.StackOnDurationEnd = ESCBuffDurationEndRule::HalveFloor;
	TestEqual(TEXT("Odd stacks halve downward"), FSCBuffRules::OnDurationEnd(Definition, ThreeStacks).Stacks, 1);
	Definition.StackOnDurationEnd = ESCBuffDurationEndRule::Clear;
	TestTrue(TEXT("Clear always expires"), FSCBuffRules::OnDurationEnd(Definition, ThreeStacks).bExpired);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCBuffLockConsumeDescribeTest,
	"SC.Domain.TurnCombat.Buff.LocksConsumeAndDescription",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCBuffLockConsumeDescribeTest::RunTest(const FString& Parameters)
{
	const FSCBuffDefinitionCatalog Catalog = FSCTurnCombatFixtures::MakeSourceStatusCatalog();
	FSCCombatUnit Unit = FSCTurnCombatFixtures::MakeUnit(TEXT("ally_0"), ESCCombatSide::Ally);
	FSCBuffApplyOptions Options;
	Options.Stacks = 2;
	Options.SourceUnitId = TEXT("ally_1");
	Options.bLockedStacks = true;
	FSCBuffRules::Apply(Unit, Catalog, TEXT("earth_mark"), Options);
	Options.Stacks = 3;
	Options.SourceUnitId = TEXT("enemy_0");
	const FSCBuffApplyResult Locked = FSCBuffRules::Apply(Unit, Catalog, TEXT("earth_mark"), Options);
	TestEqual(TEXT("Locked stacks reject additional layers without failure"), Locked.Stacks, 2);
	TestEqual(
		TEXT("Locked stacks also keep the original creator"),
			Unit.FindStatus(TEXT("earth_mark"))->SourceUnitId, FString(TEXT("ally_1")));

	TestEqual(
		TEXT("Consume removes the available partial amount"), FSCBuffRules::Consume(Unit, TEXT("earth_mark"), 3), 2);
	TestEqual(TEXT("Consumed status is removed"), Unit.GetStatusStacks(TEXT("earth_mark")), 0);

	const FSCBuffDefinition* Poison = Catalog.Find(TEXT("poison"));
	const FSCBuffInstance Instance(TEXT("poison"), 2, 1, TEXT("ally_0"));
	TestEqual(
		TEXT("Description placeholders use source formatting"),
			FSCBuffRules::Describe(Instance, *Poison),
			FString(TEXT("每回合损失 5% 最大生命（2 层，剩 1 回合）")));
	const FSCBuffInstance Infinite(TEXT("atk_up"), 1, 0, TEXT(""));
	TestEqual(
		TEXT("Infinite description uses the infinity symbol"),
			FSCBuffRules::Describe(Infinite, *Catalog.Find(TEXT("atk_up"))), FString(TEXT("攻击 20%（∞ 回合）")));

	FSCCombatUnit Dead = FSCTurnCombatFixtures::MakeUnit(TEXT("dead"), ESCCombatSide::Enemy);
	Dead.HP = 0.0;
	Dead.bAlive = false;
	TestEqual(
		TEXT("Dead targets reject application"),
			FSCBuffRules::Apply(Dead, Catalog, TEXT("poison")).Error, FString(TEXT("target_dead")));
	TestEqual(
		TEXT("Unknown definitions reject application"),
			FSCBuffRules::Apply(Unit, Catalog, TEXT("missing")).Error, FString(TEXT("unknown_status")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCBuffCharacterElapsedTest,
	"SC.Domain.TurnCombat.Buff.CharacterCountsBothSides",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCBuffCharacterElapsedTest::RunTest(const FString& Parameters)
{
	FSCBuffDefinition Definition;
	Definition.BuffId = TEXT("test_character");
	Definition.Category = ESCBuffCategory::Debuff;
	Definition.DurationTurns = 3;
	Definition.MaxStacks = 3;
	Definition.DurationType = ESCBuffDurationType::Character;
	FSCBuffDefinitionCatalog Catalog;
	Catalog.SetDefinitions({Definition});

	FSCCombatUnit Bearer = FSCTurnCombatFixtures::MakeUnit(TEXT("ally_0"), ESCCombatSide::Ally, 0);
	FSCCombatUnit Ally = FSCTurnCombatFixtures::MakeUnit(TEXT("ally_1"), ESCCombatSide::Ally, 1);
	FSCCombatUnit Enemy = FSCTurnCombatFixtures::MakeUnit(TEXT("enemy_0"), ESCCombatSide::Enemy, 0);
	FSCBuffRules::Apply(Bearer, Catalog, Definition.BuffId);
	TestEqual(
		TEXT("Owner action ticks character duration"),
			FSCBuffRules::ProcessTurnElapsed(Bearer, Catalog, &Bearer)[0].Turns,
			2);
	TestEqual(
		TEXT("Enemy action ticks character duration"),
			FSCBuffRules::ProcessTurnElapsed(Bearer, Catalog, &Enemy)[0].Turns,
			1);
	const TArray<FSCBuffElapsedEvent> Final = FSCBuffRules::ProcessTurnElapsed(Bearer, Catalog, &Ally);
	TestTrue(
		TEXT("Third action on either side expires character duration"), Final[0].bExpired && Bearer.Statuses.IsEmpty());
	return true;
}

#endif
