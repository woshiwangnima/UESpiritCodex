#include "SCCoopService.h"

DEFINE_LOG_CATEGORY_STATIC(LogSCCoop, Log, All);

FSCCoopService::FSCCoopService(FString InWorldId, FString InHostPlayerId, double InRequestTimeoutSeconds)
	: WorldId(MoveTemp(InWorldId))
	, HostPlayerId(MoveTemp(InHostPlayerId))
	, RequestTimeoutSeconds(FMath::IsFinite(InRequestTimeoutSeconds) && InRequestTimeoutSeconds > 0.0
		? InRequestTimeoutSeconds
		: DefaultRequestTimeoutSeconds)
{
	WorldMemberOrder.Add(HostPlayerId);
	WorldMembers.Add(HostPlayerId, FSCCoopMemberState{});
}

FSCCoopResult FSCCoopService::MakeSuccess()
{
	return FSCCoopResult{};
}

FSCCoopResult FSCCoopService::MakeError(ESCCoopErrorCode ErrorCode)
{
	FSCCoopResult Result;
	Result.ErrorCode = ErrorCode;
	return Result;
}

bool FSCCoopService::IsHost(const FString& PlayerId) const
{
	return !HostPlayerId.IsEmpty() && PlayerId == HostPlayerId;
}

FSCCoopService::FSCCoopPartyState* FSCCoopService::FindParty()
{
	return Party.bExists ? &Party : nullptr;
}

const FSCCoopService::FSCCoopPartyState* FSCCoopService::FindParty() const
{
	return Party.bExists ? &Party : nullptr;
}

FSCCoopEncounterRequest* FSCCoopService::FindRequest(const FString& RequestId)
{
	return Requests.Find(RequestId);
}

const FSCCoopEncounterRequest* FSCCoopService::FindRequest(const FString& RequestId) const
{
	return Requests.Find(RequestId);
}

FSCCoopService::FSCCoopEncounterRuntime* FSCCoopService::FindEncounter(const FString& EncounterId)
{
	return Encounters.Find(EncounterId);
}

const FSCCoopService::FSCCoopEncounterRuntime* FSCCoopService::FindEncounter(const FString& EncounterId) const
{
	return Encounters.Find(EncounterId);
}

bool FSCCoopService::IsWorldMember(const FString& PlayerId) const
{
	return !PlayerId.IsEmpty() && WorldMembers.Contains(PlayerId);
}

bool FSCCoopService::IsPartyMember(const FString& PlayerId) const
{
	return Party.bExists && Party.MemberIds.Contains(PlayerId);
}

FSCCoopResult FSCCoopService::JoinWorld(const FString& PlayerId)
{
	if (PlayerId.IsEmpty())
	{
		return MakeError(ESCCoopErrorCode::InvalidArgument);
	}
	if (IsWorldMember(PlayerId))
	{
		FSCCoopResult Result = MakeSuccess();
		Result.bIsDuplicate = true;
		return Result;
	}
	if (WorldMemberOrder.Num() >= MaxWorldMembers)
	{
		return MakeError(ESCCoopErrorCode::WorldFull);
	}

	WorldMemberOrder.Add(PlayerId);
	WorldMembers.Add(PlayerId, FSCCoopMemberState{});
	return MakeSuccess();
}

FSCCoopResult FSCCoopService::LeaveWorld(const FString& PlayerId)
{
	if (IsHost(PlayerId))
	{
		return MakeError(ESCCoopErrorCode::HostCannotLeave);
	}
	if (!IsWorldMember(PlayerId))
	{
		return MakeError(ESCCoopErrorCode::NotWorldMember);
	}

	if (IsPartyMember(PlayerId))
	{
		RemovePartyMemberInternal(PlayerId);
	}
	WorldMembers.Remove(PlayerId);
	WorldMemberOrder.RemoveSingle(PlayerId);
	return MakeSuccess();
}

FSCCoopResult FSCCoopService::CreateParty(const FString& PlayerId)
{
	if (!IsWorldMember(PlayerId))
	{
		return MakeError(ESCCoopErrorCode::NotWorldMember);
	}
	if (Party.bExists)
	{
		return MakeError(ESCCoopErrorCode::PartyAlreadyExists);
	}

	Party.bExists = true;
	Party.PartyId = FString::Printf(TEXT("coop.party.%s.%d"), *WorldId, NextPartySerial++);
	Party.LeaderPlayerId = PlayerId;
	Party.MemberIds = {PlayerId};
	Party.RosterRevision = 1;

	FSCCoopResult Result = MakeSuccess();
	Result.RosterRevision = Party.RosterRevision;
	return Result;
}

