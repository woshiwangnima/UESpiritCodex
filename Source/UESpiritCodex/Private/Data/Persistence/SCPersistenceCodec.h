#pragma once

#include "CoreMinimal.h"
#include "SCPersistenceTypes.h"

struct FSCBlockDescriptor
{
	FString BlockId;
	int32 Version = 0;
	int64 ByteCount = 0;
	FString Blake3;
};

struct FSCSaveManifest
{
	FString SlotId;
	FString WorldId;
	FGuid CommitId;
	FGuid PreviousCommitId;
	int64 CommitSequence = 0;
	FString Label;
	FDateTime UtcTimestamp;
	TArray<FSCBlockDescriptor> Blocks;
};

namespace SCPersistenceCodec
{
	ESCPersistenceError ValidateSnapshot(const FSCPersistentSnapshot& Snapshot, FString& OutError);

	ESCPersistenceError EncodeWorld(const FSCPersistentWorldState& World, TArray64<uint8>& OutBytes, FString& OutError);
	ESCPersistenceError DecodeWorld(const TArray64<uint8>& Bytes, FSCPersistentWorldState& OutWorld, FString& OutError);

	ESCPersistenceError EncodeResources(
		const FSCResourceLedger& Resources, TArray64<uint8>& OutBytes, FString& OutError);
	ESCPersistenceError DecodeResources(
		const TArray64<uint8>& Bytes, FSCResourceLedger& OutResources, FString& OutError);

	ESCPersistenceError EncodeAdventure(const FSCAdventureSnapshot& State, TArray64<uint8>& Bytes, FString& Error);
	ESCPersistenceError DecodeAdventure(
		const TArray64<uint8>& Bytes, TOptional<FSCAdventureSnapshot>& State, FString& Error);
	ESCPersistenceError EncodeManifest(const FSCSaveManifest& Manifest, TArray64<uint8>& OutBytes, FString& OutError);
	ESCPersistenceError DecodeManifest(const TArray64<uint8>& Bytes, FSCSaveManifest& OutManifest, FString& OutError);

	FString HashBytes(const TArray64<uint8>& Bytes);
} // namespace SCPersistenceCodec
