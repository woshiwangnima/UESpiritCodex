#pragma once

#include "CoreMinimal.h"

enum class ESCCoopErrorCode : uint8
{
	None,
	InvalidArgument,
	NotWorldMember,
	WorldFull,
	HostCannotLeave,
	NotHost,
	PartyAlreadyExists,
	PartyNotFound,
	AlreadyPartyMember,
	NotPartyMember,
	PartyFull,
	NotPartyLeader,
	LeaderCannotRequest,
	MonsterNotFound,
	MonsterUnavailable,
	EmptyRoster,
	DuplicateActorOwnership,
	EncounterActive,
	RequestAlreadyPending,
	RequestNotFound,
	RequestNotPending,
	RequestInvalidated,
	NotRequestOwner,
	EncounterNotFound,
	EncounterNotActive,
	ActorNotFound,
	ActorNotControlled,
	NotCurrentActor,
	CommandIdConflict,
	InvalidReward,
	RewardOverflow,
	InvalidTransition
};

enum class ESCCoopRequestState : uint8
{
	Pending,
	Confirmed,
	Rejected,
	Cancelled,
	Expired,
	Invalidated
};

enum class ESCCoopBattleResult : uint8
{
	Victory,
	Retreat,
	Defeat
};
