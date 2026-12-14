#include "Game/AnchorRoom/SCAnchorRoomGameMode.h"

#include "Components/TextRenderComponent.h"
#include "Data/Persistence/SCNativeAnchorRestSaveAdapter.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/DefaultPawn.h"
#include "GameFramework/PlayerStart.h"
#include "Misc/Paths.h"
#include "UI/ViewModels/SCWorldClockViewModel.h"
#include "UI/Widgets/SCWorldClockView.h"
#include "World/Rest/SCWorldRestSubsystem.h"

namespace
{
	constexpr TCHAR AnchorRoomSaveSlot[] = TEXT("dev_anchor_room");
	constexpr TCHAR RoomId[] = TEXT("fixture.room");
	constexpr TCHAR AnchorId[] = TEXT("fixture.anchor");
	constexpr double Range = 250.0;
} // namespace

ASCAnchorRoomMarker::ASCAnchorRoomMarker()
{
	UTextRenderComponent* Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Marker"));
	SetRootComponent(Label);
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetText(FText::FromString(TEXT("ANCHOR")));
}

ASCAnchorRoomGameMode::ASCAnchorRoomGameMode()
{
	PlayerControllerClass = ASCAnchorRoomController::StaticClass();
	DefaultPawnClass = ADefaultPawn::StaticClass();
}

void ASCAnchorRoomGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
#if UE_BUILD_DEVELOPMENT || UE_BUILD_DEBUG
	if (GetNetMode() == NM_Standalone)
	{
		GetWorld()->SpawnActor<APlayerStart>(FVector::ZeroVector, FRotator::ZeroRotator);
		return;
	}
#endif
	ErrorMessage = TEXT("Anchor Room requires a standalone development session");
}

void ASCAnchorRoomController::BeginPlay()
{
	Super::BeginPlay();
#if UE_BUILD_DEVELOPMENT || UE_BUILD_DEBUG
	if (!IsLocalController() || GetNetMode() != NM_Standalone || !GetWorld()->GetAuthGameMode<ASCAnchorRoomGameMode>())
	{
		return;
	}
	Anchor = GetWorld()->SpawnActor<ASCAnchorRoomMarker>(FVector(160, 0, 45), FRotator(0, 180, 0));
	Session = GetGameInstance()->GetSubsystem<USCWorldRestSubsystem>();
	if (!Session || !Anchor)
	{
		ClientMessage(TEXT("Anchor Room initialization failed"));
		return;
	}
	OpenSlot(true);
#endif
}

void ASCAnchorRoomController::OpenSlot(bool bAllowCreate)
{
	if (!Session || !IsValid(Anchor) || Session->IsRestInProgress())
	{
		ClientMessage(TEXT("Anchor Room unavailable"));
		return;
	}
	// Load into a separate facade: a rejected snapshot must not replace the active save target.
	const auto Store = MakeShared<FSCSaveSlotStore>(
		FPaths::ProjectSavedDir() / TEXT("Developer/AnchorRoom"), MakeShared<FSCNativeFileBackend>());
	const auto Loaded = MakeShared<FSCWorldPersistence>(Store);
	FSCPersistenceResult Result = Loaded->LoadSlot(AnchorRoomSaveSlot);
	if (bAllowCreate && !Result.bIsSuccess && Result.Error == ESCPersistenceError::NotFound)
	{
		FSCPersistentSnapshot Initial;
		Initial.World.WorldId = RoomId;
		Result = Loaded->StartNewSlot(AnchorRoomSaveSlot, Initial, TEXT("Anchor Room initial state"));
	}
	if (!Result.bIsSuccess)
	{
		ClientMessage(Result.Message);
		return;
	}
	const auto& WorldState = Loaded->GetCommittedSnapshot().World;
	FSCWorldClock LoadedClock;
	FSCMonsterCooldownSet Cooldowns;
	if (WorldState.WorldId != RoomId || WorldState.TotalMinutes < LoadedClock.GetTotalMinutes() ||
		!LoadedClock.AdvanceMinutes(WorldState.TotalMinutes - LoadedClock.GetTotalMinutes()))
	{
		ClientMessage(TEXT("Unsupported fixture world or clock"));
		return;
	}
	for (const auto& Row : WorldState.MonsterCooldowns)
	{
		if (!Cooldowns.SetCooldownSeconds(Row.RoomId, Row.InstanceId, Row.RemainingSeconds))
		{
			ClientMessage(TEXT("Invalid saved cooldown"));
			return;
		}
	}
	if (!Session->ConfigureAnchorRest(MakeShared<FSCNativeAnchorRestSaveAdapter>(Loaded)) ||
		!Session->InitializeSession(LoadedClock, Cooldowns))
	{
		ClientMessage(TEXT("Rest session unavailable"));
		return;
	}
	Persistence = Loaded;
	if (!Clock)
	{
		Clock = CreateWidget<USCWorldClockView>(this, USCWorldClockView::StaticClass());
		if (Clock)
		{
			Clock->AddToPlayerScreen();
			Clock->SetPositionInViewport(FVector2D(24, 24));
		}
		else
		{
			ClientMessage(TEXT("Clock widget unavailable"));
		}
	}
	RefreshClock();
	ClientMessage(Result.bUsedLastGood ? TEXT("Loaded fallback commit") : TEXT("Developer slot ready"));
	AnchorProximity();
}