FSCCoopResult FSCCoopService::JoinParty(const FString& PlayerId)
{
	if (!IsWorldMember(PlayerId))
	{
		return MakeError(ESCCoopErrorCode::NotWorldMember);
	}
	if (!Party.bExists)
	{
		return MakeError(ESCCoopErrorCode::PartyNotFound);
	}
	if (Party.MemberIds.Contains(PlayerId))
	{
		FSCCoopResult Result = MakeSuccess();
		Result.RosterRevision = Party.RosterRevision;
		Result.bIsDuplicate = true;
		return Result;
	}
	if (Party.MemberIds.Num() >= MaxWorldMembers)
	{
		return MakeError(ESCCoopErrorCode::PartyFull);
	}

	Party.MemberIds.Add(PlayerId);
	TouchPartyRoster();
	FSCCoopResult Result = MakeSuccess();
	Result.RosterRevision = Party.RosterRevision;
	return Result;
}

FSCCoopResult FSCCoopService::LeaveParty(const FString& PlayerId)
{
	if (!IsWorldMember(PlayerId))
	{
		return MakeError(ESCCoopErrorCode::NotWorldMember);
	}
	if (!Party.bExists)
	{
		return MakeError(ESCCoopErrorCode::PartyNotFound);
	}
	if (!Party.MemberIds.Contains(PlayerId))
	{
		return MakeError(ESCCoopErrorCode::NotPartyMember);
	}

	RemovePartyMemberInternal(PlayerId);
	FSCCoopResult Result = MakeSuccess();
	Result.RosterRevision = Party.RosterRevision;
	return Result;
}

FSCCoopResult FSCCoopService::DisbandParty(const FString& PlayerId)
{
	if (!IsWorldMember(PlayerId))
	{
		return MakeError(ESCCoopErrorCode::NotWorldMember);
	}
	if (!Party.bExists)
	{
		return MakeError(ESCCoopErrorCode::PartyNotFound);
	}
	if (Party.LeaderPlayerId != PlayerId)
	{
		return MakeError(ESCCoopErrorCode::NotPartyLeader);
	}

	InvalidatePendingRequest();
	const uint64 LastRevision = Party.RosterRevision;
	Party = FSCCoopPartyState{};
	FSCCoopResult Result = MakeSuccess();
	Result.RosterRevision = LastRevision;
	return Result;
}

FSCCoopResult FSCCoopService::TransferPartyLeadership(
	const FString& PlayerId, const FString& NewLeaderPlayerId)
{
	if (!IsWorldMember(PlayerId))
	{
		return MakeError(ESCCoopErrorCode::NotWorldMember);
	}
	if (!Party.bExists)
	{
		return MakeError(ESCCoopErrorCode::PartyNotFound);
	}
	if (Party.LeaderPlayerId != PlayerId)
	{
		return MakeError(ESCCoopErrorCode::NotPartyLeader);
	}
	if (!Party.MemberIds.Contains(NewLeaderPlayerId))
	{
		return MakeError(ESCCoopErrorCode::NotPartyMember);
	}
	if (Party.LeaderPlayerId == NewLeaderPlayerId)
	{
		FSCCoopResult Result = MakeSuccess();
		Result.RosterRevision = Party.RosterRevision;
		Result.bIsDuplicate = true;
		return Result;
	}

	Party.LeaderPlayerId = NewLeaderPlayerId;
	TouchPartyRoster();
	FSCCoopResult Result = MakeSuccess();
	Result.RosterRevision = Party.RosterRevision;
	return Result;
}

