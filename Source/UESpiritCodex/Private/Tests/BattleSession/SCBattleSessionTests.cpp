#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Domain/BattleSession/SCBattleSession.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCBattleDuelTest,
	"SpiritCodex.BattleSession.Duel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSCBattleDuelTest::RunTest(const FString&)
{
	for (bool bWounded : {false, true})
	{
		FSCBattleSession Battle(42, bWounded ? 8 : 160);
		const FString Ally = Battle.GetAlly().UnitId;
		const FString Enemy = Battle.GetEnemy().UnitId;
		TestEqual(TEXT("faster unit opens"), Battle.CurrentActor(), Ally);
		TestEqual(
			TEXT("cannot attack friendly"),
				Battle.Submit(Ally, TEXT("SK_YL_BA"), Ally), FString(TEXT("illegal_target")));
		TestEqual(TEXT("no turn spent"), Battle.LastEvent().Sequence, 0);
		TestEqual(TEXT("no resource spent"), Battle.EarthPoints(), 3);
		for (int32 Turn = 0; Turn < 64 && Battle.Outcome() == ESCDuelState::Running; ++Turn)
		{
			const bool bPlayer = Battle.CurrentActor() == Ally;
			const bool bShield = !bWounded && Turn == 0;
			const FString Skill = bPlayer ? (bShield ? TEXT("SK_YL_AS") : TEXT("SK_YL_BA")) : TEXT("SK_SLIME_BOUNCE");
			if (!TestTrue(
					TEXT("legal action"),
						Battle.Submit(Battle.CurrentActor(), Skill, bPlayer && !bShield ? Enemy : Ally).IsEmpty()))
			{
				return false;
			}
			if (bShield)
			{
				TestEqual(TEXT("shield cost"), Battle.EarthPoints(), 2);
				TestEqual(TEXT("action energy"), Battle.EnergyPoints(), 60);
			}
			if (!bWounded && Turn == 1)
			{
				TestTrue(TEXT("armor intercepts bounce"), Battle.LastEvent().Damage.Absorbed > 0);
			}
		}
		TestTrue(TEXT("multiple actions"), Battle.LastEvent().Sequence > 2);
		TestTrue(
			TEXT("expected result"), Battle.Outcome() == (bWounded ? ESCDuelState::Defeat : ESCDuelState::Victory));
		TestEqual(
			TEXT("closed command window"), Battle.Submit(Ally, TEXT("SK_YL_BA"), Enemy), FString(TEXT("finished")));
	}
	FSCCombatUnit Sand, Gravel;
	Sand.UnitId = TEXT("CH_0004");
	Gravel.UnitId = TEXT("CH_0003");
	Sand.MATK = 100;
	Gravel.PATK = 50;
	FSCBattleSession::ApplyReservePair(Sand, Gravel, 2);
	TestEqual(TEXT("sand reads original attack"), Sand.MATK, 115.5);
	TestEqual(TEXT("gravel reads original magic"), Gravel.PATK, 81.0);
	return true;
}
#endif