bool ASCAnchorRoomController::IsNear() const
{
	return IsValid(Anchor) && GetPawn() &&
		   FVector::DistSquared(GetPawn()->GetActorLocation(), Anchor->GetActorLocation()) <= Range * Range;
}

void ASCAnchorRoomController::AnchorProximity()
{
	if (!Persistence)
	{
		ClientMessage(TEXT("No fixture slot"));
		return;
	}
	ClientMessage(
		FString::Printf(
			TEXT("Anchor: %s, %s"),
				IsNear()
				? TEXT("in range")
					  : TEXT("out of range"),
							Persistence->GetCommittedSnapshot().World.ActivatedAnchorIds.Contains(AnchorId)
							? TEXT("active")
					  : TEXT("inactive")));
}

void ASCAnchorRoomController::AnchorActivate()
{
	if (!Persistence || !IsNear())
	{
		ClientMessage(TEXT("Activation needs a loaded slot and a nearby anchor"));
		return;
	}
	auto Candidate = Persistence->CreateCandidate();
	if (!Candidate.IsSet())
	{
		ClientMessage(TEXT("No save candidate"));
		return;
	}
	if (Candidate->World.ActivatedAnchorIds.Contains(AnchorId))
	{
		ClientMessage(TEXT("Already active"));
		return;
	}
	Candidate->World.ActivatedAnchorIds.Add(AnchorId);
	const auto Result = Persistence->CommitCandidate(*Candidate, TEXT("Activate fixture anchor"));
	if (Result.bIsSuccess)
	{
		AnchorProximity();
	}
	else
	{
		ClientMessage(Result.Message);
	}
}

void ASCAnchorRoomController::AnchorReload()
{
	OpenSlot(false);
}
void ASCAnchorRoomController::AnchorDawn()
{
	Rest(ESCAnchorRestTarget::Dawn);
}
void ASCAnchorRoomController::AnchorDusk()
{
	Rest(ESCAnchorRestTarget::Dusk);
}

void ASCAnchorRoomController::Rest(ESCAnchorRestTarget Target)
{
	if (!Persistence || !Session || !IsValid(Anchor))
	{
		ClientMessage(TEXT("Rest unavailable"));
		return;
	}
	FSCAnchorRestInteractionContext Context;
	Context.CurrentRoomId = RoomId;
	Context.CurrentInteractableId = AnchorId;
	Context.bIsInRange = IsNear();
	FSCAnchorRestRequest Request;
	Request.AnchorRoomId = RoomId;
	Request.AnchorId = AnchorId;
	Request.Target = Target;
	Request.bIsAnchorActivated = Persistence->GetCommittedSnapshot().World.ActivatedAnchorIds.Contains(AnchorId);
	const auto Result = Session->RequestAnchorRest(Request, Context);
	if (!Result.bSucceeded)
	{
		ClientMessage(
			FString::Printf(TEXT("Rest rejected (%d): %s"), static_cast<int32>(Result.Error), *Result.FailureDetail));
		return;
	}
	RefreshClock();
	ClientMessage(TEXT("Rest committed"));
}

void ASCAnchorRoomController::RefreshClock()
{
	if (Clock && Clock->GetWorldClockViewModel())
	{
		Clock->GetWorldClockViewModel()->SetCommittedMinutes(Session->GetWorldClock().GetTotalMinutes());
	}
}

void ASCAnchorRoomController::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Clock)
	{
		Clock->RemoveFromParent();
	}
	if (IsValid(Anchor))
	{
		Anchor->Destroy();
	}
	Persistence.Reset();
	Super::EndPlay(Reason);
}
