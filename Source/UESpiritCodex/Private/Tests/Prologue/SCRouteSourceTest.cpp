#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "World/Prologue/SCPrologueRoute.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCRouteSourceTest,
	"SC.Integration.Prologue.SourceRoute",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSCRouteSourceTest::RunTest(const FString&)
{
	using namespace SCPrologue;
	const FRoom* R = FindRoom(TEXT("prologue_walk"));
	if (!TestNotNull(TEXT("source entry"), R))
	{
		return false;
	}
	TestEqual(TEXT("spawn in UE XZ"), Point(*R, R->SpawnX, R->SpawnY), FVector(-8400, 0, -656));
	const FRoom* Quiet = FindRoom(TEXT("quiet_lane"));
	if (!TestNotNull(TEXT("neighbor"), Quiet))
	{
		return false;
	}
	TestEqual(TEXT("right seam"), Point(*R, 2400, 680), Point(*Quiet, 0, 680));
	FProgress State;
	TestFalse(TEXT("background tap"), State.Tap(true, false, true, 0));
	TestTrue(TEXT("touch"), State.Tap(true, true, true, 100));
	TestFalse(TEXT("echo mouse"), State.Tap(true, true, false, 179));
	for (int I = 1; I < 8; ++I)
	{
		State.Tap(true, true, false, 100 + 80 * I);
	}
	TestFalse(TEXT("eight still locked"), State.Abilities.Contains(TEXT("walk")));
	TestTrue(TEXT("nine"), State.Tap(true, true, false, 900));
	TestTrue(TEXT("walk only"), State.Abilities.Contains(TEXT("walk")) && State.Abilities.Num() == 1);
	TestFalse(TEXT("ten ignored"), State.Tap(true, true, false, 1000));
	const auto Rows = Catalog();
	auto ById = [&Rows](FName Id) { return Rows.FindByPredicate([Id](const FEntry& E) { return Id == FName(E.Id); }); };
	const FEntry *Gold = ById(
					 TEXT("quiet_gold_left")), *Silver = ById(TEXT("quiet_silver")), *Jump = ById(TEXT("quiet_left"));
	if (!Gold || !Silver || !Jump)
	{
		AddError(TEXT("missing authored instances"));
		return false;
	}
	TestFalse(TEXT("gold gated"), State.Collect(*Gold));
	TestTrue(TEXT("collect silver"), State.Collect(*Silver));
	TestTrue(TEXT("collect gold"), State.Collect(*Gold));
	TestFalse(TEXT("no duplicate award"), State.Collect(*Silver));
	TestEqual(TEXT("source denominations"), State.Credits, 80);
	TestTrue(TEXT("jump checkpoint"), State.Reach(*Jump));
	TestFalse(TEXT("repeat checkpoint"), State.Reach(*Jump));
	TestTrue(
		TEXT("jump separate from crouch"),
			State.Abilities.Contains(TEXT("jump")) && !State.Abilities.Contains(TEXT("crouch")));
	return true;
}
#endif
