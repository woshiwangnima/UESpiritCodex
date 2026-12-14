#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "UI/Gameplay/SCGameplayView.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCGameplayIntentTest,
	"SC.UI.Gameplay.Intents",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSCGameplayIntentTest::RunTest(const FString&)
{
	using I = ESCGameplayIntent;
	USCGameplayViewModel* VM = NewObject<USCGameplayViewModel>();
	TArray<FSCGameplayCommand> Received;
	VM->OnRequested.BindLambda([&](FSCGameplayCommand C) { Received.Add(C); });
	TestFalse(TEXT("No committed slot"), VM->Activate(VM->GetRevision(), {I::Continue}));
	FSCGameplaySnapshot Battle;
	Battle.Page = ESCGameplayPage::Battle;
	FSCGameplaySkill Skill;
	Skill.Action.Id = TEXT("basic");
	Skill.Targets.Add(FSCGameplayRow{TEXT("enemy2"), FText::FromString(TEXT("Second opponent")), FText::GetEmpty()});
	Battle.Skills.Add(Skill);
	VM->Present(Battle);
	TestTrue(TEXT("Enter targeting"), VM->Activate(VM->GetRevision(), {I::ChooseSkill, TEXT("basic")}));
	TestEqual(TEXT("No speculative submission"), Received.Num(), 0);
	const TArray<FSCGameplayControl> Targets = VM->GetControls();
	if (!TestEqual(TEXT("Target and Cancel"), Targets.Num(), 2))
	{
		return false;
	}
	TestTrue(TEXT("Injected name"), Targets[0].Label.ToString().Contains(TEXT("Second opponent")));
	USCGameplayButton* Button = NewObject<USCGameplayButton>();
	Button->Configure(VM, Targets[0]);
	Button->OnClicked.Broadcast();
	if (!TestEqual(TEXT("One submission"), Received.Num(), 1))
	{
		return false;
	}
	TestTrue(
		TEXT("Exact skill and target"),
			Received[0].Intent == I::SubmitSkill &&
				Received[0].Id == TEXT("basic") && Received[0].Target == TEXT("enemy2"));
	VM->Present(Battle);
	Button->OnClicked.Broadcast();
	TestEqual(TEXT("Previous turn ignored"), Received.Num(), 1);
	FSCGameplaySnapshot World;
	World.Page = ESCGameplayPage::World;
	World.Exploration.SelectedReserveSkill = TEXT("SK_YL_RES");
	World.Exploration.bReserveReady = true;
	VM->Present(World);
	auto* Reserve = NewObject<USCGameplayButton>();
	Reserve->Configure(VM, VM->GetControls()[0]);
	Reserve->OnPressed.Broadcast();
	Reserve->OnClicked.Broadcast();
	TestEqual(TEXT("press without click duplicate"), Received.Num(), 2);
	World.Exploration.bReserveReady = false;
	VM->Present(World);
	Reserve->OnPressed.Broadcast();
	TestEqual(TEXT("stale reserve ignored"), Received.Num(), 2);
	return true;
}
#endif
