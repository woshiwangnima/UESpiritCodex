#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "World/ExplorationPlayer/SCJumpBuffer.h"
#include "Domain/BattleSession/SCBattleSession.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCJumpWindowTest,
	"SpiritCodex.PrologueParity.JumpWindow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSCJumpWindowTest::RunTest(const FString&)
{
	FSCJumpBuffer B;
	TestFalse(TEXT("No press"), B.Update(0, false, true));
	TestTrue(TEXT("Press"), B.Update(0, true, true));
	TestTrue(TEXT("Release before landing retains intent"), B.Update(.11f, false, true));
	TestFalse(TEXT("Expired before landing"), B.Update(.02f, false, true));
	TestFalse(TEXT("Locked press"), B.Update(0, true, false));
	TestFalse(TEXT("Unlock does not replay"), B.Update(0, false, true));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCLookoutPassTest,
	"SpiritCodex.PrologueParity.LookoutPass",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSCLookoutPassTest::RunTest(const FString&)
{
	FSCBattleSession B(1);
	const FString Ally = B.GetAlly().UnitId, Enemy = B.GetEnemy().UnitId;
	TestEqual(TEXT("Non-owner"), B.Submit(Enemy, TEXT("pass"), {}), FString(TEXT("wrong_actor")));
	TestEqual(TEXT("Pass cannot target"), B.Submit(Ally, TEXT("pass"), Enemy), FString(TEXT("illegal_target")));
	TestEqual(TEXT("Rejections leave sequence unchanged"), B.LastEvent().Sequence, 0);
	TestTrue(TEXT("Owned targetless pass"), B.Submit(Ally, TEXT("pass"), {}).IsEmpty());
	TestEqual(TEXT("Consumes AV"), B.CurrentActor(), Enemy);
	TestEqual(TEXT("Enemy HP unchanged"), B.GetEnemy().HP, 40.0);
	TestEqual(TEXT("No energy"), B.EnergyPoints(), 0);
	TestEqual(TEXT("No earth gain"), B.EarthPoints(), 3);
	TestEqual(TEXT("Enemy cannot use player pass"), B.Submit(Enemy, TEXT("pass"), {}), FString(TEXT("unknown_skill")));
	return true;
}
#endif
