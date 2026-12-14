#include "World/Rest/SCAnchorRestService.h"

#include "Misc/AutomationTest.h"
#include "Tests/Rest/SCAnchorRestTestSaveAdapter.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	FSCWorldClock MakeClockAt(int64 TotalMinutes)
	{
		FSCWorldClock Clock;
		const bool bAdvanced = Clock.AdvanceMinutes(TotalMinutes - 480);
		check(bAdvanced);
		return Clock;
	}

	FSCAnchorRestRequest MakeValidRequest(ESCAnchorRestTarget Target = ESCAnchorRestTarget::Dawn)
	{
		FSCAnchorRestRequest Request;
		Request.AnchorId = TEXT("anchor_start");
		Request.AnchorRoomId = TEXT("start_room");
		Request.Target = Target;
		Request.bIsAnchorActivated = true;
		return Request;
	}

	FSCAnchorRestInteractionContext MakeValidContext()
	{
		FSCAnchorRestInteractionContext Context;
		Context.CurrentRoomId = TEXT("start_room");
		Context.CurrentInteractableId = TEXT("anchor_start");
		Context.bIsInRange = true;
		return Context;
	}
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCAnchorRestGatesTest,
	"SC.Domain.AnchorRest.RejectsCurrentRangeActivationAndDangerGatesWithoutWrites",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCAnchorRestGatesTest::RunTest(const FString& Parameters)
{
	TSharedRef<FSCAnchorRestTestSaveAdapter> Adapter = MakeShared<FSCAnchorRestTestSaveAdapter>();
	FSCAnchorRestService Service;
	TestTrue(TEXT("The test save adapter is configured"), Service.Configure(Adapter));
	FSCWorldClock Clock = MakeClockAt(1680); // Day 2, 04:00.
	FSCMonsterCooldownSet Cooldowns;
	Cooldowns.SetCooldownSeconds(TEXT("start_room"), TEXT("slime"), 90.0);

	auto ExpectRejected = [this, &Service, &Clock, &Cooldowns, &Adapter](
							  const FSCAnchorRestRequest& Request,
							  const FSCAnchorRestInteractionContext& Context,
							  ESCAnchorRestError ExpectedError,
							  const TCHAR* Label) {
		const int32 CallsBefore = Adapter->CommitCalls;
		const FSCAnchorRestResult Result = Service.TryRest(Clock, Cooldowns, Request, Context);
		TestFalse(Label, Result.bSucceeded);
		TestEqual(Label, static_cast<int32>(Result.Error), static_cast<int32>(ExpectedError));
		TestEqual(TEXT("Every rejection preserves world time"), Clock.GetTotalMinutes(), static_cast<int64>(1680));
		TestEqual(
			TEXT("Every rejection preserves cooldown ticks"),
				Cooldowns.GetRemainingTicks(TEXT("start_room"), TEXT("slime")), static_cast<int64>(5400));
		TestEqual(TEXT("Every rejection avoids the save adapter"), Adapter->CommitCalls, CallsBefore);
		TestFalse(TEXT("No rejection leaves the service busy"), Service.IsRestInProgress());
	};

	FSCAnchorRestRequest Request = MakeValidRequest();
	FSCAnchorRestInteractionContext Context = MakeValidContext();
	Request.AnchorId.Reset();
	ExpectRejected(Request, Context, ESCAnchorRestError::InvalidAnchor, TEXT("Empty anchor ID is rejected"));

	Request = MakeValidRequest();
	Context = MakeValidContext();
	Context.CurrentRoomId = TEXT("anchor_grove");
	ExpectRejected(
		Request, Context, ESCAnchorRestError::AnchorNotCurrent, TEXT("A different current room is rejected"));

	Context = MakeValidContext();
	Context.CurrentInteractableId = TEXT("anchor_other");
	ExpectRejected(
		Request, Context, ESCAnchorRestError::AnchorNotCurrent, TEXT("A different nearest interactable is rejected"));

	Context = MakeValidContext();
	Context.bIsInRange = false;
	ExpectRejected(Request, Context, ESCAnchorRestError::AnchorOutOfRange, TEXT("Leaving anchor range is rejected"));

	Context = MakeValidContext();
	Context.bIsInBattle = true;
	ExpectRejected(Request, Context, ESCAnchorRestError::InBattle, TEXT("Battle danger is rejected"));

	Context = MakeValidContext();
	Context.bIsInCutscene = true;
	ExpectRejected(Request, Context, ESCAnchorRestError::InCutscene, TEXT("Cutscene danger is rejected"));

	Context = MakeValidContext();
	Context.bIsInSpecialRoom = true;
	ExpectRejected(Request, Context, ESCAnchorRestError::InSpecialRoom, TEXT("Special-room danger is rejected"));

	Context = MakeValidContext();
	Context.bIsMonsterAlerted = true;
	ExpectRejected(
		Request, Context, ESCAnchorRestError::MonsterAlerted, TEXT("Alert/Chase/Engage aggregate danger is rejected"));

	Context = MakeValidContext();
	Request.bIsAnchorActivated = false;
	ExpectRejected(Request, Context, ESCAnchorRestError::AnchorNotActivated, TEXT("An inactive anchor is rejected"));

	Request = MakeValidRequest(ESCAnchorRestTarget::Invalid);
	ExpectRejected(Request, Context, ESCAnchorRestError::InvalidTarget, TEXT("An unknown target is rejected"));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCAnchorRestDangerPrecedenceTest,
	"SC.Domain.AnchorRest.DangerPrecedenceMatchesInteractionRules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCAnchorRestDangerPrecedenceTest::RunTest(const FString& Parameters)
{
	TSharedRef<FSCAnchorRestTestSaveAdapter> Adapter = MakeShared<FSCAnchorRestTestSaveAdapter>();
	FSCAnchorRestService Service;
	Service.Configure(Adapter);
	FSCWorldClock Clock;
	FSCMonsterCooldownSet Cooldowns;
	FSCAnchorRestRequest Request = MakeValidRequest();
	Request.bIsAnchorActivated = false;
	FSCAnchorRestInteractionContext Context = MakeValidContext();
	Context.bIsInBattle = true;
	Context.bIsInCutscene = true;
	Context.bIsInSpecialRoom = true;
	Context.bIsMonsterAlerted = true;

	TestEqual(
		TEXT("Battle precedes every later danger"),
			static_cast<int32>(Service.TryRest(Clock, Cooldowns, Request, Context).Error),
			static_cast<int32>(ESCAnchorRestError::InBattle));
	Context.bIsInBattle = false;
	TestEqual(
		TEXT("Cutscene follows battle"),
			static_cast<int32>(Service.TryRest(Clock, Cooldowns, Request, Context).Error),
			static_cast<int32>(ESCAnchorRestError::InCutscene));
	Context.bIsInCutscene = false;
	TestEqual(
		TEXT("Special room follows cutscene"),
			static_cast<int32>(Service.TryRest(Clock, Cooldowns, Request, Context).Error),
			static_cast<int32>(ESCAnchorRestError::InSpecialRoom));
	Context.bIsInSpecialRoom = false;
	TestEqual(
		TEXT("Monster alert follows special room"),
			static_cast<int32>(Service.TryRest(Clock, Cooldowns, Request, Context).Error),
			static_cast<int32>(ESCAnchorRestError::MonsterAlerted));
	Context.bIsMonsterAlerted = false;
	TestEqual(
		TEXT("Activation is checked after all danger gates"),
			static_cast<int32>(Service.TryRest(Clock, Cooldowns, Request, Context).Error),
			static_cast<int32>(ESCAnchorRestError::AnchorNotActivated));
	TestEqual(TEXT("No rejected danger path writes a save"), Adapter->CommitCalls, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCAnchorRestTargetBoundariesTest,
	"SC.Domain.AnchorRest.DawnDuskAndSameTimeTargetsMatchSource",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCAnchorRestTargetBoundariesTest::RunTest(const FString& Parameters)
{
	auto RunRest = [this](int64 StartMinutes, ESCAnchorRestTarget Target, int32 ExpectedDelta, int64 ExpectedTotal) {
		TSharedRef<FSCAnchorRestTestSaveAdapter> Adapter = MakeShared<FSCAnchorRestTestSaveAdapter>();
		FSCAnchorRestService Service;
		Service.Configure(Adapter);
		FSCWorldClock Clock = MakeClockAt(StartMinutes);
		FSCMonsterCooldownSet Cooldowns;
		const FSCAnchorRestResult Result =
			Service.TryRest(Clock, Cooldowns, MakeValidRequest(Target), MakeValidContext());
		TestTrue(TEXT("Boundary rest succeeds"), Result.bSucceeded);
		TestEqual(TEXT("Boundary delta is exact"), Result.Candidate->MinutesAdvanced, ExpectedDelta);
		TestEqual(TEXT("Boundary target is exact"), Clock.GetTotalMinutes(), ExpectedTotal);
	};

	// Source interaction_smoke.gd: 04:00 -> 05:00 = 60; 06:00 -> next 05:00 = 1380; 17:00 -> next 17:00 = 1440.
	RunRest(1680, ESCAnchorRestTarget::Dawn, 60, 1740);
	RunRest(1800, ESCAnchorRestTarget::Dawn, 1380, 3180);
	RunRest(1020, ESCAnchorRestTarget::Dusk, 1440, 2460);
	// Existing FSCWorldClock sample: day 1 08:00 -> day 1 17:00 = 540.
	RunRest(480, ESCAnchorRestTarget::Dusk, 540, 1020);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCAnchorRestAtomicCandidateTest,
	"SC.Domain.AnchorRest.PersistsThenPublishesOneCompleteCandidate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCAnchorRestAtomicCandidateTest::RunTest(const FString& Parameters)
{
	TSharedRef<FSCAnchorRestTestSaveAdapter> Adapter = MakeShared<FSCAnchorRestTestSaveAdapter>();
	FSCAnchorRestService Service;
	Service.Configure(Adapter);
	FSCWorldClock Clock = MakeClockAt(1620); // Day 2, 03:00.
	FSCMonsterCooldownSet Cooldowns;
	Cooldowns.SetCooldownSeconds(TEXT("start_room"), TEXT("mon_start_slime_a"), 90.0);
	Cooldowns.SetCooldownSeconds(TEXT("start_room"), TEXT("mon_start_stalker_a"), 200.0);

	int32 EventCount = 0;
	FGuid EventCommitId;
	Service.OnCommitted().AddLambda([&EventCount, &EventCommitId, this](const FSCAnchorRestCandidate& Candidate) {
		++EventCount;
		EventCommitId = Candidate.CommitId;
		TestEqual(
			TEXT("Event observes committed world time"),
				Candidate.WorldClock.GetTotalMinutes(),
				static_cast<int64>(1740));
		TestEqual(
			TEXT("Event observes committed cooldown"),
				Candidate.MonsterCooldowns.GetRemainingTicks(
					TEXT("start_room"), TEXT("mon_start_stalker_a")), static_cast<int64>(4800));
	});

	const FSCAnchorRestResult Result = Service.TryRest(Clock, Cooldowns, MakeValidRequest(), MakeValidContext());
	TestTrue(TEXT("The source 03:00 -> 05:00 transaction succeeds"), Result.bSucceeded);
	TestEqual(
		TEXT("The result has no error"), static_cast<int32>(Result.Error), static_cast<int32>(ESCAnchorRestError::None));
	TestEqual(TEXT("The adapter is called exactly once"), Adapter->CommitCalls, 1);
	TestEqual(TEXT("The adapter commits exactly once"), Adapter->CommittedCount, 1);
	TestEqual(TEXT("One committed event is emitted"), EventCount, 1);
	TestEqual(TEXT("World time reaches day 2 05:00"), Clock.GetTotalMinutes(), static_cast<int64>(1740));
	TestEqual(TEXT("Previous time is recorded"), Result.Candidate->PreviousTotalMinutes, static_cast<int64>(1620));
	TestEqual(TEXT("Two hours are advanced"), Result.Candidate->MinutesAdvanced, 120);
	TestTrue(TEXT("A native commit ID is supplied"), Result.Candidate->CommitId.IsValid());
	TestEqual(
		TEXT("Candidate records the source anchor room"), Result.Candidate->AnchorRoomId, FString(TEXT("start_room")));
	TestEqual(TEXT("Candidate records dawn as minute 300"), Result.Candidate->TargetMinuteOfDay, 300);
	TestEqual(TEXT("Event and save use the same commit ID"), EventCommitId, Result.Candidate->CommitId);
	TestEqual(
		TEXT("Native candidate schema is explicit"),
			Result.Candidate->SchemaVersion,
			FSCAnchorRestCandidate::CurrentSchemaVersion);
	TestFalse(
		TEXT("The 90-second slime cooldown expires"),
			Cooldowns.IsCoolingDown(TEXT("start_room"), TEXT("mon_start_slime_a")));
	TestEqual(
		TEXT("The 200-second cooldown retains exactly 80 seconds"),
			Cooldowns.GetRemainingTicks(TEXT("start_room"), TEXT("mon_start_stalker_a")), static_cast<int64>(4800));
	TestEqual(
		TEXT("Runtime and persisted clocks match"),
			Adapter->CommittedCandidate->WorldClock.GetTotalMinutes(),
			Clock.GetTotalMinutes());
	TestEqual(
		TEXT("Runtime and persisted cooldowns match"),
			Adapter->CommittedCandidate->MonsterCooldowns.GetRemainingTicks(
				TEXT("start_room"), TEXT("mon_start_stalker_a")),
				Cooldowns.GetRemainingTicks(TEXT("start_room"), TEXT("mon_start_stalker_a")));
	TestEqual(TEXT("One monster expiry is reported"), Result.Candidate->ExpiredMonsterKeys.Num(), 1);
	TestEqual(
		TEXT("The expired monster key is stable"),
			Result.Candidate->ExpiredMonsterKeys[0],
			FString(TEXT("start_room/mon_start_slime_a")));
	TestFalse(TEXT("A completed commit is not busy"), Service.IsRestInProgress());

	// In-memory native-candidate round trip, not a Godot save import.
	FSCWorldClock RestoredClock;
	FSCMonsterCooldownSet RestoredCooldowns;
	RestoredClock = Adapter->CommittedCandidate->WorldClock;
	RestoredCooldowns = Adapter->CommittedCandidate->MonsterCooldowns;
	TestEqual(
		TEXT("Candidate round trip restores world time"), RestoredClock.GetTotalMinutes(), static_cast<int64>(1740));
	TestEqual(
		TEXT("Candidate round trip restores remaining cooldown"),
			RestoredCooldowns.GetRemainingTicks(
				TEXT("start_room"), TEXT("mon_start_stalker_a")), static_cast<int64>(4800));
	TestFalse(
		TEXT("Candidate round trip keeps expired rows absent"),
			RestoredCooldowns.IsCoolingDown(TEXT("start_room"), TEXT("mon_start_slime_a")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCAnchorRestFailedCommitTest,
	"SC.Domain.AnchorRest.FailedCommitKeepsOldStateAndDoesNotStayBusy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCAnchorRestFailedCommitTest::RunTest(const FString& Parameters)
{
	TSharedRef<FSCAnchorRestTestSaveAdapter> Adapter = MakeShared<FSCAnchorRestTestSaveAdapter>();
	Adapter->bFailCommits = true;
	FSCAnchorRestService Service;
	Service.Configure(Adapter);
	FSCWorldClock Clock = MakeClockAt(1620);
	FSCMonsterCooldownSet Cooldowns;
	Cooldowns.SetCooldownSeconds(TEXT("start_room"), TEXT("mon_start_slime_a"), 90.0);
	FSCAnchorRestCandidate OldCommittedCandidate;
	OldCommittedCandidate.CommitId = FGuid::NewGuid();
	OldCommittedCandidate.WorldClock = Clock;
	OldCommittedCandidate.MonsterCooldowns = Cooldowns;
	Adapter->CommittedCandidate = OldCommittedCandidate;
	Adapter->CommittedCount = 1;
	int32 EventCount = 0;
	Service.OnCommitted().AddLambda([&EventCount](const FSCAnchorRestCandidate&) { ++EventCount; });

	const FSCAnchorRestResult Failed = Service.TryRest(Clock, Cooldowns, MakeValidRequest(), MakeValidContext());
	TestFalse(TEXT("An adapter failure fails the command"), Failed.bSucceeded);
	TestEqual(
		TEXT("Failure is specifically a save commit failure"),
			static_cast<int32>(Failed.Error),
			static_cast<int32>(ESCAnchorRestError::SaveCommitFailed));
	TestEqual(
		TEXT("Adapter failure detail is preserved"),
			Failed.FailureDetail,
			FString(TEXT("Injected native manifest publish failure.")));
	TestTrue(TEXT("The rejected candidate remains available for diagnostics"), Failed.Candidate.IsSet());
	TestEqual(TEXT("World time is not tentatively published"), Clock.GetTotalMinutes(), static_cast<int64>(1620));
	TestEqual(
		TEXT("Cooldown is not tentatively published"),
			Cooldowns.GetRemainingTicks(TEXT("start_room"), TEXT("mon_start_slime_a")), static_cast<int64>(5400));
	TestEqual(TEXT("No success event is emitted on failure"), EventCount, 0);
	TestEqual(TEXT("No new commit is published by the fake adapter"), Adapter->CommittedCount, 1);
	TestEqual(
		TEXT("The old committed ID remains current"),
			Adapter->CommittedCandidate->CommitId,
			OldCommittedCandidate.CommitId);
	TestEqual(
		TEXT("The old committed time remains readable"),
			Adapter->CommittedCandidate->WorldClock.GetTotalMinutes(),
			static_cast<int64>(1620));
	TestEqual(
		TEXT("The old committed cooldown remains readable"),
			Adapter->CommittedCandidate->MonsterCooldowns.GetRemainingTicks(
				TEXT("start_room"), TEXT("mon_start_slime_a")), static_cast<int64>(5400));
	TestFalse(TEXT("Failure does not leave a stuck busy guard"), Service.IsRestInProgress());

	Adapter->bFailCommits = false;
	const FSCAnchorRestResult Retried = Service.TryRest(Clock, Cooldowns, MakeValidRequest(), MakeValidContext());
	TestTrue(TEXT("The same request can immediately retry"), Retried.bSucceeded);
	TestEqual(TEXT("Retry advances time exactly once"), Clock.GetTotalMinutes(), static_cast<int64>(1740));
	TestFalse(
		TEXT("Retry expires the original cooldown exactly once"),
			Cooldowns.IsCoolingDown(TEXT("start_room"), TEXT("mon_start_slime_a")));
	TestEqual(TEXT("Both attempts reached the adapter"), Adapter->CommitCalls, 2);
	TestEqual(TEXT("Only the retry publishes a new commit"), Adapter->CommittedCount, 2);
	TestEqual(TEXT("Only the retry emits success"), EventCount, 1);
	TestTrue(TEXT("A retry gets a fresh commit ID"), Retried.Candidate->CommitId != Failed.Candidate->CommitId);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCAnchorRestReentrantCommitTest,
	"SC.Domain.AnchorRest.ReentrantAdapterCommandIsRejectedWithoutNestedCommit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCAnchorRestReentrantCommitTest::RunTest(const FString& Parameters)
{
	TSharedRef<FSCAnchorRestTestSaveAdapter> Adapter = MakeShared<FSCAnchorRestTestSaveAdapter>();
	FSCAnchorRestService Service;
	Service.Configure(Adapter);
	FSCWorldClock Clock = MakeClockAt(1680);
	FSCMonsterCooldownSet Cooldowns;
	TOptional<FSCAnchorRestResult> NestedResult;
	bool bNestedBusyValue = false;
	Adapter->BeforeResult = [&Service, &Clock, &Cooldowns, &NestedResult, &bNestedBusyValue]() {
		bNestedBusyValue = Service.IsRestInProgress();
		NestedResult = Service.TryRest(Clock, Cooldowns, MakeValidRequest(), MakeValidContext());
	};

	const FSCAnchorRestResult OuterResult = Service.TryRest(Clock, Cooldowns, MakeValidRequest(), MakeValidContext());
	TestTrue(TEXT("The outer adapter commit succeeds"), OuterResult.bSucceeded);
	TestTrue(TEXT("The nested command observes the commit guard"), bNestedBusyValue);
	TestTrue(TEXT("The nested command returns a result"), NestedResult.IsSet());
	TestFalse(TEXT("The nested command is rejected"), NestedResult->bSucceeded);
	TestEqual(
		TEXT("The nested error is explicitly reentrant"),
			static_cast<int32>(NestedResult->Error),
			static_cast<int32>(ESCAnchorRestError::ReentrantRequest));
	TestEqual(TEXT("No nested adapter call occurs"), Adapter->CommitCalls, 1);
	TestEqual(
		TEXT("World time advances only for the outer request"), Clock.GetTotalMinutes(), static_cast<int64>(1740));
	TestFalse(TEXT("The guard clears after the outer request"), Service.IsRestInProgress());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCAnchorRestReentrantObserverTest,
	"SC.Domain.AnchorRest.ReentrantCommittedObserverIsRejectedAndGuardRecovers",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCAnchorRestReentrantObserverTest::RunTest(const FString& Parameters)
{
	TSharedRef<FSCAnchorRestTestSaveAdapter> Adapter = MakeShared<FSCAnchorRestTestSaveAdapter>();
	FSCAnchorRestService Service;
	Service.Configure(Adapter);
	FSCWorldClock Clock;
	FSCMonsterCooldownSet Cooldowns;
	int32 EventCount = 0;
	ESCAnchorRestError NestedError = ESCAnchorRestError::None;
	Service.OnCommitted().AddLambda([&](const FSCAnchorRestCandidate&) {
		++EventCount;
		NestedError =
			Service.TryRest(Clock, Cooldowns, MakeValidRequest(ESCAnchorRestTarget::Dusk), MakeValidContext()).Error;
	});

	const FSCAnchorRestResult First =
		Service.TryRest(Clock, Cooldowns, MakeValidRequest(ESCAnchorRestTarget::Dusk), MakeValidContext());
	TestTrue(TEXT("The first request commits"), First.bSucceeded);
	TestEqual(TEXT("The observer fires once"), EventCount, 1);
	TestEqual(
		TEXT("A command from the committed observer is reentrant"),
			static_cast<int32>(NestedError),
			static_cast<int32>(ESCAnchorRestError::ReentrantRequest));
	TestEqual(TEXT("Only one save commit is made"), Adapter->CommitCalls, 1);
	TestFalse(TEXT("Observer rejection does not stick the guard"), Service.IsRestInProgress());

	const FSCAnchorRestResult Second =
		Service.TryRest(Clock, Cooldowns, MakeValidRequest(ESCAnchorRestTarget::Dawn), MakeValidContext());
	TestTrue(TEXT("A later independent request can proceed"), Second.bSucceeded);
	TestEqual(TEXT("The later request emits its own single event"), EventCount, 2);
	TestEqual(TEXT("The later request creates one additional save"), Adapter->CommitCalls, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCAnchorRestPreCommitFailuresTest,
	"SC.Domain.AnchorRest.MissingAdapterAndClockOverflowDoNotWriteOrMutate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCAnchorRestPreCommitFailuresTest::RunTest(const FString& Parameters)
{
	FSCAnchorRestService UnconfiguredService;
	FSCWorldClock Clock;
	FSCMonsterCooldownSet Cooldowns;
	const FSCAnchorRestResult MissingAdapter =
		UnconfiguredService.TryRest(Clock, Cooldowns, MakeValidRequest(), MakeValidContext());
	TestEqual(
		TEXT("Missing adapter has a precise error"),
			static_cast<int32>(MissingAdapter.Error),
			static_cast<int32>(ESCAnchorRestError::SaveAdapterUnavailable));
	TestEqual(TEXT("Missing adapter leaves time unchanged"), Clock.GetTotalMinutes(), static_cast<int64>(480));
	TestFalse(TEXT("Missing adapter does not stick the guard"), UnconfiguredService.IsRestInProgress());
	TestFalse(
		TEXT("Invalid time scale cannot be configured"),
			UnconfiguredService.Configure(MakeShared<FSCAnchorRestTestSaveAdapter>(), 0.0));
	TestFalse(
		TEXT("NaN time scale cannot be configured"),
			UnconfiguredService.Configure(MakeShared<FSCAnchorRestTestSaveAdapter>(), NAN));

	TSharedRef<FSCAnchorRestTestSaveAdapter> Adapter = MakeShared<FSCAnchorRestTestSaveAdapter>();
	FSCAnchorRestService Service;
	Service.Configure(Adapter);
	FSCWorldClock MaxClock = MakeClockAt(TNumericLimits<int64>::Max());
	FSCMonsterCooldownSet MaxCooldowns;
	MaxCooldowns.SetCooldownSeconds(TEXT("start_room"), TEXT("slime"), 90.0);
	const int64 OriginalTotal = MaxClock.GetTotalMinutes();
	const FSCAnchorRestResult Overflow =
		Service.TryRest(MaxClock, MaxCooldowns, MakeValidRequest(), MakeValidContext());
	TestFalse(TEXT("Clock overflow fails the command"), Overflow.bSucceeded);
	TestEqual(
		TEXT("Clock overflow is distinguished from save failure"),
			static_cast<int32>(Overflow.Error),
			static_cast<int32>(ESCAnchorRestError::ClockOverflow));
	TestEqual(TEXT("Overflow preserves the original clock"), MaxClock.GetTotalMinutes(), OriginalTotal);
	TestEqual(
		TEXT("Overflow preserves cooldowns"),
			MaxCooldowns.GetRemainingTicks(TEXT("start_room"), TEXT("slime")), static_cast<int64>(5400));
	TestEqual(TEXT("Overflow never calls the save adapter"), Adapter->CommitCalls, 0);
	TestFalse(TEXT("Overflow does not stick the guard"), Service.IsRestInProgress());
	return true;
}

#endif
