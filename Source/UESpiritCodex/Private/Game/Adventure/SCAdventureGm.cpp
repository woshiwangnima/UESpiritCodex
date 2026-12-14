#include "Game/Adventure/SCAdventureMode.h"

#if UE_BUILD_DEBUG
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
#endif
