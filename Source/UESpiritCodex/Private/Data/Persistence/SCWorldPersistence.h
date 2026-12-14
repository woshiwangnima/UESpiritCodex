#pragma once

#include "CoreMinimal.h"
#include "SCSaveSlotStore.h"
#include "SCPersistenceTypes.h"
#include "Templates/SharedPointer.h"

// GameInstance/session-owned facade. No static mutable state and no UObject capture.
class FSCWorldPersistence
{
  public:
	explicit FSCWorldPersistence(TSharedRef<FSCSaveSlotStore> InStore);

	static TSharedRef<FSCWorldPersistence> CreateDefault();
	static bool EvaluateGmPermission(bool bDebugBuild, bool bHasHostAuthority);

	FSCPersistenceResult StartNewSlot(
		const FString& SlotId, const FSCPersistentSnapshot& InitialSnapshot, const FString& Label);
	FSCPersistenceResult LoadSlot(const FString& SlotId);

	bool HasActiveSlot() const
	{
		return bHasActiveSlot;
	}
	const FString& GetActiveSlotId() const
	{
		return ActiveSlotId;
	}
	const FSCPersistentSnapshot& GetCommittedSnapshot() const
	{
		return ActiveSnapshot;
	}
	const FSCSaveSlotMetadata& GetActiveMetadata() const
	{
		return ActiveMetadata;
	}
	TOptional<FSCPersistentSnapshot> CreateCandidate() const;

	FSCPersistenceResult SaveCommitted(const FString& Label);
	FSCPersistenceResult CommitCandidate(const FSCPersistentSnapshot& Candidate, const FString& Label);
	FSCPersistenceResult CommitCandidateWithId(
		const FSCPersistentSnapshot& Candidate, const FString& Label, const FGuid& CommitId);

	// Explicit rest works while navigation is paused. It never heals party/player resources.
	FSCPersistenceResult RestAtAnchor(const FString& AnchorId, int32 TargetHour, double RealSecondsPerGameMinute = 1.0);

	FSCPersistenceResult ApplyResourceTransaction(const FSCResourceTransactionRequest& Request);

	// The only durable GM command is gm.resource.adjust; all other command IDs are rejected.
	FSCPersistenceResult ExecuteNamedGmTransaction(
		const FSCResourceTransactionRequest& Request, bool bHasHostAuthority);

  private:
	FSCPersistenceResult ApplyResourceTransactionInternal(
		const FSCResourceTransactionRequest& Request, bool bAllowGmCommand);
	FSCPersistenceResult AcceptPublishedCandidate(
		const FSCPersistentSnapshot& Candidate, const FString& Label, const FGuid& NewCommitId);
	FSCPersistenceResult NoActiveSlot() const;

	TSharedRef<FSCSaveSlotStore> Store;
	bool bHasActiveSlot = false;
	FString ActiveSlotId;
	FSCPersistentSnapshot ActiveSnapshot;
	FSCSaveSlotMetadata ActiveMetadata;
};
