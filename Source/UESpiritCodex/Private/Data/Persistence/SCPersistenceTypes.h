#pragma once

#include "Enums/Persistence/SCPersistenceEnums.h"

#include "CoreMinimal.h"
#include "Misc/DateTime.h"
#include "Misc/Guid.h"

struct FSCMonsterCooldown
{
	FString RoomId;
	FString InstanceId;
	double RemainingSeconds = 0.0;
};

struct FSCPersistentWorldState
{
	FString WorldId;

	// Minutes since day 1 at 00:00. Day 1 at 08:00 is 480.
	int64 TotalMinutes = 480;

	// Fractional game minutes are durable; navigation pause is deliberately absent.
	double PartialMinutes = 0.0;

	TSet<FString> ActivatedAnchorIds;
	TArray<FSCMonsterCooldown> MonsterCooldowns;
};

struct FSCResourceChange
{
	FString ResourceId;
	int64 Before = 0;
	int64 Delta = 0;
	int64 After = 0;
};

struct FSCResourceDelta
{
	FString ResourceId;
	int64 Delta = 0;
};

struct FSCResourceTransactionRequest
{
	// Supplied by the use case and reused on retries; never generated per attempt.
	FGuid TransactionId;
	FString CommandId;
	FString OperatorId;
	FString Reason;
	TArray<FSCResourceDelta> Deltas;
};

struct FSCResourceReceipt
{
	FGuid TransactionId;
	FGuid CommitId;
	FGuid BaseCommitId;
	int64 BaseCommitSequence = 0;
	int64 CommitSequence = 0;
	FString CommandId;
	FString OperatorId;
	FString Reason;
	TArray<FSCResourceChange> Changes;
};

struct FSCResourceLedger
{
	TMap<FString, int64> Balances;
	TArray<FSCResourceReceipt> Receipts;
};

struct FSCAdventureSnapshot
{
	int32 Taps = 0, Credits = 0, HealthCells = 0, SpareCells = 0;
	FVector Location = FVector::ZeroVector;
	FString Checkpoint;
	TArray<FString> Abilities, Collected, Roster, RewardReceipts;
	bool bLookoutCleared = false;
};

struct FSCPersistentSnapshot
{
	FSCPersistentWorldState World;
	FSCResourceLedger Resources;
	TOptional<FSCAdventureSnapshot> Adventure;
};

struct FSCSaveSlotMetadata
{
	FString SlotId;
	FString WorldId;
	FGuid CommitId;
	FGuid PreviousCommitId;
	int64 CommitSequence = 0;
	int32 SchemaVersion = 0;
	FString Label;
	FDateTime UtcTimestamp;
	TMap<FString, int32> BlockVersions;
};

struct FSCPersistenceResult
{
	bool bIsSuccess = false;
	ESCPersistenceError Error = ESCPersistenceError::None;
	FString Message;
	FString SlotId;
	FGuid CommitId;
	int64 CommitSequence = 0;
	bool bUsedLastGood = false;
	bool bWasIdempotentReplay = false;
	FSCResourceReceipt Receipt;
	TOptional<FSCPersistentSnapshot> Snapshot;
	TOptional<FSCSaveSlotMetadata> Metadata;

	static FSCPersistenceResult Success();
	static FSCPersistenceResult Failure(ESCPersistenceError InError, const FString& InMessage);
};

namespace SCPersistence
{
	constexpr int32 SaveSchemaVersion = 2; // Block digests changed from SHA-256 to BLAKE3.
	constexpr int32 WorldBlockVersion = 1;
	constexpr int32 ResourceBlockVersion = 1;
	constexpr int64 MinutesPerDay = 1440;
	constexpr int64 MaxBlockBytes = 16 * 1024 * 1024;
	constexpr int64 MaxManifestBytes = 1024 * 1024;

	bool IsValidSlotId(const FString& SlotId);
	bool IsValidStableId(const FString& Id);
	bool IsValidCommandId(const FString& CommandId);
	bool TryAddInt64(int64 Left, int64 Right, int64& OutValue);
} // namespace SCPersistence
