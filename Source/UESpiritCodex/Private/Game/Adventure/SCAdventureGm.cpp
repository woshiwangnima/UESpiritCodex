#include "Game/Adventure/SCAdventureMode.h"
#include "UI/Gameplay/SCGmPanel.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

void ASCAdventureMode::ToggleGmPanel()
{
#if UE_BUILD_DEBUG || (WITH_EDITOR && UE_BUILD_DEVELOPMENT)
	auto* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !PC->IsLocalPlayerController() || !HasAuthority() || !Coordinator || Page != ESCGameplayPage::World) return;
	if (GmPanel && GmPanel->IsInViewport()) { GmPanel->RemoveFromParent(); return; }
	if (!GmPanel)
	{
		auto* Class = LoadClass<USCGmPanel>(nullptr,TEXT("/Game/SpiritCodex/UI/Gameplay/WBP_GMPanel.WBP_GMPanel_C"));
		if (!ensure(Class)) return;
		GmPanel = CreateWidget<USCGmPanel>(PC, Class);
		if (!GmPanel) return;
		GmPanel->OnCommand.BindUObject(this, &ASCAdventureMode::HandleGmPanelCommand);
	}
	GmPanel->AddToPlayerScreen(200);
#endif
}

FString ASCAdventureMode::HandleGmPanelCommand(const FString& Command)
{
#if UE_BUILD_DEBUG || (WITH_EDITOR && UE_BUILD_DEVELOPMENT)
	auto* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !PC->IsLocalPlayerController() || !HasAuthority() || !Coordinator || Page != ESCGameplayPage::World || !PC->GetPawn()) return TEXT("No local Adventure world");
	if (Command == TEXT("player.position")) return PC->GetPawn()->GetActorLocation().ToString();
	if (Command == TEXT("gacha.balance")) return FString::Printf(TEXT("Currency: %lld   Standard: %lld   Limited: %lld"), Coordinator->Balance(TEXT("gacha_currency")), Coordinator->Balance(TEXT("gacha_standard_ticket")), Coordinator->Balance(TEXT("gacha_limited_ticket")));
	if (Command == TEXT("hud.preview.all") || Command == TEXT("hud.preview.reset"))
	{
		bGmPreviewHud = Command == TEXT("hud.preview.all");
		Present();
		return bGmPreviewHud ? TEXT("HUD preview on") : TEXT("HUD preview off");
	}
#if UE_BUILD_DEBUG
	return RunLocalGm(Command);
#endif
#endif
	return TEXT("Command unavailable in this build");
}

#if UE_BUILD_DEBUG
#include "Algo/Find.h"
#include "Data/Persistence/SCWorldPersistence.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/OutputDevice.h"

namespace
{
struct FGmGrant
{
	const TCHAR* Command;
	int32 Currency;
	int32 Standard;
	int32 Limited;
};
constexpr FGmGrant Grants[] = {
	{TEXT("gacha.currency.small"), 1600, 0, 0},
	{TEXT("gacha.currency.large"), 16000, 0, 0},
	{TEXT("gacha.ticket.standard"), 0, 10, 0},
	{TEXT("gacha.ticket.limited"), 0, 0, 10},
	{TEXT("gacha.ticket.both"), 0, 10, 10}
};

void DispatchGm(const TArray<FString>& Args, UWorld* World, FOutputDevice& Out)
{
	if (Args.IsEmpty() || (Args.Num() == 1 && Args[0] == TEXT("help")))
	{
		for (const auto& Grant : Grants) Out.Logf(TEXT("sc.gm %s"), Grant.Command);
		return;
	}
	auto* Mode = World && World->IsGameWorld() ? World->GetAuthGameMode<ASCAdventureMode>() : nullptr;
	if (!Mode || Args.Num() != 1)
	{
		Out.Log(TEXT("Expected sc.gm <command> in a local Adventure world. See sc.gm help."));
		return;
	}
	Out.Log(Mode->RunLocalGm(Args[0]));
}
FAutoConsoleCommandWithWorldArgsAndOutputDevice GAdventureGm(ECVF_Cheat, TEXT("sc.gm"),
	TEXT("Local Adventure GM. Use sc.gm help to list commands."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&DispatchGm));
}

