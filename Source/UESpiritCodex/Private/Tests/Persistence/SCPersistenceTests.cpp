#include "Data/Persistence/SCWorldPersistence.h"
#include "Data/Persistence/SCNativeAnchorRestSaveAdapter.h"

#include "Data/Persistence/SCPersistenceCodec.h"
#include "Data/Persistence/SCPersistenceFileBackend.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "World/Rest/SCAnchorRestService.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	class FSCPersistenceTestFixture
	{
	  public:
		FSCPersistenceTestFixture()
			: RootDirectory(
				  FPaths::AutomationTransientDir() /
					  TEXT("SCPersistenceTests") / FGuid::NewGuid().ToString(EGuidFormats::Digits)),
				  NativeBackend(MakeShared<FSCNativeFileBackend>()),
				  FaultBackend(MakeShared<FSCFaultInjectingFileBackend>(NativeBackend)),
				  Store(MakeShared<FSCSaveSlotStore>(RootDirectory, FaultBackend)),
				  World(MakeShared<FSCWorldPersistence>(Store))
		{
		}

		~FSCPersistenceTestFixture()
		{
			FString IgnoredError;
			NativeBackend->DeleteDirectory(RootDirectory, IgnoredError);
		}

		static FSCPersistentSnapshot InitialSnapshot(const FString& WorldId = TEXT("world_test"))
		{
			FSCPersistentSnapshot Snapshot;
			Snapshot.World.WorldId = WorldId;
			Snapshot.World.ActivatedAnchorIds.Add(TEXT("anchor_start"));
			Snapshot.World.MonsterCooldowns = {{TEXT("room_a"), TEXT("monster_a"), 2000.0},
												{TEXT("room_a"), TEXT("monster_b"), 500.0}};
			Snapshot.Resources.Balances.Add(TEXT("credits"), 7);
			Snapshot.Resources.Balances.Add(TEXT("gacha_currency"), 500);
			Snapshot.Resources.Balances.Add(TEXT("gacha_standard_ticket"), 0);
			return Snapshot;
		}

		static const FSCMonsterCooldown* FindCooldown(const FSCPersistentSnapshot& Snapshot, const FString& InstanceId)
		{
			return Snapshot.World.MonsterCooldowns.FindByPredicate(
				[&InstanceId](const FSCMonsterCooldown& Cooldown) { return Cooldown.InstanceId == InstanceId; });
		}

		FString RootDirectory;
		TSharedRef<FSCNativeFileBackend> NativeBackend;
		TSharedRef<FSCFaultInjectingFileBackend> FaultBackend;
		TSharedRef<FSCSaveSlotStore> Store;
		TSharedRef<FSCWorldPersistence> World;
	};

	constexpr EAutomationTestFlags PersistenceTestFlags =
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext |
		EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter;
} // namespace

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCNativeSlotRoundTripTest, "SC.Integration.Persistence.NativeSlotRoundTrip", PersistenceTestFlags)

