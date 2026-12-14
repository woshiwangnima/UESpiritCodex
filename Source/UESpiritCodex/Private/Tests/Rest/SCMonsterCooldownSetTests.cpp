#include "World/Rest/SCMonsterCooldownSet.h"

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCMonsterCooldownSecondsToTicksTest,
	"SC.Domain.AnchorRest.CooldownSecondsToTicksMatchesGodotRounding",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCMonsterCooldownSecondsToTicksTest::RunTest(const FString& Parameters)
{
	int64 Ticks = -1;
	TestTrue(TEXT("Zero seconds is valid"), FSCMonsterCooldownSet::TrySecondsToTicks(0.0, Ticks));
	TestEqual(TEXT("Zero seconds becomes zero ticks"), Ticks, static_cast<int64>(0));
	TestTrue(TEXT("One simulation tick converts exactly"), FSCMonsterCooldownSet::TrySecondsToTicks(1.0 / 60.0, Ticks));
	TestEqual(TEXT("One tick remains one"), Ticks, static_cast<int64>(1));
	TestTrue(
		TEXT("Half a tick uses Godot round semantics"), FSCMonsterCooldownSet::TrySecondsToTicks(0.5 / 60.0, Ticks));
	TestEqual(TEXT("Half a tick rounds up"), Ticks, static_cast<int64>(1));
	TestTrue(TEXT("Less than half a tick is valid"), FSCMonsterCooldownSet::TrySecondsToTicks(0.49 / 60.0, Ticks));
	TestEqual(TEXT("Less than half a tick rounds down"), Ticks, static_cast<int64>(0));
	TestTrue(TEXT("Ninety seconds converts"), FSCMonsterCooldownSet::TrySecondsToTicks(90.0, Ticks));
	TestEqual(TEXT("Ninety seconds is 5400 ticks at 60 Hz"), Ticks, static_cast<int64>(5400));
	TestFalse(TEXT("NaN is rejected"), FSCMonsterCooldownSet::TrySecondsToTicks(NAN, Ticks));
	TestFalse(TEXT("Infinity is rejected"), FSCMonsterCooldownSet::TrySecondsToTicks(INFINITY, Ticks));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCMonsterCooldownRestDeltaTest,
	"SC.Domain.AnchorRest.CooldownDeltasMatchSourceSamples",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCMonsterCooldownRestDeltaTest::RunTest(const FString& Parameters)
{
	FSCMonsterCooldownSet Cooldowns;
	TestTrue(
		TEXT("The 90-second source slime cooldown is installed"),
			Cooldowns.SetCooldownSeconds(TEXT("start_room"), TEXT("mon_start_slime_a"), 90.0));
	TestTrue(
		TEXT("A second 200-second cooldown is installed"),
			Cooldowns.SetCooldownSeconds(TEXT("start_room"), TEXT("mon_start_stalker_a"), 200.0));

	TArray<FString> Expired;
	TestTrue(TEXT("03:00 to dawn advances 120 game minutes"), Cooldowns.ElapseRest(120, 1.0, &Expired));
	TestFalse(
		TEXT("Ninety seconds expires during the 120-second rest"),
			Cooldowns.IsCoolingDown(TEXT("start_room"), TEXT("mon_start_slime_a")));
	TestEqual(
		TEXT("The second monster has 4800 ticks left"),
			Cooldowns.GetRemainingTicks(TEXT("start_room"), TEXT("mon_start_stalker_a")), static_cast<int64>(4800));
	TestEqual(
		TEXT("The second monster has 80 seconds left"),
			Cooldowns.GetRemainingSeconds(TEXT("start_room"), TEXT("mon_start_stalker_a")), 80.0);
	TestEqual(TEXT("Only one cooldown expired"), Expired.Num(), 1);
	TestEqual(TEXT("The expiry key is room/instance"), Expired[0], FString(TEXT("start_room/mon_start_slime_a")));

	FSCMonsterCooldownSet DuskCooldowns;
	TestTrue(
		TEXT("A 1000-second cooldown is installed"),
			DuskCooldowns.SetCooldownSeconds(TEXT("start_room"), TEXT("dusk_target"), 1000.0));
	TestTrue(TEXT("08:00 to dusk advances 540 minutes"), DuskCooldowns.ElapseRest(540, 1.0));
	TestEqual(
		TEXT("540 game minutes consume 32400 ticks"),
			DuskCooldowns.GetRemainingTicks(TEXT("start_room"), TEXT("dusk_target")), static_cast<int64>(27600));
	TestEqual(
		TEXT("The remaining cooldown is 460 seconds"),
			DuskCooldowns.GetRemainingSeconds(TEXT("start_room"), TEXT("dusk_target")), 460.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCMonsterCooldownScaleAndOrderTest,
	"SC.Domain.AnchorRest.CooldownUsesConfiguredTimeScaleAndStableOrder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCMonsterCooldownScaleAndOrderTest::RunTest(const FString& Parameters)
{
	FSCMonsterCooldownSet Cooldowns;
	Cooldowns.SetCooldownSeconds(TEXT("z_room"), TEXT("b"), 20.0);
	Cooldowns.SetCooldownSeconds(TEXT("a_room"), TEXT("z"), 90.0);
	Cooldowns.SetCooldownSeconds(TEXT("a_room"), TEXT("a"), 10.0);

	TArray<FString> Expired;
	TestTrue(TEXT("A positive fractional source time scale is accepted"), Cooldowns.ElapseRest(60, 0.5, &Expired));
	TestEqual(
		TEXT("60 game minutes at 0.5 seconds/minute consume 1800 ticks"),
			Cooldowns.GetRemainingTicks(TEXT("a_room"), TEXT("z")), static_cast<int64>(3600));
	TestEqual(
		TEXT("The scaled remainder is 60 seconds"), Cooldowns.GetRemainingSeconds(TEXT("a_room"), TEXT("z")), 60.0);
	TestEqual(TEXT("Two shorter cooldowns expire"), Expired.Num(), 2);
	TestEqual(TEXT("Expiry order follows stable room/id ordering"), Expired[0], FString(TEXT("a_room/a")));
	TestEqual(TEXT("Second expiry follows stable room/id ordering"), Expired[1], FString(TEXT("z_room/b")));
	TestEqual(TEXT("Only the unexpired row remains"), Cooldowns.GetEntries().Num(), 1);
	TestEqual(TEXT("The remaining row is stable"), Cooldowns.GetEntries()[0].GetKey(), FString(TEXT("a_room/z")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCMonsterCooldownInvalidDeltaTest,
	"SC.Domain.AnchorRest.InvalidCooldownDeltaDoesNotMutate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCMonsterCooldownInvalidDeltaTest::RunTest(const FString& Parameters)
{
	FSCMonsterCooldownSet Cooldowns;
	TestTrue(TEXT("Initial cooldown is valid"), Cooldowns.SetCooldownSeconds(TEXT("start_room"), TEXT("slime"), 90.0));
	TestFalse(TEXT("Negative game minutes are rejected"), Cooldowns.ElapseRest(-1, 1.0));
	TestEqual(
		TEXT("Negative delta does not mutate cooldown"),
			Cooldowns.GetRemainingTicks(TEXT("start_room"), TEXT("slime")), static_cast<int64>(5400));
	TestFalse(TEXT("Zero time scale is rejected"), Cooldowns.ElapseRest(60, 0.0));
	TestFalse(TEXT("Negative time scale is rejected"), Cooldowns.ElapseRest(60, -1.0));
	TestFalse(TEXT("NaN time scale is rejected"), Cooldowns.ElapseRest(60, NAN));
	TestFalse(TEXT("Overflowing time scale is rejected"), Cooldowns.ElapseRest(1440, TNumericLimits<double>::Max()));
	TestEqual(
		TEXT("All rejected deltas preserve the cooldown"),
			Cooldowns.GetRemainingTicks(TEXT("start_room"), TEXT("slime")), static_cast<int64>(5400));
	TestFalse(
		TEXT("Negative cooldown seconds are rejected"),
			Cooldowns.SetCooldownSeconds(TEXT("start_room"), TEXT("slime"), -1.0));
	TestFalse(TEXT("Empty room IDs are rejected"), Cooldowns.SetCooldownTicks(TEXT(""), TEXT("slime"), 60));
	TestFalse(TEXT("Empty monster IDs are rejected"), Cooldowns.SetCooldownTicks(TEXT("start_room"), TEXT(""), 60));
	return true;
}

#endif
