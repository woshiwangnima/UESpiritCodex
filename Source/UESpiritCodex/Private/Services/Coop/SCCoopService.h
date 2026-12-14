#pragma once

#include "Enums/Coop/SCCoopServiceEnums.h"

#include "CoreMinimal.h"

struct FSCCoopResult
{
	ESCCoopErrorCode ErrorCode = ESCCoopErrorCode::None;
	FString RequestId;
	FString EncounterId;
	uint64 RosterRevision = 0;
	int64 CommandSequence = 0;
	bool bIsDuplicate = false;

	bool IsSuccess() const
	{
		return ErrorCode == ESCCoopErrorCode::None;
	}
};

struct FSCCoopActorControl
{
	FString ActorId;
	FString OwnerPlayerId;
};

struct FSCCoopEncounterRequest
{
	FString RequestId;
	FString PartyId;
	FString RequesterPlayerId;
	FString LeaderPlayerId;
	FString MonsterInstanceId;
	FString EncounterId;
	TArray<FString> PartyMemberIds;
	uint64 RosterRevision = 0;
	double RemainingSeconds = 0.0;
	ESCCoopRequestState State = ESCCoopRequestState::Pending;
};

struct FSCCoopEncounter
{
	FString EncounterId;
	FString RequestId;
	FString PartyId;
	FString MonsterInstanceId;
	uint64 RosterRevision = 0;
	TArray<FSCCoopActorControl> Actors;
	FString CurrentActorId;
	bool bIsSettled = false;
};

struct FSCCoopReward
{
	int64 Experience = 0;
	int64 Gold = 0;
};

struct FSCCoopSettlement
{
	FString EncounterId;
	ESCCoopBattleResult Result = ESCCoopBattleResult::Victory;
	FSCCoopReward Reward;
};

/**
 * In-memory authority model for one host world. This is not an RPC endpoint.
 *
 * A network adapter may forward only the intent methods that take a requesting
 * player ID, after binding that ID to the remote connection. Authority-prefixed
 * methods are local host/combat adapter entry points and must never be exposed
 * as client RPCs. All returned snapshots are copies; callers cannot mutate the
 * authoritative state through them.
 */
class FSCCoopService
{
  public:
	static constexpr int32 MaxWorldMembers = 4;
	static constexpr double DefaultRequestTimeoutSeconds = 30.0;

	FSCCoopService(
		FString InWorldId, FString InHostPlayerId, double InRequestTimeoutSeconds = DefaultRequestTimeoutSeconds);

	// Client intents, executed only by the host authority.
	FSCCoopResult JoinWorld(const FString& PlayerId);
	FSCCoopResult LeaveWorld(const FString& PlayerId);
	FSCCoopResult CreateParty(const FString& PlayerId);
	FSCCoopResult JoinParty(const FString& PlayerId);
	FSCCoopResult LeaveParty(const FString& PlayerId);
	FSCCoopResult DisbandParty(const FString& PlayerId);
	FSCCoopResult TransferPartyLeadership(const FString& PlayerId, const FString& NewLeaderPlayerId);
	FSCCoopResult MovePartyMember(const FString& PlayerId, const FString& MemberPlayerId, int32 NewIndex);
	FSCCoopResult RequestEncounter(const FString& PlayerId, const FString& MonsterInstanceId);
	FSCCoopResult CancelEncounterRequest(const FString& PlayerId, const FString& RequestId);
	FSCCoopResult RejectEncounter(const FString& PlayerId, const FString& RequestId);
	FSCCoopResult ConfirmEncounter(const FString& PlayerId, const FString& RequestId);
	FSCCoopResult SubmitActorCommand(
		const FString& PlayerId, const FString& EncounterId, const FString& ActorId, const FString& CommandId);

	// Trusted host/world adapter entry points. Never forward these from clients.
	FSCCoopResult AuthoritySetActorOwnership(
		const FString& AuthorityPlayerId, const FString& TargetPlayerId, const TArray<FString>& ActorIds);
	FSCCoopResult AuthoritySetMonsterAvailability(
		const FString& AuthorityPlayerId, const FString& MonsterInstanceId, bool bIsAvailable);
	FSCCoopResult AuthorityAdvanceTime(const FString& AuthorityPlayerId, double DeltaSeconds);
	FSCCoopResult AuthoritySetCurrentActor(
		const FString& AuthorityPlayerId, const FString& EncounterId, const FString& ActorId);
	FSCCoopResult AuthoritySettleEncounter(
		const FString& AuthorityPlayerId,
		const FString& EncounterId,
		ESCCoopBattleResult BattleResult,
		const FSCCoopReward& Reward);