bool FSCNativeSlotRoundTripTest::RunTest(const FString& Parameters)
{
	FSCPersistenceTestFixture Fixture;
	FSCPersistentSnapshot Initial = Fixture.InitialSnapshot(TEXT("world_alpha"));
	Initial.World.PartialMinutes = 0.25;
	Initial.World.ActivatedAnchorIds.Add(TEXT("anchor_z"));
	Initial.World.MonsterCooldowns.Add({TEXT("room_a"), TEXT("monster_a_copy"), 12.5});

	FSCPersistenceResult Created = Fixture.World->StartNewSlot(TEXT("slot_1"), Initial, TEXT("锚点一"));
	TestTrue(TEXT("Initial native slot commit succeeds"), Created.bIsSuccess);
	TestEqual(TEXT("Schema version is explicit"), Created.Metadata->SchemaVersion, 2);
	TestEqual(TEXT("First commit sequence is one"), Created.CommitSequence, static_cast<int64>(1));
	TestEqual(TEXT("World block has its own version"), Created.Metadata->BlockVersions.FindRef(TEXT("world")), 1);
	TestEqual(
		TEXT("Resource block has its own version"), Created.Metadata->BlockVersions.FindRef(TEXT("resources")), 1);

	TSharedRef<FSCWorldPersistence> Reloaded = MakeShared<FSCWorldPersistence>(Fixture.Store);
	const FSCPersistenceResult Loaded = Reloaded->LoadSlot(TEXT("slot_1"));
	TestTrue(TEXT("A new session reads the committed slot"), Loaded.bIsSuccess);
	TestFalse(TEXT("The newest commit is not a last-good fallback"), Loaded.bUsedLastGood);
	const FSCPersistentSnapshot& Actual = Reloaded->GetCommittedSnapshot();
	TestEqual(TEXT("Stable WorldId survives"), Actual.World.WorldId, FString(TEXT("world_alpha")));
	TestEqual(TEXT("World minutes survive"), Actual.World.TotalMinutes, static_cast<int64>(480));
	TestEqual(TEXT("Partial world minutes survive"), Actual.World.PartialMinutes, 0.25);
	TestEqual(TEXT("Both activated anchors survive"), Actual.World.ActivatedAnchorIds.Num(), 2);
	TestEqual(TEXT("Monster IDs remain separate and unique"), Actual.World.MonsterCooldowns.Num(), 3);
	const FSCMonsterCooldown* Copy = Fixture.FindCooldown(Actual, TEXT("monster_a_copy"));
	TestTrue(TEXT("Stable room/instance cooldown can be queried"), Copy != nullptr);
	if (Copy)
	{
		TestEqual(TEXT("Cooldown room ID survives"), Copy->RoomId, FString(TEXT("room_a")));
		TestEqual(TEXT("Cooldown seconds survive"), Copy->RemainingSeconds, 12.5);
	}
	TestEqual(
		TEXT("Resource balance survives"), Actual.Resources.Balances.FindRef(TEXT("credits")), static_cast<int64>(7));

	TArray<FSCSaveSlotMetadata> Slots;
	FString ListError;
	TestTrue(TEXT("Slot enumeration reads small manifests"), Fixture.Store->ListSlots(Slots, ListError));
	TestEqual(TEXT("Only the test slot is listed"), Slots.Num(), 1);
	if (Slots.Num() == 1)
	{
		TestEqual(TEXT("UTF-8 label round trips"), Slots[0].Label, FString(TEXT("锚点一")));
	}

	const FSCPersistenceResult SavedAgain = Reloaded->SaveCommitted(TEXT("manual"));
	TestTrue(TEXT("Manual save creates a full native commit"), SavedAgain.bIsSuccess);
	TestEqual(TEXT("Manual save increments sequence"), SavedAgain.CommitSequence, static_cast<int64>(2));
	TestTrue(
		TEXT("Manual save retains the previous commit ID"), SavedAgain.Metadata->PreviousCommitId == Created.CommitId);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCAnchorRestWriteFailureTest, "SC.Integration.Persistence.AnchorRestWriteFailureIsAtomic", PersistenceTestFlags)

bool FSCAnchorRestWriteFailureTest::RunTest(const FString& Parameters)
{
	FSCPersistenceTestFixture Fixture;
	FSCPersistentSnapshot Initial = Fixture.InitialSnapshot();
	Initial.World.PartialMinutes = 0.5;
	TestTrue(TEXT("Seed slot succeeds"), Fixture.World->StartNewSlot(TEXT("auto"), Initial, TEXT("seed")).bIsSuccess);
	const FGuid SeedCommit = Fixture.World->GetActiveMetadata().CommitId;

	Fixture.FaultBackend->FailNext(ESCPersistenceIoOperation::Write, TEXT("world.scb"));
	const FSCPersistenceResult Failed = Fixture.World->RestAtAnchor(TEXT("anchor_start"), 5);
	TestFalse(TEXT("Injected world block write fails the rest transaction"), Failed.bIsSuccess);
	TestTrue(TEXT("Write failure is reported as IoWrite"), Failed.Error == ESCPersistenceError::IoWrite);
	const FSCPersistentSnapshot& AfterFailure = Fixture.World->GetCommittedSnapshot();
	TestEqual(
		TEXT("Failed rest leaves world minutes untouched"), AfterFailure.World.TotalMinutes, static_cast<int64>(480));
	TestEqual(TEXT("Failed rest leaves partial minutes untouched"), AfterFailure.World.PartialMinutes, 0.5);
	TestEqual(TEXT("Failed rest leaves every cooldown untouched"), AfterFailure.World.MonsterCooldowns.Num(), 2);
	TestEqual(
		TEXT("Failed rest leaves resources untouched"),
			AfterFailure.Resources.Balances.FindRef(TEXT("credits")), static_cast<int64>(7));
	TestTrue(
		TEXT("Failed rest does not advance the active commit"),
			Fixture.World->GetActiveMetadata().CommitId == SeedCommit);
	const FSCPersistenceResult DiskAfterFailure = Fixture.Store->ReadCommitted(TEXT("auto"));
	TestTrue(TEXT("Old commit remains readable after block failure"), DiskAfterFailure.bIsSuccess);
	TestEqual(
		TEXT("Disk also retains pre-rest minutes"),
			DiskAfterFailure.Snapshot->World.TotalMinutes,
			static_cast<int64>(480));

	const FSCPersistenceResult Rested = Fixture.World->RestAtAnchor(TEXT("anchor_start"), 5);
	TestTrue(TEXT("Retry without the fault publishes rest"), Rested.bIsSuccess);
	const FSCPersistentSnapshot& AfterRest = Fixture.World->GetCommittedSnapshot();
	TestEqual(
		TEXT("08:00 to next 05:00 advances 1260 minutes"), AfterRest.World.TotalMinutes, static_cast<int64>(1740));
	TestEqual(TEXT("Explicit whole-minute rest retains fractional minutes"), AfterRest.World.PartialMinutes, 0.5);
	TestEqual(TEXT("Expired monster cooldown is removed"), AfterRest.World.MonsterCooldowns.Num(), 1);
	const FSCMonsterCooldown* Surviving = Fixture.FindCooldown(AfterRest, TEXT("monster_a"));
	TestTrue(TEXT("Unexpired stable monster remains"), Surviving != nullptr);
	if (Surviving)
	{
		TestEqual(TEXT("Cooldown elapses by minutes times data scale"), Surviving->RemainingSeconds, 740.0);
	}
	TestEqual(
		TEXT("Rest is not a resource heal or grant"),
			AfterRest.Resources.Balances.FindRef(TEXT("credits")), static_cast<int64>(7));

	const int64 SequenceBeforeReject = Fixture.World->GetActiveMetadata().CommitSequence;
	TestFalse(TEXT("Inactive anchor is rejected"), Fixture.World->RestAtAnchor(TEXT("anchor_inactive"), 5).bIsSuccess);
	TestFalse(TEXT("Unsupported target is rejected"), Fixture.World->RestAtAnchor(TEXT("anchor_start"), 12).bIsSuccess);
	TestEqual(
		TEXT("Rejected rest does not write a commit"),
			Fixture.World->GetActiveMetadata().CommitSequence,
			SequenceBeforeReject);

	TestTrue(TEXT("05:00 to 17:00 succeeds"), Fixture.World->RestAtAnchor(TEXT("anchor_start"), 17).bIsSuccess);
	TestEqual(
		TEXT("05:00 to 17:00 advances 720 minutes"),
			Fixture.World->GetCommittedSnapshot().World.TotalMinutes,
			static_cast<int64>(2460));
	TestTrue(
		TEXT("Rest at exactly 17:00 targets next day"),
			Fixture.World->RestAtAnchor(TEXT("anchor_start"), 17).bIsSuccess);
	TestEqual(
		TEXT("Exactly on target advances a full day"),
			Fixture.World->GetCommittedSnapshot().World.TotalMinutes,
			static_cast<int64>(3900));

	TSharedRef<FSCWorldPersistence> Reloaded = MakeShared<FSCWorldPersistence>(Fixture.Store);
	TestTrue(TEXT("Rested slot reloads"), Reloaded->LoadSlot(TEXT("auto")).bIsSuccess);
	TestEqual(
		TEXT("Reload observes committed rest"),
			Reloaded->GetCommittedSnapshot().World.TotalMinutes,
			static_cast<int64>(3900));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCManifestAndReadFailureTest,
	"SC.Integration.Persistence.ManifestFailureAndLastGoodReadFallback",
	PersistenceTestFlags)

