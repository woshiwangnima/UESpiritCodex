#include "Domain/WorldTime/SCWorldClock.h"

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCWorldClockDefaultsTest,
	"SC.Domain.WorldClock.DefaultsToEightAM",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCWorldClockDefaultsTest::RunTest(const FString& Parameters)
{
	FSCWorldClock Clock;

	TestEqual(TEXT("A new clock starts on day 1 at 08:00"), Clock.GetTotalMinutes(), static_cast<int64>(480));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCWorldClockAdvanceMinutesTest,
	"SC.Domain.WorldClock.AdvanceMinutesRejectsInvalidDeltasWithoutMutation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCWorldClockAdvanceMinutesTest::RunTest(const FString& Parameters)
{
	FSCWorldClock Clock;

	TestTrue(TEXT("A positive delta advances the clock"), Clock.AdvanceMinutes(60));
	TestEqual(TEXT("The positive delta is applied"), Clock.GetTotalMinutes(), static_cast<int64>(540));

	TestFalse(TEXT("A negative delta is rejected"), Clock.AdvanceMinutes(-60));
	TestEqual(
		TEXT("A rejected negative delta does not mutate the clock"), Clock.GetTotalMinutes(), static_cast<int64>(540));

	TestFalse(TEXT("A delta that would overflow int64 is rejected"), Clock.AdvanceMinutes(MAX_int64));
	TestEqual(TEXT("A rejected overflow does not mutate the clock"), Clock.GetTotalMinutes(), static_cast<int64>(540));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCWorldClockRestTargetsTest,
	"SC.Domain.WorldClock.MinutesUntilRestMatchesAnchorRules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCWorldClockRestTargetsTest::RunTest(const FString& Parameters)
{
	FSCWorldClock DefaultClock;
	TestEqual(TEXT("08:00 rests to 17:00 in 540 minutes"), DefaultClock.MinutesUntilRest(17), 540);
	TestEqual(TEXT("08:00 rests to the next 05:00 in 1260 minutes"), DefaultClock.MinutesUntilRest(5), 1260);

	FSCWorldClock BeforeDawnClock;
	TestTrue(TEXT("Advance to day 2 at 04:00"), BeforeDawnClock.AdvanceMinutes(1200));
	TestEqual(TEXT("04:00 rests to 05:00 in 60 minutes"), BeforeDawnClock.MinutesUntilRest(5), 60);

	FSCWorldClock AfterDawnClock;
	TestTrue(TEXT("Advance to day 2 at 06:00"), AfterDawnClock.AdvanceMinutes(1320));
	TestEqual(TEXT("06:00 rests to the next 05:00 in 1380 minutes"), AfterDawnClock.MinutesUntilRest(5), 1380);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCWorldClockRestAtTargetTest,
	"SC.Domain.WorldClock.MinutesUntilRestAtTargetUsesNextDay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCWorldClockRestAtTargetTest::RunTest(const FString& Parameters)
{
	FSCWorldClock Clock;
	TestTrue(TEXT("Advance from 08:00 to 17:00"), Clock.AdvanceMinutes(540));
	TestEqual(TEXT("Resting at exactly 17:00 targets the next day"), Clock.MinutesUntilRest(17), 1440);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCWorldClockInvalidRestTargetTest,
	"SC.Domain.WorldClock.MinutesUntilRestRejectsInvalidTargetHour",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCWorldClockInvalidRestTargetTest::RunTest(const FString& Parameters)
{
	FSCWorldClock Clock;

	TestEqual(TEXT("Hour zero is not a supported rest target"), Clock.MinutesUntilRest(0), -1);
	TestEqual(
		TEXT("An invalid rest query does not mutate the clock"), Clock.GetTotalMinutes(), static_cast<int64>(480));
	return true;
}

#endif