	// Read-only snapshots for adapters and tests.
	const FString& GetWorldId() const
	{
		return WorldId;
	}
	const FString& GetHostPlayerId() const
	{
		return HostPlayerId;
	}
	const FString& GetActiveEncounterId() const
	{
		return ActiveEncounterId;
	}
	const TArray<FString>& GetWorldMemberIds() const
	{
		return WorldMemberOrder;
	}
	FString GetPartyId() const;
	FString GetPartyLeaderId() const;
	uint64 GetPartyRosterRevision() const;
	TArray<FString> GetPartyMemberIds() const;
	TArray<FString> GetOwnedActorIds(const FString& PlayerId) const;
	bool IsWorldMember(const FString& PlayerId) const;
	bool IsPartyMember(const FString& PlayerId) const;
	bool TryGetPendingRequest(FSCCoopEncounterRequest& OutRequest) const;
	bool TryGetRequest(const FString& RequestId, FSCCoopEncounterRequest& OutRequest) const;
	bool TryGetEncounter(const FString& EncounterId, FSCCoopEncounter& OutEncounter) const;
	bool TryGetSettlement(const FString& EncounterId, FSCCoopSettlement& OutSettlement) const;
	int32 GetCreatedEncounterCount() const
	{
		return NextEncounterSerial - 1;
	}
	int32 GetAcceptedCommandCount(const FString& EncounterId) const;
	int32 GetSettlementCount() const
	{
		return Settlements.Num();
	}
	int64 GetHostWorldExperience() const
	{
		return HostWorldExperience;
	}
	int64 GetHostWorldGold() const
	{
		return HostWorldGold;
	}

  private:
	struct FSCCoopMemberState
	{
		TArray<FString> OwnedActorIds;
	};

	struct FSCCoopPartyState
	{
		bool bExists = false;
		FString PartyId;
		FString LeaderPlayerId;
		TArray<FString> MemberIds;
		uint64 RosterRevision = 0;
	};

	struct FSCCoopMonsterState
	{
		bool bIsAvailable = true;
	};

	struct FSCCoopAcceptedCommand
	{
		FString ActorId;
		int64 Sequence = 0;
	};

	struct FSCCoopEncounterRuntime
	{
		FSCCoopEncounter Snapshot;
		TMap<FString, FSCCoopAcceptedCommand> AcceptedCommands;
		int64 NextCommandSequence = 1;
	};

	static FSCCoopResult MakeSuccess();
	static FSCCoopResult MakeError(ESCCoopErrorCode ErrorCode);
	bool IsHost(const FString& PlayerId) const;
	FSCCoopPartyState* FindParty();
	const FSCCoopPartyState* FindParty() const;
	FSCCoopEncounterRequest* FindRequest(const FString& RequestId);
	const FSCCoopEncounterRequest* FindRequest(const FString& RequestId) const;
	FSCCoopEncounterRuntime* FindEncounter(const FString& EncounterId);
	const FSCCoopEncounterRuntime* FindEncounter(const FString& EncounterId) const;
	TArray<FSCCoopActorControl> CollectPartyActors() const;
	void TouchPartyRoster();
	void RemovePartyMemberInternal(const FString& PlayerId);
	void InvalidatePendingRequest(ESCCoopRequestState TerminalState = ESCCoopRequestState::Invalidated);
	static FString MakeCommandKey(const FString& PlayerId, const FString& CommandId);

	FString WorldId;
	FString HostPlayerId;
	double RequestTimeoutSeconds = DefaultRequestTimeoutSeconds;
	TArray<FString> WorldMemberOrder;
	TMap<FString, FSCCoopMemberState> WorldMembers;
	FSCCoopPartyState Party;
	TMap<FString, FSCCoopMonsterState> Monsters;
	TMap<FString, FSCCoopEncounterRequest> Requests;
	FString PendingRequestId;
	TMap<FString, FSCCoopEncounterRuntime> Encounters;
	FString ActiveEncounterId;
	TMap<FString, FSCCoopSettlement> Settlements;
	int32 NextPartySerial = 1;
	int32 NextRequestSerial = 1;
	int32 NextEncounterSerial = 1;
	int64 HostWorldExperience = 0;
	int64 HostWorldGold = 0;
};