bool FSCManifestAndReadFailureTest::RunTest(const FString& Parameters)
{
	FSCPersistenceTestFixture Fixture;
	FSCPersistentSnapshot Initial = Fixture.InitialSnapshot();
	TestTrue(TEXT("Commit one succeeds"), Fixture.World->StartNewSlot(TEXT("slot_1"), Initial, TEXT("one")).bIsSuccess);
	const FGuid FirstCommit = Fixture.World->GetActiveMetadata().CommitId;

	TOptional<FSCPersistentSnapshot> Second = Fixture.World->CreateCandidate();
	Second->World.TotalMinutes = 600;
	const FSCPersistenceResult SecondResult = Fixture.World->CommitCandidate(Second.GetValue(), TEXT("two"));
	TestTrue(TEXT("Commit two succeeds"), SecondResult.bIsSuccess);
	const FGuid SecondCommit = SecondResult.CommitId;

	TOptional<FSCPersistentSnapshot> Third = Fixture.World->CreateCandidate();
	Third->World.TotalMinutes = 900;
	Fixture.FaultBackend->FailNext(ESCPersistenceIoOperation::Write, TEXT("manifest."));
	const FSCPersistenceResult PublishFailure = Fixture.World->CommitCandidate(Third.GetValue(), TEXT("three"));
	TestFalse(TEXT("Manifest publication failure rejects candidate"), PublishFailure.bIsSuccess);
	TestTrue(TEXT("Manifest failure has a distinct error"), PublishFailure.Error == ESCPersistenceError::IoPublish);
	TestEqual(
		TEXT("Live minutes stay at commit two"),
			Fixture.World->GetCommittedSnapshot().World.TotalMinutes,
			static_cast<int64>(600));
	TestTrue(TEXT("Live commit ID stays at commit two"), Fixture.World->GetActiveMetadata().CommitId == SecondCommit);
	const FSCPersistenceResult Published = Fixture.Store->ReadCommitted(TEXT("slot_1"));
	TestTrue(TEXT("Previous manifest remains published"), Published.bIsSuccess);
	TestTrue(TEXT("Unpublished candidate data is invisible"), Published.CommitId == SecondCommit);
	TestEqual(
		TEXT("Previous full snapshot remains coherent"),
			Published.Snapshot->World.TotalMinutes,
			static_cast<int64>(600));

	Fixture.FaultBackend->FailNext(
		ESCPersistenceIoOperation::Read, SecondCommit.ToString(EGuidFormats::Digits) + TEXT("/world.scb"), true);
	const FSCPersistenceResult CorruptFallback = Fixture.Store->ReadCommitted(TEXT("slot_1"));
	TestTrue(TEXT("Corrupt newest block falls back to last-good commit"), CorruptFallback.bIsSuccess);
	TestTrue(TEXT("Fallback is observable by the caller"), CorruptFallback.bUsedLastGood);
	TestTrue(TEXT("Fallback selects commit one"), CorruptFallback.CommitId == FirstCommit);
	TestEqual(
		TEXT("Fallback returns the entire older snapshot"),
			CorruptFallback.Snapshot->World.TotalMinutes,
			static_cast<int64>(480));

	Fixture.FaultBackend->FailNext(
		ESCPersistenceIoOperation::Read, SecondCommit.ToString(EGuidFormats::Digits) + TEXT("/world.scb"));
	const FSCPersistenceResult ReadFailureFallback = Fixture.Store->ReadCommitted(TEXT("slot_1"));
	TestTrue(TEXT("Injected disk read failure also falls back"), ReadFailureFallback.bIsSuccess);
	TestTrue(TEXT("Read failure fallback returns first commit"), ReadFailureFallback.CommitId == FirstCommit);

	Fixture.FaultBackend->FailNext(ESCPersistenceIoOperation::Read, TEXT("manifest."), false, 2);
	const FSCPersistenceResult LoadFailure = Fixture.World->LoadSlot(TEXT("slot_1"));
	TestFalse(TEXT("Failure to read either manifest fails the load"), LoadFailure.bIsSuccess);
	TestTrue(
		TEXT("Read failure is not misreported as an empty slot"), LoadFailure.Error == ESCPersistenceError::IoRead);
	TestTrue(
		TEXT("Failed load does not swap the active commit"),
			Fixture.World->GetActiveMetadata().CommitId == SecondCommit);
	TestEqual(
		TEXT("Failed load does not swap active world state"),
			Fixture.World->GetCommittedSnapshot().World.TotalMinutes,
			static_cast<int64>(600));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCResourceLedgerTest, "SC.Integration.Persistence.ResourceLedgerReceiptsAreIdempotent", PersistenceTestFlags)