FSCCoopResult FSCCoopService::MovePartyMember(
	const FString& PlayerId, const FString& MemberPlayerId, int32 NewIndex)
{
	if (!IsWorldMember(PlayerId))
	{
		return MakeError(ESCCoopErrorCode::NotWorldMember);
	}
	if (!Party.bExists)
	{
		return MakeError(ESCCoopErrorCode::PartyNotFound);
	}
	if (Party.LeaderPlayerId != PlayerId)
	{
		return MakeError(ESCCoopErrorCode::NotPartyLeader);
	}
	const int32 OldIndex = Party.MemberIds.IndexOfByKey(MemberPlayerId);
	if (OldIndex == INDEX_NONE)
	{
		return MakeError(ESCCoopErrorCode::NotPartyMember);
	}
	if (NewIndex < 0 || NewIndex >= Party.MemberIds.Num())
	{
		return MakeError(ESCCoopErrorCode::InvalidArgument);
	}
	if (OldIndex == NewIndex)
	{
		FSCCoopResult Result = MakeSuccess();
		Result.RosterRevision = Party.RosterRevision;
		Result.bIsDuplicate = true;
		return Result;
	}

	Party.MemberIds.RemoveAt(OldIndex);
	Party.MemberIds.Insert(MemberPlayerId, NewIndex);
	TouchPartyRoster();
	FSCCoopResult Result = MakeSuccess();
	Result.RosterRevision = Party.RosterRevision;
	return Result;
}

void FSCCoopService::RemovePartyMemberInternal(const FString& PlayerId)
{
	if (!Party.bExists)
	{
		return;
	}

	const bool bWasLeader = Party.LeaderPlayerId == PlayerId;
	Party.MemberIds.RemoveSingle(PlayerId);
	if (Party.MemberIds.IsEmpty())
	{
		InvalidatePendingRequest();
		Party = FSCCoopPartyState{};
		return;
	}

	if (bWasLeader)
	{
		// Join order determines the successor; host ownership plays no role.
		Party.LeaderPlayerId = Party.MemberIds[0];
	}
	TouchPartyRoster();
}

void FSCCoopService::TouchPartyRoster()
{
	if (!Party.bExists)
	{
		return;
	}
	++Party.RosterRevision;
	InvalidatePendingRequest();
}

FSCCoopResult FSCCoopService::AuthoritySetActorOwnership(
	const FString& AuthorityPlayerId, const FString& TargetPlayerId, const TArray<FString>& ActorIds)
{
	if (!IsHost(AuthorityPlayerId))
	{
		return MakeError(ESCCoopErrorCode::NotHost);
	}
	if (!IsWorldMember(TargetPlayerId))
	{
		return MakeError(ESCCoopErrorCode::NotWorldMember);
	}

	TSet<FString> UniqueActorIds;
	for (const FString& ActorId : ActorIds)
	{
		if (ActorId.IsEmpty())
		{
			return MakeError(ESCCoopErrorCode::InvalidArgument);
		}
		if (UniqueActorIds.Contains(ActorId))
		{
			return MakeError(ESCCoopErrorCode::DuplicateActorOwnership);
		}
		UniqueActorIds.Add(ActorId);

		for (const TPair<FString, FSCCoopMemberState>& Entry : WorldMembers)
		{
			if (Entry.Key != TargetPlayerId && Entry.Value.OwnedActorIds.Contains(ActorId))
			{
				return MakeError(ESCCoopErrorCode::DuplicateActorOwnership);
			}
		}
	}

	FSCCoopMemberState& TargetMember = WorldMembers[TargetPlayerId];
	if (TargetMember.OwnedActorIds == ActorIds)
	{
		FSCCoopResult Result = MakeSuccess();
		Result.bIsDuplicate = true;
		return Result;
	}

	TargetMember.OwnedActorIds = ActorIds;
	if (IsPartyMember(TargetPlayerId))
	{
		TouchPartyRoster();
	}
	FSCCoopResult Result = MakeSuccess();
	Result.RosterRevision = GetPartyRosterRevision();
	return Result;
}

TArray<FSCCoopActorControl> FSCCoopService::CollectPartyActors() const
{
	TArray<FSCCoopActorControl> Actors;
	if (!Party.bExists)
	{
		return Actors;
	}

	for (const FString& MemberId : Party.MemberIds)
	{
		const FSCCoopMemberState* Member = WorldMembers.Find(MemberId);
		if (Member == nullptr)
		{
			continue;
		}
		for (const FString& ActorId : Member->OwnedActorIds)
		{
			Actors.Add({ActorId, MemberId});
		}
	}
	return Actors;
}

