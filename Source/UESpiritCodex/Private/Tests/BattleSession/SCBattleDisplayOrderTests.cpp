#if WITH_DEV_AUTOMATION_TESTS

#include "Domain/BattleSession/SCBattleSession.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCBattleDisplayOrderTest,
	"SC.Domain.BattleSession.DisplayOrder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSCBattleDisplayOrderTest::RunTest(const FString& Parameters)
{
	FSCCombatUnit Fast, Slow;
	Fast.UnitId = TEXT("fast");
	Slow.UnitId = TEXT("slow");
	Fast.HP = Slow.HP = 100.0;
	Fast.SPD = 200.0;
	Slow.SPD = 40.0;
	Fast.AVRemaining = 0.0;
	Slow.AVRemaining = 130.0;
	FSCActionValueTimeline Timeline;
	const auto Rows = Timeline.DisplayOrder({&Fast, &Slow}, Fast.UnitId);
	if (!TestEqual(TEXT("Current card, three fast turns and one slow turn"), Rows.Num(), 5))
	{
		return false;
	}
	TestEqual(TEXT("Current card"), Rows[0].UnitId, Fast.UnitId);
	TestEqual(TEXT("Fast unit acts again before slow unit"), Rows[3].AV, 100.0);
	TestEqual(TEXT("Last unseen unit"), Rows[4].UnitId, Slow.UnitId);
	TestEqual(TEXT("Cumulative AV"), Rows[4].AV, 130.0);
	TestEqual(TEXT("Preview does not advance slow unit"), Slow.AVRemaining, 130.0);
	TestEqual(TEXT("Preview does not consume fast turn"), Fast.AVRemaining, 0.0);
	TestEqual(TEXT("Preview does not advance clock"), Timeline.GetElapsed(), 0.0);

	FSCBattleSession Session(19);
	Session.Submit(Session.GetAlly().UnitId, TEXT("escape"), {});
	TestTrue(TEXT("Finished sessions have no queue"), Session.GetDisplayOrder().IsEmpty());
	return true;
}

#endif
