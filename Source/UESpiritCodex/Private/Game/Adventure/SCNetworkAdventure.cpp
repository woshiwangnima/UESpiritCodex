#include "Game/Adventure/SCNetworkAdventure.h"
#include "Core/Logging/LogCategoryDefine.h"
#include "Engine/World.h"
#include "GameFramework/GameSession.h"
#include "Misc/CommandLine.h"

ASCNetworkAdventure::ASCNetworkAdventure()
{
	PlayerControllerClass = ASCNetworkController::StaticClass();
}
void ASCNetworkAdventure::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);
	auto* PC = CastChecked<ASCNetworkController>(NewPlayer);
	const bool Host = PC->IsLocalController();
	const FString Id = Host ? Service.GetHostPlayerId() : FGuid::NewGuid().ToString();
	const bool Joined = Host || Service.JoinWorld(Id).IsSuccess();
	if (!Joined)
	{
		if (!Host)
		{
			Service.LeaveWorld(Id);
		}
		GameSession->KickPlayer(PC, FText::FromString(TEXT("Adventure party unavailable")));
		return;
	}
	Members.Add(PC, Id);
	Service.AuthoritySetActorOwnership(Service.GetHostPlayerId(), Id, {Id + TEXT(".unit")});
	if (Host)
	{
		const FString Root =
			FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("NetworkAdventureSandbox"), FGuid::NewGuid().ToString());
		HostSlot = MakeUnique<FSCAdventureCoordinator>(
			MakeShared<FSCSaveSlotStore>(Root, MakeShared<FSCNativeFileBackend>()), TEXT("lookout"));
		SCPrologue::FProgress SeedProgress;
		SeedProgress.Taps = 9;
		SeedProgress.Abilities.Add(TEXT("walk"));
		const bool Ready = HostSlot->NewProfile(FVector::ZeroVector) &&
						   HostSlot->SaveProgress(SeedProgress, FVector::ZeroVector) &&
						   HostSlot->Recruit(FVector::ZeroVector);
		Service.AuthoritySetMonsterAvailability(Id, TEXT("quiet_lookout"), Ready);
		SC_LOG(LogSCCoop, Log, TEXT("CoopSandbox root=%s ready=%d"), *Root, Ready);
	}
	SC_LOG(LogSCCoop, Log, TEXT("CoopAdmission player=%s party=%d"), *Id, Service.IsPartyMember(Id));
	Publish();
}
void ASCNetworkAdventure::Logout(AController* Exiting)
{
	FString Id;
	if (Members.RemoveAndCopyValue(Cast<ASCNetworkController>(Exiting), Id))
	{
		Service.LeaveWorld(Id);
		Publish();
	}
	Super::Logout(Exiting);
}
void ASCNetworkAdventure::Tick(float Delta)
{
	// Network sessions do not open the standalone slot or construct its local widgets.
	ASCExplorationTestMode::Tick(Delta);
	FSCCoopEncounterRequest Before, After;
	if (Service.TryGetPendingRequest(Before))
	{
		Service.AuthorityAdvanceTime(Service.GetHostPlayerId(), Delta);
		if (!Service.TryGetPendingRequest(After))
		{
			Publish();
		}
	}
}
void ASCNetworkAdventure::Publish()
{
	FSCCoopEncounterRequest R;
	Service.TryGetPendingRequest(R);
	FSCCoopEncounter E;
	Service.TryGetEncounter(Service.GetActiveEncounterId(), E);
	// Queue remote views before invoking the listen host, whose local RPC may synchronously issue another intent.
	for (bool Local : {false, true})
	{
		for (const auto& Member : Members)
		{
			if (Member.Key->IsLocalController() == Local)
			{
				const bool Party = Service.IsPartyMember(Member.Value);
				Member.Key->ClientView(
					Members.Num(),
					Service.GetPartyLeaderId(),
					Service.GetPartyMemberIds(),
					Member.Value,
					Party ? R.RequestId : FString(),
					Party ? E.EncounterId : FString(),
					Party ? E.CurrentActorId : FString());
			}
		}
	}
}
void ASCNetworkController::CoopParty(bool Create)
{
	ServerParty(Create);
}
void ASCNetworkController::ServerParty_Implementation(bool Create)
{
	auto* M = GetWorld()->GetAuthGameMode<ASCNetworkAdventure>();
	if (!M || !M->Members.Contains(this))
	{
		return;
	}
	const FString Id = M->Members[this];
	if ((Create ? M->Service.CreateParty(Id) : M->Service.JoinParty(Id)).IsSuccess())
	{
		M->Publish();
	}
}
void ASCNetworkController::CoopRequest()
{
	ServerRequest();
}
void ASCNetworkController::CoopConfirm()
{
	ServerConfirm(Pending);
}
void ASCNetworkController::CoopControl(FString Unit)
{
	ServerControl(Active, Unit, FGuid::NewGuid().ToString());
}
void ASCNetworkController::ServerRequest_Implementation()
{
	auto* M = GetWorld()->GetAuthGameMode<ASCNetworkAdventure>();
	if (M && M->Members.Contains(this))
	{
		auto Result = M->Service.RequestEncounter(M->Members[this], TEXT("quiet_lookout"));
		SC_LOG(LogSCCoop, Log, TEXT("CoopRequest player=%s accepted=%d"), *M->Members[this], Result.IsSuccess());
		if (Result.IsSuccess())
		{
			M->Publish();
		}
	}
}
void ASCNetworkController::ServerConfirm_Implementation(const FString& Request)
{
	auto* M = GetWorld()->GetAuthGameMode<ASCNetworkAdventure>();
	if (!M || !M->Members.Contains(this) || Request.Len() > 128)
	{
		return;
	}
	auto Result = M->Service.ConfirmEncounter(M->Members[this], Request);
	SC_LOG(
		LogSCCoop,
		Log,
		TEXT("CoopConfirm player=%s leader=%s accepted=%d"),
			*M->Members[this],
			*M->Service.GetPartyLeaderId(),
			Result.IsSuccess());
	if (!Result.IsSuccess() || Result.bIsDuplicate)
	{
		return;
	}
	FSCCoopEncounter E;
	if (!M->Service.TryGetEncounter(Result.EncounterId, E) || E.Actors.IsEmpty())
	{
		return;
	}
	FSCBattleSession Template(71);
	M->Units.Reset();
	for (const auto& Owned : E.Actors)
	{
		auto& U = M->Units.Add_GetRef(Template.GetAlly());
		U.UnitId = Owned.ActorId;
	}
	M->Units.Add(Template.GetEnemy());
	TArray<FSCCombatUnit*> Order;
	for (auto& U : M->Units)
	{
		Order.Add(&U);
	}
	M->Timeline.Setup(Order, ESCCombatAdvantage::None, {});
	M->AdvanceBattle(E.EncounterId);
	M->Publish();
}
void ASCNetworkController::ServerControl_Implementation(
	const FString& Encounter, const FString& Unit, const FString& Command)
{
	auto* M = GetWorld()->GetAuthGameMode<ASCNetworkAdventure>();
	if (M && M->Members.Contains(this) && Encounter.Len() <= 128 && Unit.Len() <= 128 && Command.Len() <= 64)
	{
		M->Control(this, Encounter, Unit, Command);
	}
}
void ASCNetworkAdventure::Control(
	ASCNetworkController* PC, const FString& Encounter, const FString& Unit, const FString& Command)
{
	auto Result = Service.SubmitActorCommand(Members[PC], Encounter, Unit, Command);
	SC_LOG(
		LogSCCoop,
		Log,
		TEXT("CoopControl player=%s unit=%s accepted=%d error=%d sequence=%lld"),
			*Members[PC],
			*Unit,
			Result.IsSuccess(),
			int32(Result.ErrorCode),
			Result.CommandSequence);
	if (!Result.IsSuccess() || Result.bIsDuplicate)
	{
		return;
	}
	if (Unit != CurrentUnit)
	{
		return;
	}
	auto* Actor = Units.FindByPredicate([&](const auto& U) { return U.UnitId == Unit; });
	if (!Actor)
	{
		return;
	}
	Hit(*Actor, Units.Last());
	AdvanceBattle(Encounter);
	Publish();
}
void ASCNetworkAdventure::Hit(FSCCombatUnit& Actor, FSCCombatUnit& Target)
{
	const double Ratio = Actor.Side == ESCCombatSide::Ally ? 0.21 : 0.65;
	auto Impact =
		FSCDamageRules::ResolveHit(&Actor, &Target, Ratio, ESCDamageType::Physical, 1.0, {}, CombatRolls.FRand());
	FSCDamageRules::ApplyDamage(&Target, Impact.Amount, TEXT("physical"));
	Timeline.Consume(&Actor);
	SC_LOG(LogSCCoop, Verbose, TEXT("CoopHit actor=%s target=%s hp=%.1f"), *Actor.UnitId, *Target.UnitId, Target.HP);
}
void ASCNetworkAdventure::AdvanceBattle(const FString& Encounter)
{
	const FString Host = Service.GetHostPlayerId();
	TArray<FSCCombatUnit*> Order;
	for (auto& U : Units)
	{
		Order.Add(&U);
	}
	CurrentUnit.Reset();
	while (Units.Last().IsAlive())
	{
		auto* Target =
			Units.FindByPredicate([](const auto& U) { return U.Side == ESCCombatSide::Ally && U.IsAlive(); });
		if (!Target)
		{
			Service.AuthoritySettleEncounter(Host, Encounter, ESCCoopBattleResult::Defeat, {});
			return;
		}
		auto* Actor = Timeline.Next(Order).Unit;
		if (Actor->Side == ESCCombatSide::Ally)
		{
			CurrentUnit = Actor->UnitId;
			Service.AuthoritySetCurrentActor(Host, Encounter, CurrentUnit);
			return;
		}
		Hit(*Actor, *Target);
	}
	if (HostSlot && HostSlot->AwardLookout(FVector::ZeroVector))
	{
		auto Result = Service.AuthoritySettleEncounter(Host, Encounter, ESCCoopBattleResult::Victory, {120, 60});
		const bool Loaded = HostSlot->Continue();
		SC_LOG(
			LogSCCoop,
			Log,
			TEXT("CoopSettlement accepted=%d reloaded=%d receipts=%d gold=%lld xp=%lld"),
				Result.IsSuccess(),
				Loaded,
				HostSlot->State().RewardReceipts.Num(),
				HostSlot->Balance(TEXT("gold")), HostSlot->Balance(TEXT("experience")));
	}
	else
	{
		SC_LOG(LogSCCoop, Error, TEXT("CoopSettlement durable publish failed encounter=%s stage=award"), *Encounter);
	}
}
void ASCNetworkController::ClientView_Implementation(
	int32 WorldCount,
	const FString& Leader,
	const TArray<FString>& Roster,
	const FString& Self,
	const FString& Request,
	const FString& Encounter,
	const FString& Current)
{
	Pending = Request;
	Active = Encounter;
	SC_LOG(
		LogSCCoop,
		Verbose,
		TEXT("CoopView self=%s roster=%s request=%s encounter=%s current=%s"),
			*Self,
			*FString::Join(Roster, TEXT(",")), *Request, *Encounter, *Current);
#if !UE_BUILD_SHIPPING
	FString SmokeRole;
	if (!FParse::Value(FCommandLine::Get(), TEXT("SCNetworkRole="), SmokeRole) || WorldCount != 4)
	{
		return;
	}
	if (SmokeRole == TEXT("A"))
	{
		return; // Listen authority observes without joining the battle.
	}
	if (SmokeRole == TEXT("D"))
	{
		if (Roster.Num() == 2)
		{
			ServerControl(TEXT("coop.encounter.adventure.1"), TEXT("host.unit"), TEXT("outsider"));
		}
		return;
	}
	if (!SmokeStage && ((SmokeRole == TEXT("B") && Leader.IsEmpty()) || (SmokeRole != TEXT("B") && !Leader.IsEmpty())))
	{
		SmokeStage = 1;
		CoopParty(SmokeRole == TEXT("B"));
		return;
	}
	if (SmokeRole == TEXT("C") && Roster.Num() == 2 && SmokeStage == 1)
	{
		SmokeStage = 2;
		CoopRequest();
		return;
	}
	if (SmokeRole == TEXT("B") && !Pending.IsEmpty() && SmokeStage == 1)
	{
		SmokeStage = 2;
		CoopConfirm();
		return;
	}
	if (!Current.IsEmpty() && Current == Self + TEXT(".unit"))
	{
		if (SmokeRole == TEXT("C"))
		{
			CoopControl(TEXT("host.unit"));
		}
		CoopControl(Current);
	}
#endif
}