bool FSCResourceLedgerTest::RunTest(const FString& Parameters)
{
	FSCPersistenceTestFixture Fixture;
	TestTrue(
		TEXT("Resource seed succeeds"),
			Fixture.World->StartNewSlot(TEXT("auto"), Fixture.InitialSnapshot(), TEXT("seed")).bIsSuccess);

	FSCResourceTransactionRequest Exchange;
	Exchange.TransactionId = FGuid::NewGuid();
	Exchange.CommandId = TEXT("gacha.ticket.exchange");
	Exchange.OperatorId = TEXT("test.host");
	Exchange.Reason = TEXT("One standard ticket");
	Exchange.Deltas = {{TEXT("gacha_standard_ticket"), 1}, {TEXT("gacha_currency"), -160}};
	const FSCPersistenceResult Exchanged = Fixture.World->ApplyResourceTransaction(Exchange);
	TestTrue(TEXT("Balanced resource transaction commits"), Exchanged.bIsSuccess);
	TestEqual(
		TEXT("Currency is debited"),
			Fixture.World->GetCommittedSnapshot().Resources.Balances.FindRef(
				TEXT("gacha_currency")), static_cast<int64>(340));
	TestEqual(
		TEXT("Ticket is credited"),
			Fixture.World->GetCommittedSnapshot().Resources.Balances.FindRef(
				TEXT("gacha_standard_ticket")), static_cast<int64>(1));
	TestEqual(
		TEXT("One durable receipt is appended"), Fixture.World->GetCommittedSnapshot().Resources.Receipts.Num(), 1);
	TestTrue(TEXT("Receipt uses caller transaction ID"), Exchanged.Receipt.TransactionId == Exchange.TransactionId);
	TestTrue(TEXT("Receipt names the published commit"), Exchanged.Receipt.CommitId == Exchanged.CommitId);
	const FSCResourceChange* Debit = Exchanged.Receipt.Changes.FindByPredicate(
		[](const FSCResourceChange& Change) { return Change.ResourceId == TEXT("gacha_currency"); });
	if (TestNotNull(TEXT("Receipt includes the currency debit"), Debit))
	{
		TestEqual(TEXT("Receipt records debit before value"), Debit->Before, static_cast<int64>(500));
		TestEqual(TEXT("Receipt records debit after value"), Debit->After, static_cast<int64>(340));
	}
	const int64 ExchangeSequence = Exchanged.CommitSequence;

	Exchange.Deltas = {{TEXT("gacha_currency"), -160}, {TEXT("gacha_standard_ticket"), 1}};
	const FSCPersistenceResult Replay = Fixture.World->ApplyResourceTransaction(Exchange);
	TestTrue(TEXT("Same transaction and canonical deltas replay successfully"), Replay.bIsSuccess);
	TestTrue(TEXT("Replay is explicitly marked"), Replay.bWasIdempotentReplay);
	TestEqual(TEXT("Replay does not create a commit"), Replay.CommitSequence, ExchangeSequence);
	TestEqual(
		TEXT("Replay does not duplicate receipt"), Fixture.World->GetCommittedSnapshot().Resources.Receipts.Num(), 1);
	TestEqual(
		TEXT("Replay does not debit twice"),
			Fixture.World->GetCommittedSnapshot().Resources.Balances.FindRef(
				TEXT("gacha_currency")), static_cast<int64>(340));

	TSharedRef<FSCWorldPersistence> Reloaded = MakeShared<FSCWorldPersistence>(Fixture.Store);
	TestTrue(TEXT("Resource ledger reloads"), Reloaded->LoadSlot(TEXT("auto")).bIsSuccess);
	const FSCPersistenceResult ReloadReplay = Reloaded->ApplyResourceTransaction(Exchange);
	TestTrue(
		TEXT("Replay remains idempotent after restart"), ReloadReplay.bIsSuccess && ReloadReplay.bWasIdempotentReplay);
	TestEqual(TEXT("Restart replay does not write"), Reloaded->GetActiveMetadata().CommitSequence, ExchangeSequence);

	FSCResourceTransactionRequest Poor = Exchange;
	Poor.TransactionId = FGuid::NewGuid();
	Poor.Deltas = {{TEXT("gacha_currency"), -1000}};
	TestFalse(
		TEXT("Insufficient balance rejects the whole candidate"), Reloaded->ApplyResourceTransaction(Poor).bIsSuccess);
	TestEqual(
		TEXT("Insufficient balance leaves currency untouched"),
			Reloaded->GetCommittedSnapshot().Resources.Balances.FindRef(
				TEXT("gacha_currency")), static_cast<int64>(340));

	FSCResourceTransactionRequest Grant;
	Grant.TransactionId = FGuid::NewGuid();
	Grant.CommandId = TEXT("world.encounter.reward");
	Grant.OperatorId = TEXT("encounter.test");
	Grant.Reason = TEXT("Committed once");
	Grant.Deltas = {{TEXT("credits"), 25}};
	Fixture.FaultBackend->FailNext(ESCPersistenceIoOperation::Write, TEXT("resources.scb"));
	TestFalse(TEXT("Receipt block write failure rejects grant"), Reloaded->ApplyResourceTransaction(Grant).bIsSuccess);
	TestEqual(
		TEXT("Failed grant leaves live balance unchanged"),
			Reloaded->GetCommittedSnapshot().Resources.Balances.FindRef(TEXT("credits")), static_cast<int64>(7));
	TestEqual(
		TEXT("Failed grant leaves live ledger unchanged"), Reloaded->GetCommittedSnapshot().Resources.Receipts.Num(), 1);
	TestEqual(
		TEXT("Failed grant leaves disk balance unchanged"),
			Fixture.Store->ReadCommitted(
				TEXT("auto")).Snapshot->Resources.Balances.FindRef(TEXT("credits")), static_cast<int64>(7));
	const FSCPersistenceResult Granted = Reloaded->ApplyResourceTransaction(Grant);
	TestTrue(TEXT("Retrying the same stable transaction succeeds after I/O recovery"), Granted.bIsSuccess);
	TestEqual(
		TEXT("Recovered grant applies once"),
			Reloaded->GetCommittedSnapshot().Resources.Balances.FindRef(TEXT("credits")), static_cast<int64>(32));
	TestEqual(
		TEXT("Recovered grant has exactly one new receipt"),
			Reloaded->GetCommittedSnapshot().Resources.Receipts.Num(),
			2);

	FSCResourceTransactionRequest Reused = Grant;
	Reused.Deltas[0].Delta = 26;
	TestFalse(
		TEXT("A transaction ID cannot be reused for another payload"),
			Reloaded->ApplyResourceTransaction(Reused).bIsSuccess);
	TestEqual(
		TEXT("Conflicting replay cannot change balance"),
			Reloaded->GetCommittedSnapshot().Resources.Balances.FindRef(TEXT("credits")), static_cast<int64>(32));

	FSCResourceTransactionRequest Overflow = Grant;
	Overflow.TransactionId = FGuid::NewGuid();
	Overflow.Deltas = {{TEXT("credits"), TNumericLimits<int64>::Max()}};
	TestFalse(TEXT("Balance overflow is rejected"), Reloaded->ApplyResourceTransaction(Overflow).bIsSuccess);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCCandidateConflictTest, "SC.Integration.Persistence.CandidateConflictPreventsLostUpdate", PersistenceTestFlags)

