#pragma once

#include "Enums/Rest/SCAnchorRestEnums.h"

#include "CoreMinimal.h"
#include "Domain/WorldTime/SCWorldClock.h"
#include "World/Rest/SCMonsterCooldownSet.h"

struct FSCAnchorRestRequest
{
	FString AnchorId;
	FString AnchorRoomId;
	ESCAnchorRestTarget Target = ESCAnchorRestTarget::Invalid;
	bool bIsAnchorActivated = false;
};

// Captured again by the authoritative host for every command; opening a menu is not proof of eligibility.
struct FSCAnchorRestInteractionContext
{
	FString CurrentRoomId;
	FString CurrentInteractableId;
	bool bIsInRange = false;
	bool bIsInBattle = false;
	bool bIsInCutscene = false;
	bool bIsInSpecialRoom = false;
	bool bIsMonsterAlerted = false;
};

// A complete native-save delta for this use case. The adapter publishes both values or neither.
struct FSCAnchorRestCandidate
{
	static constexpr uint32 CurrentSchemaVersion = 1;

	uint32 SchemaVersion = CurrentSchemaVersion;
	FGuid CommitId;
	FString AnchorId;
	FString AnchorRoomId;
	ESCAnchorRestTarget Target = ESCAnchorRestTarget::Invalid;
	int32 TargetMinuteOfDay = 0;
	int32 MinutesAdvanced = 0;
	int64 PreviousTotalMinutes = 0;
	FSCWorldClock WorldClock;
	FSCMonsterCooldownSet MonsterCooldowns;
	TArray<FString> ExpiredMonsterKeys;
	double RealSecondsPerGameMinute = 1.0;
};

struct FSCAnchorRestResult
{
	bool bSucceeded = false;
	ESCAnchorRestError Error = ESCAnchorRestError::None;
	FString FailureDetail;
	TOptional<FSCAnchorRestCandidate> Candidate;

	static FSCAnchorRestResult Failure(
		ESCAnchorRestError InError,
		FString InDetail = FString(),
		TOptional<FSCAnchorRestCandidate> InCandidate = NullOpt)
	{
		FSCAnchorRestResult Result;
		Result.Error = InError;
		Result.FailureDetail = MoveTemp(InDetail);
		Result.Candidate = MoveTemp(InCandidate);
		return Result;
	}

	static FSCAnchorRestResult Success(const FSCAnchorRestCandidate& InCandidate)
	{
		FSCAnchorRestResult Result;
		Result.bSucceeded = true;
		Result.Candidate = InCandidate;
		return Result;
	}
};

DECLARE_MULTICAST_DELEGATE_OneParam(FSCAnchorRestCommitted, const FSCAnchorRestCandidate&);