FString ASCAdventureMode::RunLocalGm(const FString& Command)
{
	const auto* PC = GetWorld()->GetFirstPlayerController();
	if (!Coordinator || !Model || Page == ESCGameplayPage::Title || !PC || !PC->IsLocalPlayerController() || !HasAuthority())
		return TEXT("GM requires an active Adventure slot and a local host.");
	const FString Result = Coordinator->ExecuteGm(Command, true);
	Present();
	return Result;
}

FString FSCAdventureCoordinator::ExecuteGm(const FString& Command, bool bLocalHost)
{
	if (!bLocalHost || !Head.IsValid()) return TEXT("GM requires an active local host slot.");
	const auto* Grant = Algo::FindBy(Grants, Command, &FGmGrant::Command);
	if (!Grant) return TEXT("Unknown GM command. See sc.gm help.");

	FSCWorldPersistence Writer(Store);
	const auto Loaded = Writer.LoadSlot(Slot);
	if (!Loaded.bIsSuccess) return Loaded.Message;
	if (Writer.GetActiveMetadata().CommitId != Head) return TEXT("Slot changed. Reload before issuing GM commands.");

	FSCResourceTransactionRequest Request;
	Request.TransactionId = FGuid::NewGuid();
	Request.CommandId = TEXT("gm.resource.adjust");
	Request.OperatorId = TEXT("local.host");
	Request.Reason = Command;
	if (Grant->Currency) Request.Deltas.Add({TEXT("gacha_currency"), Grant->Currency});
	if (Grant->Standard) Request.Deltas.Add({TEXT("gacha_standard_ticket"), Grant->Standard});
	if (Grant->Limited) Request.Deltas.Add({TEXT("gacha_limited_ticket"), Grant->Limited});
	const auto Result = Writer.ExecuteNamedGmTransaction(Request, bLocalHost);
	if (!Result.bIsSuccess) return Result.Message;
	Snapshot = Writer.GetCommittedSnapshot();
	Head = Writer.GetActiveMetadata().CommitId;
	return FString::Printf(TEXT("%s: currency=%lld standard=%lld limited=%lld"), *Command,
		Balance(TEXT("gacha_currency")), Balance(TEXT("gacha_standard_ticket")), Balance(TEXT("gacha_limited_ticket")));
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCAdventureGmGrantTest, "SC.Integration.Adventure.GmGrants",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSCAdventureGmGrantTest::RunTest(const FString& Parameters)
{
	const FString Root = FPaths::AutomationTransientDir() / FGuid::NewGuid().ToString();
	auto Store = MakeShared<FSCSaveSlotStore>(Root, MakeShared<FSCNativeFileBackend>());
	FSCAdventureCoordinator Host(Store, TEXT("adventure"));
	if (!TestTrue(TEXT("Create isolated slot"), Host.NewProfile(FVector::ZeroVector))) return false;
	FSCAdventureCoordinator Stale(Store, TEXT("adventure"));
	TestTrue(TEXT("Second reader sees same slot"), Stale.Continue());
	const FGuid BeforeDenied = Store->ReadCommitted(TEXT("adventure")).CommitId;
	Host.ExecuteGm(TEXT("gacha.ticket.both"), false);
	Host.ExecuteGm(TEXT("unknown"), true);
	TestEqual(TEXT("Denied commands leave head unchanged"), Store->ReadCommitted(TEXT("adventure")).CommitId,
		BeforeDenied);
	TestEqual(TEXT("Guest receives no tickets"), Host.Balance(TEXT("gacha_standard_ticket")), int64(0));
	Host.ExecuteGm(TEXT("gacha.ticket.both"), true);
	TestEqual(TEXT("Standard tickets"), Host.Balance(TEXT("gacha_standard_ticket")), int64(10));
	TestEqual(TEXT("Limited tickets"), Host.Balance(TEXT("gacha_limited_ticket")), int64(10));
	Stale.ExecuteGm(TEXT("gacha.currency.large"), true);
	TestEqual(TEXT("Stale writer unchanged"), Stale.Balance(TEXT("gacha_currency")), int64(0));
	TestTrue(TEXT("Reload"), Stale.Continue());
	TestEqual(TEXT("Stale write was not persisted"), Stale.Balance(TEXT("gacha_currency")), int64(0));
	TestEqual(TEXT("Both grant persisted"), Stale.Balance(TEXT("gacha_limited_ticket")), int64(10));
	IFileManager::Get().DeleteDirectory(*Root, false, true);
	return true;
}
#endif
#endif