bool FSCCandidateConflictTest::RunTest(const FString& Parameters)
{
	FSCPersistenceTestFixture Fixture;
	TestTrue(
		TEXT("Seed succeeds"),
			Fixture.World->StartNewSlot(TEXT("slot_1"), Fixture.InitialSnapshot(), TEXT("seed")).bIsSuccess);
	TSharedRef<FSCWorldPersistence> Other = MakeShared<FSCWorldPersistence>(Fixture.Store);
	TestTrue(TEXT("Second session loads the same base"), Other->LoadSlot(TEXT("slot_1")).bIsSuccess);

	TOptional<FSCPersistentSnapshot> Mine = Fixture.World->CreateCandidate();
	TOptional<FSCPersistentSnapshot> Theirs = Other->CreateCandidate();
	Mine->World.TotalMinutes = 600;
	Theirs->World.TotalMinutes = 720;
	TestTrue(
		TEXT("First candidate publishes"), Fixture.World->CommitCandidate(Mine.GetValue(), TEXT("first")).bIsSuccess);
	const FSCPersistenceResult Conflict = Other->CommitCandidate(Theirs.GetValue(), TEXT("stale"));
	TestFalse(TEXT("Stale candidate is rejected"), Conflict.bIsSuccess);
	TestTrue(
		TEXT("Stale candidate reports optimistic concurrency conflict"),
			Conflict.Error == ESCPersistenceError::ConcurrentCommit);
	TestEqual(
		TEXT("Stale session live state is unchanged"),
			Other->GetCommittedSnapshot().World.TotalMinutes,
			static_cast<int64>(480));
	TestEqual(
		TEXT("Published head is not overwritten by stale candidate"),
			Fixture.Store->ReadCommitted(TEXT("slot_1")).Snapshot->World.TotalMinutes, static_cast<int64>(600));

	TOptional<FSCPersistentSnapshot> WrongWorld = Other->CreateCandidate();
	WrongWorld->World.WorldId = TEXT("world_other");
	TestFalse(
		TEXT("Candidate cannot switch stable WorldId"),
			Other->CommitCandidate(WrongWorld.GetValue(), TEXT("wrong")).bIsSuccess);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCWorldRestAdapterTest,
	"SC.Integration.Persistence.WorldRestAdapterPublishesNativeCandidate",
	PersistenceTestFlags)