FSCCoopResult FSCCoopService::AuthoritySetMonsterAvailability(
	const FString& AuthorityPlayerId, const FString& MonsterInstanceId, bool bIsAvailable)
{
	if (!IsHost(AuthorityPlayerId))
	{
		return MakeError(ESCCoopErrorCode::NotHost);
	}
	if (MonsterInstanceId.IsEmpty())
	{
		return MakeError(ESCCoopErrorCode::InvalidArgument);
	}

	if (!ActiveEncounterId.IsEmpty())
	{
		if (const FSCCoopEncounterRuntime* Runtime = FindEncounter(ActiveEncounterId))
		{
			if (Runtime->Snapshot.MonsterInstanceId == MonsterInstanceId && bIsAvailable)
			{
				return MakeError(ESCCoopErrorCode::InvalidTransition);
			}
		}
	}

	FSCCoopMonsterState& Monster = Monsters.FindOrAdd(MonsterInstanceId);
	Monster.bIsAvailable = bIsAvailable;
	if (!bIsAvailable && !PendingRequestId.IsEmpty())
	{
		if (const FSCCoopEncounterRequest* Request = FindRequest(PendingRequestId))
		{
			if (Request->MonsterInstanceId == MonsterInstanceId)
			{
				InvalidatePendingRequest();
			}
		}
	}
	return MakeSuccess();
}

FSCCoopResult FSCCoopService::RequestEncounter(const FString& PlayerId, const FString& MonsterInstanceId)
{
	if (!IsWorldMember(PlayerId))
	{
		return MakeError(ESCCoopErrorCode::NotWorldMember);
	}
	if (!Party.bExists)
	{
		return MakeError(ESCCoopErrorCode::PartyNotFound);
	}
	if (!Party.MemberIds.Contains(PlayerId))
	{
		return MakeError(ESCCoopErrorCode::NotPartyMember);
	}
	if (Party.LeaderPlayerId == PlayerId)
	{
		return MakeError(ESCCoopErrorCode::LeaderCannotRequest);
	}
	if (MonsterInstanceId.IsEmpty())
	{
		return MakeError(ESCCoopErrorCode::InvalidArgument);
	}
	if (!ActiveEncounterId.IsEmpty())
	{
		return MakeError(ESCCoopErrorCode::EncounterActive);
	}
	if (CollectPartyActors().IsEmpty())
	{
		return MakeError(ESCCoopErrorCode::EmptyRoster);
	}

	if (!PendingRequestId.IsEmpty())
	{
		if (const FSCCoopEncounterRequest* Pending = FindRequest(PendingRequestId))
		{
			if (Pending->State == ESCCoopRequestState::Pending
				&& Pending->PartyId == Party.PartyId
				&& Pending->MonsterInstanceId == MonsterInstanceId)
			{
				FSCCoopResult Result = MakeSuccess();
				Result.RequestId = Pending->RequestId;
				Result.RosterRevision = Pending->RosterRevision;
				Result.bIsDuplicate = true;
				return Result;
			}
		}
		return MakeError(ESCCoopErrorCode::RequestAlreadyPending);
	}

	const FSCCoopMonsterState* Monster = Monsters.Find(MonsterInstanceId);
	if (Monster == nullptr)
	{
		return MakeError(ESCCoopErrorCode::MonsterNotFound);
	}
	if (!Monster->bIsAvailable)
	{
		return MakeError(ESCCoopErrorCode::MonsterUnavailable);
	}

	FSCCoopEncounterRequest Request;
	Request.RequestId = FString::Printf(TEXT("coop.request.%s.%d"), *WorldId, NextRequestSerial++);
	Request.PartyId = Party.PartyId;
	Request.RequesterPlayerId = PlayerId;
	Request.LeaderPlayerId = Party.LeaderPlayerId;
	Request.MonsterInstanceId = MonsterInstanceId;
	Request.PartyMemberIds = Party.MemberIds;
	Request.RosterRevision = Party.RosterRevision;
	Request.RemainingSeconds = RequestTimeoutSeconds;
	Request.State = ESCCoopRequestState::Pending;
	PendingRequestId = Request.RequestId;
	Requests.Add(Request.RequestId, Request);

	FSCCoopResult Result = MakeSuccess();
	Result.RequestId = Request.RequestId;
	Result.RosterRevision = Request.RosterRevision;
	return Result;
}

