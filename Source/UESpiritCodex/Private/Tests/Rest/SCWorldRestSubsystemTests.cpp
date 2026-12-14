#include "World/Rest/SCWorldRestSubsystem.h"

#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"
#include "Tests/Rest/SCAnchorRestTestSaveAdapter.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCWorldRestSubsystemTest,
	"SC.Integration.AnchorRest.NativeGameInstanceSubsystemHostsSessionUseCase",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCWorldRestSubsystemTest::RunTest(const FString& Parameters)
{
	UGameInstance* Owner = NewObject<UGameInstance>(GetTransientPackage());
	Owner->AddToRoot();
	USCWorldRestSubsystem* Subsystem = NewObject<USCWorldRestSubsystem>(Owner);
	TSharedRef<FSCAnchorRestTestSaveAdapter> Adapter = MakeShared<FSCAnchorRestTestSaveAdapter>();

	FSCWorldClock InitialClock;
	TestTrue(TEXT("Initial time advances to day 2 03:00"), InitialClock.AdvanceMinutes(1140));
	FSCMonsterCooldownSet InitialCooldowns;
	InitialCooldowns.SetCooldownSeconds(TEXT("start_room"), TEXT("mon_start_slime_a"), 90.0);
	TestTrue(
		TEXT("Host accepts a validated initial session"), Subsystem->InitializeSession(InitialClock, InitialCooldowns));
	TestTrue(TEXT("Host accepts the native save adapter"), Subsystem->ConfigureAnchorRest(Adapter));

	bool bRejectedSessionReplacement = false;
	bool bRejectedAdapterReplacement = false;
	Adapter->BeforeResult =
		[Subsystem, InitialClock, InitialCooldowns, &bRejectedSessionReplacement, &bRejectedAdapterReplacement]() {
			bRejectedSessionReplacement = !Subsystem->InitializeSession(InitialClock, InitialCooldowns);
			bRejectedAdapterReplacement = !Subsystem->ConfigureAnchorRest(MakeShared<FSCAnchorRestTestSaveAdapter>());
		};

	int32 EventCount = 0;
	Subsystem->OnAnchorRestCommitted().AddLambda([&EventCount](const FSCAnchorRestCandidate&) { ++EventCount; });
	FSCAnchorRestRequest Request;
	Request.AnchorId = TEXT("anchor_start");
	Request.AnchorRoomId = TEXT("start_room");
	Request.Target = ESCAnchorRestTarget::Dawn;
	Request.bIsAnchorActivated = true;
	FSCAnchorRestInteractionContext Context;
	Context.CurrentRoomId = TEXT("start_room");
	Context.CurrentInteractableId = TEXT("anchor_start");
	Context.bIsInRange = true;

	const FSCAnchorRestResult Result = Subsystem->RequestAnchorRest(Request, Context);
	TestTrue(TEXT("Native host executes the real rest use case"), Result.bSucceeded);
	TestEqual(
		TEXT("Host-owned clock advances to day 2 05:00"),
			Subsystem->GetWorldClock().GetTotalMinutes(),
			static_cast<int64>(1740));
	TestFalse(
		TEXT("Host-owned cooldown expires"),
			Subsystem->GetMonsterCooldowns().IsCoolingDown(TEXT("start_room"), TEXT("mon_start_slime_a")));
	TestEqual(TEXT("Host forwards one committed event"), EventCount, 1);
	TestTrue(TEXT("Session replacement is blocked during commit"), bRejectedSessionReplacement);
	TestTrue(TEXT("Adapter replacement is blocked during commit"), bRejectedAdapterReplacement);
	TestFalse(TEXT("Host is not stuck after commit"), Subsystem->IsRestInProgress());

	TestTrue(
		TEXT("Committed candidate can initialize a validated restored session"),
			Subsystem->InitializeSession(
				Adapter->CommittedCandidate->WorldClock, Adapter->CommittedCandidate->MonsterCooldowns));
	TestEqual(
		TEXT("Restored host clock is exact"), Subsystem->GetWorldClock().GetTotalMinutes(), static_cast<int64>(1740));
	TestFalse(
		TEXT("Restored host cooldown table is exact"),
			Subsystem->GetMonsterCooldowns().IsCoolingDown(TEXT("start_room"), TEXT("mon_start_slime_a")));

	Subsystem->Deinitialize();
	const FSCAnchorRestResult AfterTeardown = Subsystem->RequestAnchorRest(Request, Context);
	TestEqual(
		TEXT("Teardown releases the adapter"),
			static_cast<int32>(AfterTeardown.Error),
			static_cast<int32>(ESCAnchorRestError::SaveAdapterUnavailable));
	TestEqual(
		TEXT("Failed post-teardown request does not advance restored time"),
			Subsystem->GetWorldClock().GetTotalMinutes(),
			static_cast<int64>(1740));
	Owner->RemoveFromRoot();
	return true;
}

#endif