bool FSCWorldRestAdapterTest::RunTest(const FString& Parameters)
{
	FSCPersistenceTestFixture Fixture;
	TestTrue(
		TEXT("Adapter seed succeeds"),
			Fixture.World->StartNewSlot(TEXT("auto"), Fixture.InitialSnapshot(), TEXT("seed")).bIsSuccess);
	TSharedRef<ISCAnchorRestSaveAdapter> Adapter = MakeShared<FSCNativeAnchorRestSaveAdapter>(Fixture.World);
	FSCAnchorRestService RestService;
	TestTrue(TEXT("World rest service accepts the native adapter"), RestService.Configure(Adapter));

	FSCWorldClock Clock;
	FSCMonsterCooldownSet Cooldowns;
	TestTrue(
		TEXT("Long cooldown uses native simulation ticks"),
			Cooldowns.SetCooldownSeconds(TEXT("room_a"), TEXT("monster_a"), 2000.0));
	TestTrue(
		TEXT("Short cooldown uses native simulation ticks"),
			Cooldowns.SetCooldownSeconds(TEXT("room_a"), TEXT("monster_b"), 500.0));
	FSCAnchorRestRequest Request;
	Request.AnchorId = TEXT("anchor_start");
	Request.AnchorRoomId = TEXT("room_start");
	Request.Target = ESCAnchorRestTarget::Dawn;
	Request.bIsAnchorActivated = true;
	FSCAnchorRestInteractionContext Context;
	Context.CurrentRoomId = TEXT("room_start");
	Context.CurrentInteractableId = TEXT("anchor_start");
	Context.bIsInRange = true;

	Fixture.FaultBackend->FailNext(ESCPersistenceIoOperation::Write, TEXT("resources.scb"));
	const FSCAnchorRestResult Failed = RestService.TryRest(Clock, Cooldowns, Request, Context);
	TestFalse(TEXT("World candidate fails when native block write fails"), Failed.bSucceeded);
	TestEqual(TEXT("World runtime clock is not swapped on failure"), Clock.GetTotalMinutes(), static_cast<int64>(480));
	TestEqual(
		TEXT("Persistent clock is not swapped on failure"),
			Fixture.World->GetCommittedSnapshot().World.TotalMinutes,
			static_cast<int64>(480));

	const FSCAnchorRestResult Succeeded = RestService.TryRest(Clock, Cooldowns, Request, Context);
	TestTrue(TEXT("World candidate commits through the native adapter"), Succeeded.bSucceeded);
	TestEqual(TEXT("World runtime receives committed clock"), Clock.GetTotalMinutes(), static_cast<int64>(1740));
	TestEqual(
		TEXT("Native snapshot stores the same clock"),
			Fixture.World->GetCommittedSnapshot().World.TotalMinutes,
			static_cast<int64>(1740));
	TestTrue(
		TEXT("Adapter preserves the world candidate commit ID"),
			Succeeded.Candidate.IsSet() &&
				Fixture.World->GetActiveMetadata().CommitId == Succeeded.Candidate->CommitId);
	TestEqual(
		TEXT("Native adapter removes expired cooldown"),
			Fixture.World->GetCommittedSnapshot().World.MonsterCooldowns.Num(),
			1);
	const FSCMonsterCooldown* PersistedCooldown =
		Fixture.FindCooldown(Fixture.World->GetCommittedSnapshot(), TEXT("monster_a"));
	TestTrue(TEXT("Native adapter stores remaining cooldown by stable ID"), PersistedCooldown != nullptr);
	if (PersistedCooldown)
	{
		TestEqual(TEXT("60 Hz ticks convert back to source seconds"), PersistedCooldown->RemainingSeconds, 740.0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCGmAndPathGateTest, "SC.Integration.Persistence.DebugGmAndPathGates", PersistenceTestFlags)

bool FSCGmAndPathGateTest::RunTest(const FString& Parameters)
{
	TestFalse(TEXT("Non-debug build never grants GM"), FSCWorldPersistence::EvaluateGmPermission(false, true));
	TestFalse(TEXT("Guest never grants GM"), FSCWorldPersistence::EvaluateGmPermission(true, false));
	TestTrue(
		TEXT("Debug host is the only permitted GM context"), FSCWorldPersistence::EvaluateGmPermission(true, true));

	FSCPersistenceTestFixture Fixture;
	TestTrue(
		TEXT("GM seed succeeds"),
			Fixture.World->StartNewSlot(TEXT("auto"), Fixture.InitialSnapshot(), TEXT("seed")).bIsSuccess);
	FSCResourceTransactionRequest Gm;
	Gm.TransactionId = FGuid::NewGuid();
	Gm.CommandId = TEXT("gm.resource.adjust");
	Gm.OperatorId = TEXT("local.host");
	Gm.Reason = TEXT("Named adjustment");
	Gm.Deltas = {{TEXT("credits"), 5}};
	TestFalse(
		TEXT("Normal resource use case cannot invoke a GM command"),
			Fixture.World->ApplyResourceTransaction(Gm).bIsSuccess);

#if UE_BUILD_DEBUG
	TestFalse(TEXT("Debug guest is rejected"), Fixture.World->ExecuteNamedGmTransaction(Gm, false).bIsSuccess);
	const FSCPersistenceResult GmResult = Fixture.World->ExecuteNamedGmTransaction(Gm, true);
	TestTrue(TEXT("Debug host named adjustment commits"), GmResult.bIsSuccess);
	TestEqual(
		TEXT("Debug host adjustment is durable"),
			Fixture.Store->ReadCommitted(
				TEXT("auto")).Snapshot->Resources.Balances.FindRef(TEXT("credits")), static_cast<int64>(12));
	FSCResourceTransactionRequest Unknown = Gm;
	Unknown.TransactionId = FGuid::NewGuid();
	Unknown.CommandId = TEXT("gm.file.write");
	TestFalse(
		TEXT("No arbitrary file GM command exists"), Fixture.World->ExecuteNamedGmTransaction(Unknown, true).bIsSuccess);
#else
	const FSCPersistenceResult GmResult = Fixture.World->ExecuteNamedGmTransaction(Gm, true);
	TestFalse(TEXT("Non-debug runtime rejects even a host"), GmResult.bIsSuccess);
	TestTrue(TEXT("Non-debug rejection is PermissionDenied"), GmResult.Error == ESCPersistenceError::PermissionDenied);
	TestEqual(
		TEXT("Rejected GM cannot change live balance"),
			Fixture.World->GetCommittedSnapshot().Resources.Balances.FindRef(TEXT("credits")), static_cast<int64>(7));
	TestEqual(
		TEXT("Rejected GM cannot change durable balance"),
			Fixture.Store->ReadCommitted(
				TEXT("auto")).Snapshot->Resources.Balances.FindRef(TEXT("credits")), static_cast<int64>(7));
#endif

	const FSCPersistenceResult Traversal =
		Fixture.World->StartNewSlot(TEXT("../outside"), Fixture.InitialSnapshot(), TEXT("bad"));
	TestFalse(TEXT("Slot traversal is rejected before I/O"), Traversal.bIsSuccess);
	TestTrue(TEXT("Traversal has InvalidSlot error"), Traversal.Error == ESCPersistenceError::InvalidSlot);
	FString IgnoredError;
	TSharedRef<FSCSaveSlotStore> RemoteStore =
		MakeShared<FSCSaveSlotStore>(TEXT("//server/share"), Fixture.NativeBackend);
	TestFalse(TEXT("UNC persistence roots are rejected"), RemoteStore->IsValid(IgnoredError));
	TestFalse(
		TEXT("Rejected UNC root cannot publish"),
			RemoteStore->PublishSnapshot(
				TEXT("auto"), Fixture.InitialSnapshot(), TEXT("bad"), FGuid(), FGuid::NewGuid()).bIsSuccess);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCUnsupportedBankTest, "SC.Integration.Persistence.UnsupportedBankPreventsPublish", PersistenceTestFlags)

bool FSCUnsupportedBankTest::RunTest(const FString& Parameters)
{
	for (const uint8 Version : {1, 99})
	{
		FSCPersistenceTestFixture Fixture;
		const FSCPersistentSnapshot Snapshot = Fixture.InitialSnapshot();
		const FString Slot = TEXT("auto");
		const auto Seed = Fixture.World->StartNewSlot(Slot, Snapshot, TEXT("seed"));
		if (!TestTrue(TEXT("Seed publishes bank 1"), Seed.bIsSuccess))
		{
			return false;
		}
		const FString Directory = Fixture.RootDirectory / TEXT("Slots/auto");
		const FString ProtectedPath = Directory / TEXT("manifest.0.scm");
		TArray64<uint8> Protected;
		FString Error;
		if (!TestTrue(
				TEXT("Read envelope"),
					Fixture.NativeBackend->ReadFile(
						Directory / TEXT("manifest.1.scm"), SCPersistence::MaxManifestBytes, Protected, Error) &&
						Protected.Num() >= 12))
		{
			return false;
		}
		Protected[8] = Version;
		if (!TestTrue(
				TEXT("Install unsupported sibling"),
					Fixture.NativeBackend->WriteFileAtomically(ProtectedPath, Protected, Error)))
		{
			return false;
		}
		const auto Result =
			Fixture.Store->PublishSnapshot(Slot, Snapshot, TEXT("next"), Seed.CommitId, FGuid::NewGuid());
		TestTrue(TEXT("Unsupported bank vetoes publication"), Result.Error == ESCPersistenceError::UnsupportedVersion);
		TArray64<uint8> After;
		TestTrue(
			TEXT("Unsupported bank is unchanged"),
				Fixture.NativeBackend->ReadFile(ProtectedPath, SCPersistence::MaxManifestBytes, After, Error) &&
					After == Protected);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCCodecValidationTest, "SC.Integration.Persistence.CodecValidationAndVersioning", PersistenceTestFlags)

bool FSCCodecValidationTest::RunTest(const FString& Parameters)
{
	const TArray64<uint8> Abc = {0x61, 0x62, 0x63};
	TestTrue(
		TEXT("BLAKE3 digest matches the abc vector"),
			SCPersistenceCodec::HashBytes(Abc).Equals(
				TEXT("6437b3ac38465133ffb63b75273a8db548c558465d79db03fd359c6cd5bd9d85"), ESearchCase::IgnoreCase));

	const FSCPersistentSnapshot Snapshot = FSCPersistenceTestFixture::InitialSnapshot();
	TArray64<uint8> First;
	TArray64<uint8> Second;
	FString Error;
	TestTrue(
		TEXT("World encoding succeeds"),
			SCPersistenceCodec::EncodeWorld(Snapshot.World, First, Error) == ESCPersistenceError::None);
	TestTrue(
		TEXT("Second world encoding succeeds"),
			SCPersistenceCodec::EncodeWorld(Snapshot.World, Second, Error) == ESCPersistenceError::None);
	TestTrue(TEXT("Stable IDs produce deterministic bytes"), First == Second);

	TArray64<uint8> Unsupported = First;
	Unsupported[8] = 99;
	FSCPersistentWorldState DecodedWorld;
	TestTrue(
		TEXT("Unknown block version is rejected explicitly"),
			SCPersistenceCodec::DecodeWorld(Unsupported, DecodedWorld, Error) ==
				ESCPersistenceError::UnsupportedVersion);
	TArray64<uint8> Trailing = First;
	Trailing.Add(0);
	TestTrue(
		TEXT("Trailing bytes are rejected"),
			SCPersistenceCodec::DecodeWorld(Trailing, DecodedWorld, Error) == ESCPersistenceError::CorruptData);

	FSCPersistentSnapshot Negative = Snapshot;
	Negative.Resources.Balances.Add(TEXT("credits"), -1);
	TestTrue(
		TEXT("Negative durable balances are invalid"),
			SCPersistenceCodec::ValidateSnapshot(Negative, Error) == ESCPersistenceError::InvalidArgument);
	FSCPersistentSnapshot Duplicate = Snapshot;
	const FSCMonsterCooldown DuplicateCooldown = Duplicate.World.MonsterCooldowns[0];
	Duplicate.World.MonsterCooldowns.Add(DuplicateCooldown);
	TestTrue(
		TEXT("Duplicate stable monster identity is invalid"),
			SCPersistenceCodec::ValidateSnapshot(Duplicate, Error) == ESCPersistenceError::InvalidArgument);
	return true;
}

#endif