FSCCoopResult FSCCoopService::CancelEncounterRequest(const FString& PlayerId, const FString& RequestId)
{
	if (!IsWorldMember(PlayerId))
	{
		return MakeError(ESCCoopErrorCode::NotWorldMember);
	}
	FSCCoopEncounterRequest* Request = FindRequest(RequestId);
	if (Request == nullptr)
	{
		return MakeError(ESCCoopErrorCode::RequestNotFound);
	}
	if (Request->RequesterPlayerId != PlayerId)
	{
		return MakeError(ESCCoopErrorCode::NotRequestOwner);
	}
	if (Request->State != ESCCoopRequestState::Pending)
	{
		return MakeError(Request->State == ESCCoopRequestState::Invalidated
			|| Request->State == ESCCoopRequestState::Expired
			? ESCCoopErrorCode::RequestInvalidated
			: ESCCoopErrorCode::RequestNotPending);
	}

	Request->State = ESCCoopRequestState::Cancelled;
	PendingRequestId.Reset();
	FSCCoopResult Result = MakeSuccess();
	Result.RequestId = RequestId;
	Result.RosterRevision = Request->RosterRevision;
	return Result;
}

FSCCoopResult FSCCoopService::RejectEncounter(const FString& PlayerId, const FString& RequestId)
{
	if (!IsWorldMember(PlayerId))
	{
		return MakeError(ESCCoopErrorCode::NotWorldMember);
	}
	FSCCoopEncounterRequest* Request = FindRequest(RequestId);
	if (Request == nullptr)
	{
		return MakeError(ESCCoopErrorCode::RequestNotFound);
	}
	if (!Party.bExists || Party.LeaderPlayerId != PlayerId)
	{
		return MakeError(ESCCoopErrorCode::NotPartyLeader);
	}
	if (Request->State != ESCCoopRequestState::Pending)
	{
		return MakeError(Request->State == ESCCoopRequestState::Invalidated
			|| Request->State == ESCCoopRequestState::Expired
			? ESCCoopErrorCode::RequestInvalidated
			: ESCCoopErrorCode::RequestNotPending);
	}

	Request->State = ESCCoopRequestState::Rejected;
	PendingRequestId.Reset();
	FSCCoopResult Result = MakeSuccess();
	Result.RequestId = RequestId;
	Result.RosterRevision = Request->RosterRevision;
	return Result;
}

FSCCoopResult FSCCoopService::ConfirmEncounter(const FString& PlayerId, const FString& RequestId)
{
	if (!IsWorldMember(PlayerId))
	{
		return MakeError(ESCCoopErrorCode::NotWorldMember);
	}
	FSCCoopEncounterRequest* Request = FindRequest(RequestId);
	if (Request == nullptr)
	{
		return MakeError(ESCCoopErrorCode::RequestNotFound);
	}

	if (Request->State == ESCCoopRequestState::Confirmed)
	{
		if (Request->LeaderPlayerId != PlayerId && Party.LeaderPlayerId != PlayerId)
		{
			return MakeError(ESCCoopErrorCode::NotPartyLeader);
		}
		FSCCoopResult Result = MakeSuccess();
		Result.RequestId = Request->RequestId;
		Result.EncounterId = Request->EncounterId;
		Result.RosterRevision = Request->RosterRevision;
		Result.bIsDuplicate = true;
		return Result;
	}

	if (!Party.bExists || Party.LeaderPlayerId != PlayerId)
	{
		return MakeError(ESCCoopErrorCode::NotPartyLeader);
	}
	if (Request->State != ESCCoopRequestState::Pending)
	{
		return MakeError(Request->State == ESCCoopRequestState::Invalidated
			|| Request->State == ESCCoopRequestState::Expired
			? ESCCoopErrorCode::RequestInvalidated
			: ESCCoopErrorCode::RequestNotPending);
	}

	const bool bRosterMatches = Request->PartyId == Party.PartyId
		&& Request->LeaderPlayerId == Party.LeaderPlayerId
		&& Request->RosterRevision == Party.RosterRevision
		&& Request->PartyMemberIds == Party.MemberIds
		&& Party.MemberIds.Contains(Request->RequesterPlayerId);
	if (!bRosterMatches)
	{
		InvalidatePendingRequest();
		return MakeError(ESCCoopErrorCode::RequestInvalidated);
	}
	if (!ActiveEncounterId.IsEmpty())
	{
		return MakeError(ESCCoopErrorCode::EncounterActive);
	}

	const FSCCoopMonsterState* Monster = Monsters.Find(Request->MonsterInstanceId);
	if (Monster == nullptr || !Monster->bIsAvailable)
	{
		InvalidatePendingRequest();
		return MakeError(ESCCoopErrorCode::RequestInvalidated);
	}
	TArray<FSCCoopActorControl> PartyActors = CollectPartyActors();
	if (PartyActors.IsEmpty())
	{
		InvalidatePendingRequest();
		return MakeError(ESCCoopErrorCode::EmptyRoster);
	}

	Request->EncounterId = FString::Printf(TEXT("coop.encounter.%s.%d"), *WorldId, NextEncounterSerial++);
	Request->State = ESCCoopRequestState::Confirmed;
	PendingRequestId.Reset();

	FSCCoopEncounterRuntime Runtime;
	Runtime.Snapshot.EncounterId = Request->EncounterId;
	Runtime.Snapshot.RequestId = Request->RequestId;
	Runtime.Snapshot.PartyId = Request->PartyId;
	Runtime.Snapshot.MonsterInstanceId = Request->MonsterInstanceId;
	Runtime.Snapshot.RosterRevision = Request->RosterRevision;
	Runtime.Snapshot.Actors = MoveTemp(PartyActors);
	ActiveEncounterId = Runtime.Snapshot.EncounterId;
	Encounters.Add(ActiveEncounterId, MoveTemp(Runtime));
	Monsters[Request->MonsterInstanceId].bIsAvailable = false;

	UE_LOG(LogSCCoop, Verbose, TEXT("Confirmed coop encounter %s for party %s at roster revision %llu"),
		*Request->EncounterId, *Request->PartyId, Request->RosterRevision);

	FSCCoopResult Result = MakeSuccess();
	Result.RequestId = Request->RequestId;
	Result.EncounterId = Request->EncounterId;
	Result.RosterRevision = Request->RosterRevision;
	return Result;
}

