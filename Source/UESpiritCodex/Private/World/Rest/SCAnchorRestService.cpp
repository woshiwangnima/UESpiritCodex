#include "World/Rest/SCAnchorRestService.h"

namespace
{
	int32 TargetHour(ESCAnchorRestTarget Target)
	{
		switch (Target)
		{
		case ESCAnchorRestTarget::Dawn:
			return 5;
		case ESCAnchorRestTarget::Dusk:
			return 17;
		default:
			return -1;
		}
	}

	ESCAnchorRestError ValidateRequest(
		const FSCAnchorRestRequest& Request,
		const FSCAnchorRestInteractionContext& Context)
	{
		if (Request.AnchorId.IsEmpty() || Request.AnchorRoomId.IsEmpty())
		{
			return ESCAnchorRestError::InvalidAnchor;
		}
		if (Request.AnchorRoomId != Context.CurrentRoomId || Request.AnchorId != Context.CurrentInteractableId)
		{
			return ESCAnchorRestError::AnchorNotCurrent;
		}
		if (!Context.bIsInRange)
		{
			return ESCAnchorRestError::AnchorOutOfRange;
		}

		// Keep InteractionRules._disabled_reason precedence for anchor interactions.
		if (Context.bIsInBattle)
		{
			return ESCAnchorRestError::InBattle;
		}
		if (Context.bIsInCutscene)
		{
			return ESCAnchorRestError::InCutscene;
		}
		if (Context.bIsInSpecialRoom)
		{
			return ESCAnchorRestError::InSpecialRoom;
		}
		if (Context.bIsMonsterAlerted)
		{
			return ESCAnchorRestError::MonsterAlerted;
		}
		if (!Request.bIsAnchorActivated)
		{
			return ESCAnchorRestError::AnchorNotActivated;
		}
		if (TargetHour(Request.Target) < 0)
		{
			return ESCAnchorRestError::InvalidTarget;
		}
		return ESCAnchorRestError::None;
	}
}

bool FSCAnchorRestService::Configure(
	TSharedRef<ISCAnchorRestSaveAdapter> InSaveAdapter,
	double InRealSecondsPerGameMinute)
{
	if (bCommitInProgress || !FMath::IsFinite(InRealSecondsPerGameMinute) || InRealSecondsPerGameMinute <= 0.0)
	{
		return false;
	}

	SaveAdapter = InSaveAdapter;
	RealSecondsPerGameMinute = InRealSecondsPerGameMinute;
	return true;
}

void FSCAnchorRestService::ClearSaveAdapter()
{
	if (!bCommitInProgress)
	{
		SaveAdapter.Reset();
	}
}

FSCAnchorRestResult FSCAnchorRestService::TryRest(
	FSCWorldClock& WorldClock,
	FSCMonsterCooldownSet& MonsterCooldowns,
	const FSCAnchorRestRequest& Request,
	const FSCAnchorRestInteractionContext& Context)
{
	if (bCommitInProgress)
	{
		return FSCAnchorRestResult::Failure(
			ESCAnchorRestError::ReentrantRequest,
			TEXT("An anchor-rest commit is already active on this call stack."));
	}

	const ESCAnchorRestError ValidationError = ValidateRequest(Request, Context);
	if (ValidationError != ESCAnchorRestError::None)
	{
		return FSCAnchorRestResult::Failure(ValidationError);
	}
	if (!SaveAdapter.IsValid())
	{
		return FSCAnchorRestResult::Failure(ESCAnchorRestError::SaveAdapterUnavailable);
	}

	const int32 Minutes = WorldClock.MinutesUntilRest(TargetHour(Request.Target));
	if (Minutes <= 0)
	{
		return FSCAnchorRestResult::Failure(ESCAnchorRestError::InvalidTarget);
	}

	FSCAnchorRestCandidate Candidate;
	Candidate.CommitId = FGuid::NewGuid();
	Candidate.AnchorId = Request.AnchorId;
	Candidate.AnchorRoomId = Request.AnchorRoomId;
	Candidate.Target = Request.Target;
	Candidate.TargetMinuteOfDay = TargetHour(Request.Target) * 60;
	Candidate.MinutesAdvanced = Minutes;
	Candidate.PreviousTotalMinutes = WorldClock.GetTotalMinutes();
	Candidate.WorldClock = WorldClock;
	Candidate.MonsterCooldowns = MonsterCooldowns;
	Candidate.RealSecondsPerGameMinute = RealSecondsPerGameMinute;

	if (!Candidate.WorldClock.AdvanceMinutes(Minutes))
	{
		return FSCAnchorRestResult::Failure(ESCAnchorRestError::ClockOverflow, FString(), Candidate);
	}
	if (!Candidate.MonsterCooldowns.ElapseRest(Minutes, RealSecondsPerGameMinute, &Candidate.ExpiredMonsterKeys))
	{
		return FSCAnchorRestResult::Failure(ESCAnchorRestError::InvalidCooldown, FString(), Candidate);
	}

	{
		// The guard covers adapter callbacks, runtime publication and committed observers, including every failure exit.
		TGuardValue<bool> CommitGuard(bCommitInProgress, true);
		const FSCAnchorRestSaveResult SaveResult = SaveAdapter->CommitAnchorRestCandidate(Candidate);
		if (!SaveResult.bCommitted)
		{
			return FSCAnchorRestResult::Failure(
				ESCAnchorRestError::SaveCommitFailed,
				SaveResult.FailureDetail,
				Candidate);
		}

		WorldClock = Candidate.WorldClock;
		MonsterCooldowns = Candidate.MonsterCooldowns;
		CommittedDelegate.Broadcast(Candidate);
		return FSCAnchorRestResult::Success(Candidate);
	}
}
