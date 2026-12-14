#include "Game/Adventure/SCAdventureMode.h"
#include "UI/Gameplay/SCGmPanel.h"
#include "UI/Gameplay/SCTitleScreen.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "UI/Gameplay/SCGameplayView.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Engine/World.h"
#include "Components/InputComponent.h"
#include "DrawDebugHelpers.h"
#include "TimerManager.h"

static bool IsFullHUDPreview()
{
#if UE_BUILD_DEVELOPMENT
	return FParse::Param(FCommandLine::Get(), TEXT("SCFullHUD"));
#else
	return false;
#endif
}

ASCAdventureMode::ASCAdventureMode()
{
	PrimaryActorTick.bCanEverTick = true;
}
void ASCAdventureMode::Tick(float Dt)
{
	Super::Tick(Dt);
	auto* PC = GetWorld()->GetFirstPlayerController();
	auto* Pawn = PC ? Cast<ASCExplorationCharacter>(PC->GetPawn()) : nullptr;
	if (!Pawn)
	{
		return;
	}
	if (!Model)
	{
		Route = GetWorld()->SpawnActor<ASCPrologueRoute>();
		if (!Route)
		{
			return;
		}
		for (const auto& E : SCPrologue::Catalog())
		{
			if (FName(E.Id) == TEXT("quiet_lookout"))
			{
				Lookout = Route->Instance(E)->GetComponentLocation();
			}
			if (FName(E.Id) == TEXT("quiet_recruit"))
			{
				RecruitPoint = Route->Instance(E)->GetComponentLocation();
			}
		}
		const FString Root = (GIsAutomationTesting || IsFullHUDPreview())
								 ? FPaths::AutomationTransientDir() / FGuid::NewGuid().ToString()
								 : FSCSaveSlotStore::GetDefaultRootDirectory();
		Coordinator = MakeUnique<FSCAdventureCoordinator>(
			MakeShared<FSCSaveSlotStore>(Root, MakeShared<FSCNativeFileBackend>()), TEXT("adventure"));
		bCanContinue = Coordinator->Continue();
		Model = NewObject<USCGameplayViewModel>(this);
		Model->OnRequested.BindUObject(this, &ASCAdventureMode::Handle);
		EnableInput(PC);
		InputComponent->BindKey(EKeys::E, IE_Pressed, this, &ASCAdventureMode::RequestReserve);
#if UE_BUILD_DEBUG || (WITH_EDITOR && UE_BUILD_DEVELOPMENT)
		InputComponent->BindKey(EKeys::F6, IE_Pressed, this, &ASCAdventureMode::ToggleGmPanel);
#endif
		PC->bShowMouseCursor = true;
		PC->SetInputMode(FInputModeGameAndUI());
		Pawn->GetCharacterMovement()->DisableMovement();
#if UE_BUILD_DEVELOPMENT
		if (IsFullHUDPreview())
		{
			if (!Coordinator->NewProfile(Route->SpawnPoint(TEXT("prologue_walk"))))
			{
				return;
			}
			Page = ESCGameplayPage::World;
			Progress.Taps = 9;
			Progress.Abilities.Add(TEXT("walk"));
			Pawn->SetActorLocation(Route->SpawnPoint(TEXT("prologue_walk")));
			Pawn->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		}
#endif
		Present();
	}
	if (Page != ESCGameplayPage::World)
	{
		return;
	}
	auto* Capsule = Pawn->GetCapsuleComponent();
	auto Candidate = Progress;
	Route->BeforeMove(
		Candidate,
		Pawn->GetActorLocation(),
		FVector(
			Capsule->GetScaledCapsuleRadius(),
			Capsule->GetScaledCapsuleRadius(),
			Capsule->GetScaledCapsuleHalfHeight()),
		Pawn->GetVelocity().Z,
		Dt);
	const bool Near = Coordinator->State().Roster.IsEmpty() && Progress.Taps == 9 &&
					  FVector::DistSquared(Pawn->GetActorLocation(), RecruitPoint) < FMath::Square(85.0);
	if (Near != bNearRecruit)
	{
		bNearRecruit = Near;
		Present();
	}
	if ((Candidate.Abilities.Num() != Progress.Abilities.Num() ||
		 Candidate.Collected.Num() != Progress.Collected.Num() || Candidate.Checkpoint != Progress.Checkpoint) &&
		Coordinator->SaveProgress(Candidate, Pawn->GetActorLocation()))
	{
		Progress = MoveTemp(Candidate);
		Present();
	}
	const auto& Reserve = Coordinator->ReserveState();
	const bool Cooling = Reserve.CooldownSeconds > 0;
	const FVector Center = Pawn->GetActorLocation();
	if (Reserve.ChargeSecondsLeft > 0)
	{
		DrawDebugCircle(
			GetWorld(),
			Center,
			Reserve.Radius,
			48,
			FColor::Yellow,
			false,
			0,
			0,
			2,
			FVector::ForwardVector,
			FVector::UpVector,
			false);
	}
	LookoutGraceSeconds = FMath::Max(0.0f, LookoutGraceSeconds - Dt);
	const bool ReserveHit = Coordinator->AdvanceReserve(Dt, Center, Lookout, !bWon);
	if (Cooling && Reserve.CooldownSeconds <= 0)
	{
		Present();
	}
	if (!Coordinator->State().Roster.IsEmpty() && !bWon &&
		(ReserveHit || (LookoutGraceSeconds <= 0.0f &&
			FVector::DistSquared(Center, Lookout) < FMath::Square(70.0))))
	{
		Coordinator->CancelCharge();
		Battle.Emplace(FMath::Rand());
		Page = ESCGameplayPage::Battle;
		Pawn->GetCharacterMovement()->DisableMovement();
		Present();
	}
}
void ASCAdventureMode::RequestReserve()
{
	if (Model && Page == ESCGameplayPage::World)
	{
		Model->Activate(
			Model->GetRevision(),
			{ESCGameplayIntent::CastReserve, Model->GetSnapshot().Exploration.SelectedReserveSkill});
	}
}
void ASCAdventureMode::SyncAbilities()
{
	auto* PS = GetWorld()->GetFirstPlayerController()->GetPlayerState<ASCExplorationPlayerState>();
	if (!PS)
	{
		return;
	}
	const TCHAR* Names[] = {TEXT("walk"), TEXT("jump"), TEXT("run"), TEXT("crouch")};
	for (int32 I = 0; I < 4; ++I)
	{
		PS->SetMoveUnlocked(
			static_cast<ESCOrdinaryMove>(I),
			Page == ESCGameplayPage::World && Progress.Abilities.Contains(FName(Names[I])));
	}
}
void ASCAdventureMode::Handle(FSCGameplayCommand C)
{
	auto* Pawn = CastChecked<ASCExplorationCharacter>(GetWorld()->GetFirstPlayerController()->GetPawn());
	if (Page == ESCGameplayPage::Title &&
		(C.Intent == ESCGameplayIntent::NewGame || C.Intent == ESCGameplayIntent::Continue))
	{
		if (C.Intent == ESCGameplayIntent::NewGame ? !Coordinator->NewProfile(Route->SpawnPoint(TEXT("prologue_walk")))
												   : !Coordinator->Continue())
		{
			return;
		}
		bCanContinue = true;
		Progress = Coordinator->ProjectProgress();
		bWon = Coordinator->State().bLookoutCleared;
		LookoutGraceSeconds = 0.0f;
		Page = ESCGameplayPage::World;
		Pawn->SetActorLocation(Coordinator->State().Location);
		Pawn->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	}
	else if (Page == ESCGameplayPage::World && C.Intent == ESCGameplayIntent::CastReserve)
	{
		if (!Coordinator->CastReserve(C.Id, Pawn->GetActorLocation()))
		{
			return;
		}
	}
	else if (Page == ESCGameplayPage::World && C.Intent == ESCGameplayIntent::Interact && Progress.Taps < 9)
	{
		auto P = Progress;
		if (P.Tap(true, true, false, int64(FPlatformTime::Seconds() * 1000)) &&
			Coordinator->SaveProgress(P, Pawn->GetActorLocation()))
		{
			Progress = MoveTemp(P);
		}
	}
	else if (Page == ESCGameplayPage::World && C.Intent == ESCGameplayIntent::Interact && bNearRecruit)
	{
		if (Coordinator->Recruit(Pawn->GetActorLocation()))
		{
			bNearRecruit = false;
		}
	}
	else if (Page == ESCGameplayPage::Battle && C.Intent == ESCGameplayIntent::SubmitSkill)
	{
		if (!Battle->Submit(
				TEXT("CH_0003"), C.Id.ToString(), C.Target.IsNone() ? FString() : C.Target.ToString()).IsEmpty())
		{
			return;
		}
		while (Battle->Outcome() == ESCDuelState::Running && Battle->CurrentActor() == TEXT("slime_small"))
		{
			if (!Battle->Submit(TEXT("slime_small"), TEXT("SK_SLIME_BOUNCE"), TEXT("CH_0003")).IsEmpty())
			{
				break;
			}
		}
		if (Battle->Outcome() != ESCDuelState::Running)
		{
			const bool bRetreated = Battle->Outcome() == ESCDuelState::Retreat;
			if (bRetreated)
			{
				LookoutGraceSeconds = 4.0f;
			}
			bWon = Battle->Outcome() == ESCDuelState::Victory && Coordinator->AwardLookout(Pawn->GetActorLocation());
			Page = bWon || bRetreated ? ESCGameplayPage::World : ESCGameplayPage::Title;
			Battle.Reset();
			if (bWon || bRetreated)
			{
				Pawn->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
			}
		}
	}
	else if (
		Page == ESCGameplayPage::World && C.Intent == ESCGameplayIntent::OpenInventory &&
		Model->GetSnapshot().bCanOpenInventory)
	{
		Page = ESCGameplayPage::Inventory;
	}
	else if (
		Page == ESCGameplayPage::World && C.Intent == ESCGameplayIntent::OpenParty &&
		Model->GetSnapshot().bCanOpenParty)
	{
		Page = ESCGameplayPage::Party;
	}
	else if (Page == ESCGameplayPage::Party && C.Intent == ESCGameplayIntent::SelectMember)
	{
		ProfileMessage = Coordinator->SelectLead(FCString::Atoi64(*C.Id.ToString())) ? TEXT("Party lead changed")
																					 : TEXT("Selection not saved");
	}
	else if (Page == ESCGameplayPage::Inventory && C.Intent == ESCGameplayIntent::InspectItem)
	{
		if (C.Id == TEXT("pull"))
		{
			if (!Coordinator->PullStandard(ProfileMessage, FMath::Rand()))
			{
				ProfileMessage = TEXT("Pull not saved");
			}
		}
		else if (C.Id == TEXT("weapon"))
		{
			PreviewWeapon = Coordinator->Instance(TEXT("WP_0002"));
			PreviewLead = Coordinator->Balance(TEXT("party.lead"));
			ProfileMessage = FString::Printf(
				TEXT("Move weapon #%lld from member #%lld to lead #%lld?"),
					PreviewWeapon,
					Coordinator->Balance(TEXT("weapon.owner")), PreviewLead);
		}
		else if (C.Id == TEXT("confirm"))
		{
			ProfileMessage = Coordinator->BindWeapon(PreviewWeapon, PreviewLead) ? TEXT("Weapon equipped")
																				 : TEXT("Equipment not saved");
			PreviewWeapon = 0;
		}
	}
	else if (
		(Page == ESCGameplayPage::Inventory || Page == ESCGameplayPage::Party) && C.Intent == ESCGameplayIntent::Back)
	{
		Page = ESCGameplayPage::World;
		PreviewWeapon = 0;
		ProfileMessage.Reset();
	}
	else
	{
		return;
	}
	Present();
}
void ASCAdventureMode::Present()
{
	SyncAbilities();
	FSCGameplaySnapshot S;
	S.Page = Page;
	S.bCanContinue = bCanContinue;
	if (bNearRecruit && Page == ESCGameplayPage::World)
	{
		S.Interaction = NSLOCTEXT("SCGameplay","Recruit","Recruit");
	}
	if (Page == ESCGameplayPage::Party)
	{
		S.Status = ProfileMessage.IsEmpty()
			? NSLOCTEXT("SCGameplay","PickLead","Select party lead"): FText::FromString(ProfileMessage);
		for (const TCHAR* Id : {TEXT("CH_0001"), TEXT("CH_0002"), TEXT("CH_0003")})
		{
			const int64 N = Coordinator->Instance(Id);
			if (N)
			{
				S.Party.Add(
					{FName(*LexToString(N)),
					 FText::FromString(
						 FString::Printf(TEXT("%s #%lld"), Id, N)),
						 N == Coordinator->Balance(TEXT("party.lead"))
							  ? NSLOCTEXT("SCGameplay","Lead","Lead"): NSLOCTEXT("SCGameplay","Select","Select")});
			}
		}
	}
	if (Page == ESCGameplayPage::Inventory)
	{
		S.Status = FText::FromString(ProfileMessage);
		const int64 Tickets = Coordinator->Balance(TEXT("gacha_standard_ticket"));
		S.Inventory.Add({TEXT("pull"),
			NSLOCTEXT("SCGameplay","Warp","Standard warp (1 ticket)"),
				FText::AsNumber(Tickets),
				Tickets > 0 && !PreviewWeapon});
		if (Coordinator->Instance(TEXT("WP_0002")))
		{
			S.Inventory.Add({PreviewWeapon
							 ? FName(TEXT("confirm"))
							 : FName(
								   TEXT("weapon")),
								   FText::FromString(
									   PreviewWeapon ? TEXT("Confirm equip"): TEXT("Preview WP_0002 on lead")),
									   {},
									   Coordinator->Balance(TEXT("party.lead")) > 0});
		}
		for (const TCHAR* Id : {TEXT("gold"),
				 TEXT("experience"),
					 TEXT("MAT_ASC_1"),
						 TEXT("MAT_REFINE_WP_0002"),
							 TEXT("specific_lifeblood.CH_0001"),
								 TEXT("specific_lifeblood.CH_0002"), TEXT("specific_lifeblood.CH_0003")})
		{
			if (Coordinator->Balance(Id))
			{
				S.Inventory.Add({FName(Id), FText::FromString(Id), FText::AsNumber(Coordinator->Balance(Id)), false});
			}
		}
	}
	S.Heading = Page == ESCGameplayPage::Battle
		? NSLOCTEXT("SCGameplay","Battle","Battle")
			  : Page == ESCGameplayPage::Inventory
			  ? NSLOCTEXT("SCGameplay","Inventory","Inventory")
															  : Page == ESCGameplayPage::Party
					? NSLOCTEXT("SCGameplay","Party","Party") : NSLOCTEXT("SCGameplay","Title","Spirit Codex");
	if (Page == ESCGameplayPage::World)
	{
		auto& HUD = S.Exploration;
		for (const TCHAR* Feature : {TEXT("minimap"),
				 TEXT("world_clock"),
					 TEXT("team_panel"),
						 TEXT("function_gacha"),
							 TEXT("function_inventory"),
								 TEXT("function_team"), TEXT("function_character"), TEXT("function_zodiac")})
		{
			if (bGmPreviewHud || IsFullHUDPreview() || Coordinator->Balance(FString(TEXT("hud.unlock.")) + Feature) > 0)
			{
				HUD.UnlockedFeatures.Add(FName(Feature));
			}
		}
		// Keep navigation in existing adventure profiles available at the same milestones.
		if (!Coordinator->State().Roster.IsEmpty())
		{
			HUD.UnlockedFeatures.Add(TEXT("function_team"));
		}
		if (!Progress.Collected.IsEmpty() || bWon)
		{
			HUD.UnlockedFeatures.Add(TEXT("function_inventory"));
		}
		S.bCanOpenParty = HUD.UnlockedFeatures.Contains(TEXT("function_team"));
		S.bCanOpenInventory = HUD.UnlockedFeatures.Contains(TEXT("function_inventory"));
		HUD.MaxHealth = 1 + Progress.HealthCells;
		HUD.Health = 0.5f + Progress.HealthCells;
		HUD.MaxReservePoints = 2 + Progress.SpareCells;
		HUD.ReservePoints = Coordinator->ReservePoints();
		HUD.SelectedReserveSkill = Coordinator->ReserveSkill();
		HUD.bReserveReady = !HUD.SelectedReserveSkill.IsNone() && Coordinator->ReserveState().CooldownSeconds <= 0 &&
							HUD.ReservePoints >= 1;
		const int64 Lead = Coordinator->Balance(TEXT("party.lead"));
		for (const FString& Id : Coordinator->State().Roster)
		{
			const int64 Serial = Coordinator->Instance(Id);
			HUD.Members.Add({FName(*Id), Serial, Serial > 0 && Serial == Lead});
		}
		// Warp ownership is not a formation slot. Only include a pulled character when selected as lead.
		for (const auto& Entry :
			 {TPair<FString, FName>(TEXT("CH_0001"), TEXT("SK_CH_0001_RES")),
									{TEXT("CH_0002"), TEXT("SK_CH_0002_RES")}, {TEXT("CH_0003"), TEXT("SK_YL_RES")}})
		{
			if (Lead <= 0 || Coordinator->Instance(Entry.Key) != Lead)
			{
				continue;
			}
			if (!Coordinator->State().Roster.Contains(Entry.Key))
			{
				HUD.Members.Insert(FSCExplorationMember{FName(*Entry.Key), Lead, true}, 0);
			}
			break;
		}
#if UE_BUILD_DEVELOPMENT
		if (IsFullHUDPreview())
		{
			HUD.Health = 3.5f;
			HUD.MaxHealth = 6;
			HUD.Members = {
				{TEXT("CH_0003"), 1, true},
				 {TEXT("CH_0004"), 2, false}, {TEXT("CH_0001"), 3, false}, {TEXT("CH_0002"), 4, false}};
		}
#endif
		S.bWalkTutorial = Progress.Taps < 9;
		S.Heading = FText::GetEmpty();
		if (bWon)
		{
			S.Status = NSLOCTEXT("SCGameplay","Victory","Lookout defeated");
		}
		else if (S.bCanOpenInventory)
		{
			S.Status = FText::Format(NSLOCTEXT("SCGameplay","Balance","Credits: {0}"), Progress.Credits);
		}
		if (S.bWalkTutorial)
		{
			S.Interaction = NSLOCTEXT("SCGameplay","LearnWalk","Tap to learn to walk");
		}
	}
	if (Page == ESCGameplayPage::Inventory)
	{
		S.Inventory.Add(
			{TEXT("credits"), NSLOCTEXT("SCGameplay","Credits","Credits"), FText::AsNumber(Progress.Credits), false});
	}
	if (Page == ESCGameplayPage::Battle)
	{
		const auto& Ally = Battle->GetAlly();
		FSCBattleVitals Vitals;
		Vitals.Name = FText::FromString(Ally.DisplayName);
		Vitals.Health = Ally.HP;
		Vitals.Maximum = Ally.MaxHP;
		for (const auto& Layer : Ally.Shields) if (Layer.Value > 0) Vitals.Shields.Emplace(Layer.ColorKey, Layer.Value);
		if (Vitals.Shields.IsEmpty() && Ally.Shield > 0) Vitals.Shields.Emplace(TEXT("generic"), Ally.Shield);
		S.AllyVitals = MoveTemp(Vitals);
		S.ActionSequence = Battle->LastEvent().Sequence;
		for (const FSCActionValueEntry& Entry : Battle->GetDisplayOrder())
		{
			const FText Name = Entry.Side == ESCCombatSide::Ally
				? NSLOCTEXT("SCBattle", "Yanlin", "Yanlin")
				: NSLOCTEXT("SCBattle", "SmallSlime", "Small slime");
			auto& Card = S.ActionOrder.AddDefaulted_GetRef();
			Card.Name = Name;
			Card.UnitId = Entry.UnitId;
			Card.bEnemy = Entry.Side != ESCCombatSide::Ally;
			Card.AV = FMath::CeilToInt(Entry.AV);
		}
		S.Status = FText::Format(
			NSLOCTEXT("SCBattle", "DuelResources", "HP {0}   Slime {1}   Earth {2}   Energy {3}"),
			FMath::RoundToInt(Ally.HP),
			FMath::RoundToInt(Battle->GetEnemy().HP),
			Battle->EarthPoints(),
			Battle->EnergyPoints());
		FSCGameplaySkill Pass;
		Pass.Action = {TEXT("pass"), NSLOCTEXT("SCGameplay","PassTurn","Pass turn"), {}, Battle->CurrentActor() == TEXT("CH_0003")};
		Pass.bRequiresTarget = false;
		for (bool Shield : {false, true})
		{
			FSCGameplaySkill K;
			K.Action = {
				Shield
				? TEXT("SK_YL_AS")
							: TEXT("SK_YL_BA"),
								  Shield
								  ? NSLOCTEXT("SCGameplay","Guard","Guard")
							: NSLOCTEXT("SCGameplay","Attack","Attack"), {}, !Shield || Battle->EarthPoints() > 0};
			K.Targets.Add({Shield ? TEXT("CH_0003")
								  : TEXT("slime_small"),
										FText::FromString(
											Shield ? Battle->GetAlly().DisplayName : Battle->GetEnemy().DisplayName),
										{}});
			S.Skills.Add(MoveTemp(K));
		}
		S.Skills.Add(MoveTemp(Pass));
		FSCGameplaySkill Escape;
		Escape.Action = {TEXT("escape"), NSLOCTEXT("SCGameplay", "Retreat", "Retreat"), {}, true};
		Escape.bRequiresTarget = false;
		S.Skills.Add(MoveTemp(Escape));
	}
	auto* PC = GetWorld()->GetFirstPlayerController();
	if (Page != ESCGameplayPage::World && GmPanel)
	{
		GmPanel->RemoveFromParent();
		GmPanel = nullptr;
	}
	if (GameplayView && Model->GetSnapshot().Page != Page)
	{
		GameplayView->RemoveFromParent();
		GameplayView = nullptr;
	}
	if (Page != ESCGameplayPage::Title && TitleView)
	{
		TitleView->DeactivateWidget();
		TitleView->RemoveFromParent();
		TitleView = nullptr;
		UWidgetBlueprintLibrary::SetFocusToGameViewport();
	}
	Model->Present(MoveTemp(S));
	if (Page == ESCGameplayPage::Title && !TitleView)
	{
		auto* Class = LoadClass<USCTitleScreen>(nullptr, TEXT("/Game/SpiritCodex/UI/Title/WBP_Title.WBP_Title_C"));
		if (!ensureMsgf(Class, TEXT("Missing authored WBP_Title")))
		{
			return;
		}
		TitleView = CreateWidget<USCTitleScreen>(PC, Class);
		TitleView->SetModel(Model);
		TitleView->AddToViewport();
		TitleView->ActivateWidget();
		if (auto* Target = TitleView->GetDesiredFocusTarget())
		{
			Target->SetUserFocus(PC);
		}
	}
	else if (Page != ESCGameplayPage::Title && !GameplayView)
	{
		const TCHAR* Name = Page == ESCGameplayPage::World ? TEXT("WorldHUD")
														   : Page == ESCGameplayPage::Battle
			? TEXT("Battle")
			: Page == ESCGameplayPage::Party
			? TEXT("Party")
			: TEXT("InventoryWarp");
		const FString Path = FString::Printf(TEXT("/Game/SpiritCodex/UI/Gameplay/WBP_%s.WBP_%s_C"), Name, Name);
		auto* Class = LoadClass<USCGameplayView>(nullptr, *Path);
		if (!ensureMsgf(Class, TEXT("Missing gameplay view: %s"), *Path))
		{
			return;
		}
		GameplayView = CreateWidget<USCGameplayView>(PC, Class);
		GameplayView->SetPresentation(Model, nullptr);
		GameplayView->AddToPlayerScreen();
		UE_LOG(LogTemp, Display, TEXT("Mounted gameplay view %s"), *GameplayView->GetClass()->GetPathName());
#if UE_BUILD_DEVELOPMENT
		if (IsFullHUDPreview() && Page == ESCGameplayPage::World &&
			FParse::Param(FCommandLine::Get(), TEXT("SCFullHUDShot")))
		{
			FTimerHandle Timer;
			GetWorldTimerManager().SetTimer(
				Timer,
				FTimerDelegate::CreateWeakLambda(PC, [PC]() { PC->ConsoleCommand(TEXT("Shot ShowUI")); }),
				5.f,
				false);
		}
#endif
	}
}

void ASCAdventureMode::EndPlay(const EEndPlayReason::Type Reason)
{
	if (TitleView)
	{
		TitleView->DeactivateWidget();
		TitleView->RemoveFromParent();
	}
	if (GameplayView)
	{
		GameplayView->RemoveFromParent();
	}
	if (Model)
	{
		Model->OnRequested.Unbind();
	}
	Super::EndPlay(Reason);
}