void FSCCoopService::InvalidatePendingRequest(ESCCoopRequestState TerminalState)
{
	if (PendingRequestId.IsEmpty())
	{
		return;
	}

	const FString InvalidatedId = PendingRequestId;
	PendingRequestId.Reset();
	if (FSCCoopEncounterRequest* Request = FindRequest(InvalidatedId))
	{
		if (Request->State == ESCCoopRequestState::Pending)
		{
			Request->State = TerminalState;
			UE_LOG(LogSCCoop, Verbose, TEXT("Invalidated coop encounter request %s"), *InvalidatedId);
		}
	}
}

FSCCoopResult FSCCoopService::AuthorityAdvanceTime(const FString& AuthorityPlayerId, double DeltaSeconds)
{
	if (!IsHost(AuthorityPlayerId))
	{
		return MakeError(ESCCoopErrorCode::NotHost);
	}
	if (!FMath::IsFinite(DeltaSeconds) || DeltaSeconds < 0.0)
	{
		return MakeError(ESCCoopErrorCode::InvalidArgument);
	}
	if (DeltaSeconds == 0.0 || PendingRequestId.IsEmpty())
	{
		FSCCoopResult Result = MakeSuccess();
		Result.bIsDuplicate = true;
		return Result;
	}

	if (FSCCoopEncounterRequest* Request = FindRequest(PendingRequestId))
	{
		Request->RemainingSeconds = FMath::Max(0.0, Request->RemainingSeconds - DeltaSeconds);
		if (Request->RemainingSeconds <= 0.0)
		{
			InvalidatePendingRequest(ESCCoopRequestState::Expired);
		}
	}
	return MakeSuccess();
}

FString FSCCoopService::MakeCommandKey(const FString& PlayerId, const FString& CommandId)
{
	return FString::Printf(TEXT("%d:%s%s"), PlayerId.Len(), *PlayerId, *CommandId);
}

