#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "World/ExplorationPlayer/SCExplorationPlayer.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCExplorationGrantTest,
	"SpiritCodex.World.ExplorationPlayer.AvatarAndUnlocks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSCExplorationGrantTest::RunTest(const FString&)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Transient world"), World))
	{
		return false;
	}
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	auto* State = World->SpawnActor<ASCExplorationPlayerState>(Spawn);
	auto* First = World->SpawnActor<ASCExplorationCharacter>(Spawn);
	auto* Next = World->SpawnActor<ASCExplorationCharacter>(Spawn);
	if (TestNotNull(
			TEXT("State"), State) &&
			TestNotNull(TEXT("First avatar"), First) && TestNotNull(TEXT("Replacement avatar"), Next))
	{
		State->AttachAvatar(First);
		State->SetMoveUnlocked(ESCOrdinaryMove::Jump, false);
		State->AttachAvatar(Next);
		auto* ASC = State->GetAbilitySystemComponent();
		TestTrue(TEXT("Owner survives replacement"), ASC->GetOwnerActor() == State);
		TestTrue(TEXT("New avatar"), ASC->GetAvatarActor() == Next);
		TestEqual(TEXT("One startup grant across both avatars"), ASC->GetActivatableAbilities().Num(), 1);
		TestFalse(TEXT("Jump remains locked"), State->IsMoveUnlocked(ESCOrdinaryMove::Jump));
		TestFalse(
			TEXT("Locked ability cannot activate"), ASC->TryActivateAbilityByClass(USCOrdinaryJump::StaticClass()));
		TestTrue(TEXT("Walk independent of jump"), State->IsMoveUnlocked(ESCOrdinaryMove::Walk));
		State->SetMoveUnlocked(ESCOrdinaryMove::Jump, true);
		TestTrue(TEXT("Checkpoint re-enables jump"), State->IsMoveUnlocked(ESCOrdinaryMove::Jump));
		TestEqual(TEXT("Baseline walk"), State->Attributes->WalkSpeed.GetCurrentValue(), 108.f);
		TestEqual(TEXT("Baseline run"), State->Attributes->RunSpeed.GetCurrentValue(), 216.f);
	}
	World->DestroyWorld(false);
	return true;
}
#endif
