#pragma once

#include "CoreMinimal.h"
#include "HAL/CriticalSection.h"
#include "SCPersistenceCodec.h"
#include "SCPersistenceFileBackend.h"
#include "SCPersistenceTypes.h"
#include "Templates/SharedPointer.h"

// Synchronous single-writer repository. Commit data is immutable once its manifest is published.
class FSCSaveSlotStore
{
  public:
	FSCSaveSlotStore(FString InRootDirectory, TSharedRef<ISCPersistenceFileBackend> InBackend);

	static FString GetDefaultRootDirectory();
	bool IsValid(FString& OutError) const;

	FSCPersistenceResult ReadCommitted(const FString& SlotId);
	FSCPersistenceResult ReadMetadata(const FString& SlotId);
	bool ListSlots(TArray<FSCSaveSlotMetadata>& OutMetadata, FString& OutError);

	// ExpectedBaseCommitId is invalid for the first commit. NewCommitId must be stable for this attempt.
	FSCPersistenceResult PublishSnapshot(
		const FString& SlotId,
		const FSCPersistentSnapshot& Snapshot,
		const FString& Label,
		const FGuid& ExpectedBaseCommitId,
		const FGuid& NewCommitId);

  private:
	struct FManifestEntry
	{
		int32 Bank = 0;
		FSCSaveManifest Manifest;
	};

	FString SlotDirectory(const FString& SlotId) const;
	FString ManifestPath(const FString& SlotId, int32 Bank) const;
	FString CommitDirectory(const FString& SlotId, const FGuid& CommitId) const;
	FString BlockPath(const FString& SlotId, const FGuid& CommitId, const FString& BlockId) const;

	ESCPersistenceError ValidateManifest(
		const FSCSaveManifest& Manifest, const FString& SlotId, int32 Bank, FString& OutError) const;
	ESCPersistenceError FindManifests(
		const FString& SlotId, TArray<FManifestEntry>& OutEntries, FString& OutError) const;
	FSCPersistenceResult ReadMetadataUnlocked(const FString& SlotId);
	FSCPersistenceResult ReadCommit(const FManifestEntry& Entry, bool bUsedLastGood) const;
	FSCPersistenceResult MakeCommitFailure(
		const FString& SlotId, ESCPersistenceError Error, const FString& Message) const;
	FSCSaveSlotMetadata ToMetadata(const FSCSaveManifest& Manifest) const;
	void CleanupUnreferencedCommits(const FString& SlotId, const FSCSaveManifest& PublishedManifest);

	FString RootDirectory;
	FString RootError;
	TSharedRef<ISCPersistenceFileBackend> Backend;
	mutable FCriticalSection Mutex;
};