FSCCoopResult FSCCoopService::SubmitActorCommand(const FString& PlayerId,
	const FString& EncounterId, const FString& ActorId, const FString& CommandId)
{
	if (PlayerId.IsEmpty() || EncounterId.IsEmpty() || ActorId.IsEmpty() || CommandId.IsEmpty())
	{
		return MakeError(ESCCoopErrorCode::InvalidArgument);
	}
	if (!IsWorldMember(PlayerId))
	{
		return MakeError(ESCCoopErrorCode::NotWorldMember);
	}

	FSCCoopEncounterRuntime* Runtime = FindEncounter(EncounterId);
	if (Runtime == nullptr)
	{
		return MakeError(ESCCoopErrorCode::EncounterNotFound);
	}
	if (ActiveEncounterId != EncounterId || Runtime->Snapshot.bIsSettled)
	{
		return MakeError(ESCCoopErrorCode::EncounterNotActive);
	}

	const FSCCoopActorControl* Actor = Runtime->Snapshot.Actors.FindByPredicate(
		[&ActorId](const FSCCoopActorControl& Candidate)
		{
			return Candidate.ActorId == ActorId;
		});
	if (Actor == nullptr)
	{
		return MakeError(ESCCoopErrorCode::ActorNotFound);
	}
	if (Actor->OwnerPlayerId != PlayerId)
	{
		return MakeError(ESCCoopErrorCode::ActorNotControlled);
	}

	const FString CommandKey = MakeCommandKey(PlayerId, CommandId);
	if (const FSCCoopAcceptedCommand* Accepted = Runtime->AcceptedCommands.Find(CommandKey))
	{
		if (Accepted->ActorId != ActorId)
		{
			return MakeError(ESCCoopErrorCode::CommandIdConflict);
		}
		FSCCoopResult Result = MakeSuccess();
		Result.RequestId = Runtime->Snapshot.RequestId;
		Result.EncounterId = EncounterId;
		Result.RosterRevision = Runtime->Snapshot.RosterRevision;
		Result.CommandSequence = Accepted->Sequence;
		Result.bIsDuplicate = true;
		return Result;
	}
	if (Runtime->Snapshot.CurrentActorId != ActorId)
	{
		return MakeError(ESCCoopErrorCode::NotCurrentActor);
	}

	FSCCoopAcceptedCommand Accepted;
	Accepted.ActorId = ActorId;
	Accepted.Sequence = Runtime->NextCommandSequence++;
	Runtime->AcceptedCommands.Add(CommandKey, Accepted);

	FSCCoopResult Result = MakeSuccess();
	Result.RequestId = Runtime->Snapshot.RequestId;
	Result.EncounterId = EncounterId;
	Result.RosterRevision = Runtime->Snapshot.RosterRevision;
	Result.CommandSequence = Accepted.Sequence;
	return Result;
}

FSCCoopResult FSCCoopService::AuthoritySetCurrentActor(
	const FString& AuthorityPlayerId, const FString& EncounterId, const FString& ActorId)
{
	if (!IsHost(AuthorityPlayerId))
	{
		return MakeError(ESCCoopErrorCode::NotHost);
	}
	FSCCoopEncounterRuntime* Runtime = FindEncounter(EncounterId);
	if (Runtime == nullptr)
	{
		return MakeError(ESCCoopErrorCode::EncounterNotFound);
	}
	if (ActiveEncounterId != EncounterId || Runtime->Snapshot.bIsSettled)
	{
		return MakeError(ESCCoopErrorCode::EncounterNotActive);
	}
	if (!ActorId.IsEmpty() && !Runtime->Snapshot.Actors.ContainsByPredicate(
		[&ActorId](const FSCCoopActorControl& Actor)
		{
			return Actor.ActorId == ActorId;
		}))
	{
		return MakeError(ESCCoopErrorCode::ActorNotFound);
	}
	if (Runtime->Snapshot.CurrentActorId == ActorId)
	{
		FSCCoopResult Result = MakeSuccess();
		Result.EncounterId = EncounterId;
		Result.bIsDuplicate = true;
		return Result;
	}

	Runtime->Snapshot.CurrentActorId = ActorId;
	FSCCoopResult Result = MakeSuccess();
	Result.EncounterId = EncounterId;
	Result.RosterRevision = Runtime->Snapshot.RosterRevision;
	return Result;
}

