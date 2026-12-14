#if WITH_DEV_AUTOMATION_TESTS

#include "Domain/BattleSession/SCBattleSession.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCBattleRetreatTest,
	"SC.Domain.BattleSession.Retreat",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSCBattleRetreatTest::RunTest(const FString& Parameters)
{
	FSCBattleSession Battle(19);
	const FString AllyId = Battle.GetAlly().UnitId;
	const FString EnemyId = Battle.GetEnemy().UnitId;
	const int32 StartingEarth = Battle.EarthPoints();
	const int32 StartingSequence = Battle.LastEvent().Sequence;
	TestFalse(TEXT("Enemy cannot retreat on behalf of the party"), Battle.Submit(EnemyId, TEXT("escape"), {}).IsEmpty());
	TestFalse(TEXT("Retreat has no target"), Battle.Submit(AllyId, TEXT("escape"), EnemyId).IsEmpty());
	TestEqual(TEXT("Rejected commands emit no event"), Battle.LastEvent().Sequence, StartingSequence);
	TestTrue(TEXT("Retreat succeeds"), Battle.Submit(AllyId, TEXT("escape"), {}).IsEmpty());
	TestTrue(TEXT("Separate terminal outcome"), Battle.Outcome() == ESCDuelState::Retreat);
	TestTrue(TEXT("No next actor"), Battle.CurrentActor().IsEmpty());
	TestEqual(TEXT("No element cost"), Battle.EarthPoints(), StartingEarth);
	TestFalse(TEXT("Cannot retreat twice"), Battle.Submit(AllyId, TEXT("escape"), {}).IsEmpty());
	TestEqual(TEXT("One committed event"), Battle.LastEvent().Sequence, StartingSequence + 1);
	return true;
}

#endif