FSCCoopResult FSCCoopService::AuthoritySettleEncounter(const FString& AuthorityPlayerId,
	const FString& EncounterId, ESCCoopBattleResult BattleResult, const FSCCoopReward& Reward)
{
	if (!IsHost(AuthorityPlayerId))
	{
		return MakeError(ESCCoopErrorCode::NotHost);
	}
	if (const FSCCoopSettlement* Existing = Settlements.Find(EncounterId))
	{
		FSCCoopResult Result = MakeSuccess();
		Result.EncounterId = Existing->EncounterId;
		Result.bIsDuplicate = true;
		return Result;
	}

	FSCCoopEncounterRuntime* Runtime = FindEncounter(EncounterId);
	if (Runtime == nullptr)
	{
		return MakeError(ESCCoopErrorCode::EncounterNotFound);
	}
	if (ActiveEncounterId != EncounterId || Runtime->Snapshot.bIsSettled)
	{
		return MakeError(ESCCoopErrorCode::EncounterNotActive);
	}
	if (Reward.Experience < 0 || Reward.Gold < 0
		|| (BattleResult != ESCCoopBattleResult::Victory && (Reward.Experience != 0 || Reward.Gold != 0)))
	{
		return MakeError(ESCCoopErrorCode::InvalidReward);
	}
	if (Reward.Experience > MAX_int64 - HostWorldExperience || Reward.Gold > MAX_int64 - HostWorldGold)
	{
		return MakeError(ESCCoopErrorCode::RewardOverflow);
	}

	HostWorldExperience += Reward.Experience;
	HostWorldGold += Reward.Gold;
	Runtime->Snapshot.bIsSettled = true;
	ActiveEncounterId.Reset();
	if (FSCCoopMonsterState* Monster = Monsters.Find(Runtime->Snapshot.MonsterInstanceId))
	{
		Monster->bIsAvailable = BattleResult != ESCCoopBattleResult::Victory;
	}

	FSCCoopSettlement Settlement;
	Settlement.EncounterId = EncounterId;
	Settlement.Result = BattleResult;
	Settlement.Reward = Reward;
	Settlements.Add(EncounterId, Settlement);

	UE_LOG(LogSCCoop, Log, TEXT("Settled coop encounter %s into host world %s: exp=%lld gold=%lld"),
		*EncounterId, *WorldId, Reward.Experience, Reward.Gold);

	FSCCoopResult Result = MakeSuccess();
	Result.RequestId = Runtime->Snapshot.RequestId;
	Result.EncounterId = EncounterId;
	Result.RosterRevision = Runtime->Snapshot.RosterRevision;
	return Result;
}

FString FSCCoopService::GetPartyId() const
{
	return Party.bExists ? Party.PartyId : FString();
}

FString FSCCoopService::GetPartyLeaderId() const
{
	return Party.bExists ? Party.LeaderPlayerId : FString();
}

uint64 FSCCoopService::GetPartyRosterRevision() const
{
	return Party.bExists ? Party.RosterRevision : 0;
}

TArray<FString> FSCCoopService::GetPartyMemberIds() const
{
	return Party.bExists ? Party.MemberIds : TArray<FString>{};
}

TArray<FString> FSCCoopService::GetOwnedActorIds(const FString& PlayerId) const
{
	if (const FSCCoopMemberState* Member = WorldMembers.Find(PlayerId))
	{
		return Member->OwnedActorIds;
	}
	return {};
}

bool FSCCoopService::TryGetPendingRequest(FSCCoopEncounterRequest& OutRequest) const
{
	if (PendingRequestId.IsEmpty())
	{
		return false;
	}
	const FSCCoopEncounterRequest* Request = FindRequest(PendingRequestId);
	if (Request == nullptr || Request->State != ESCCoopRequestState::Pending)
	{
		return false;
	}
	OutRequest = *Request;
	return true;
}

bool FSCCoopService::TryGetRequest(const FString& RequestId, FSCCoopEncounterRequest& OutRequest) const
{
	if (const FSCCoopEncounterRequest* Request = FindRequest(RequestId))
	{
		OutRequest = *Request;
		return true;
	}
	return false;
}

bool FSCCoopService::TryGetEncounter(const FString& EncounterId, FSCCoopEncounter& OutEncounter) const
{
	if (const FSCCoopEncounterRuntime* Runtime = FindEncounter(EncounterId))
	{
		OutEncounter = Runtime->Snapshot;
		return true;
	}
	return false;
}

bool FSCCoopService::TryGetSettlement(const FString& EncounterId, FSCCoopSettlement& OutSettlement) const
{
	if (const FSCCoopSettlement* Settlement = Settlements.Find(EncounterId))
	{
		OutSettlement = *Settlement;
		return true;
	}
	return false;
}

int32 FSCCoopService::GetAcceptedCommandCount(const FString& EncounterId) const
{
	if (const FSCCoopEncounterRuntime* Runtime = FindEncounter(EncounterId))
	{
		return Runtime->AcceptedCommands.Num();
	}
	return 0;
}
