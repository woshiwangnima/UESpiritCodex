#include "SCWorldPersistence.h"

#include "Math/UnrealMathUtility.h"

namespace
{
	const TCHAR* GmResourceAdjustCommand = TEXT("gm.resource.adjust");
	constexpr int32 MaxReasonLength = 1024;

	bool ReceiptMatchesRequest(
		const FSCResourceReceipt& Receipt,
		const FSCResourceTransactionRequest& Request,
		const TArray<FSCResourceDelta>& SortedDeltas)
	{
		if (Receipt.CommandId != Request.CommandId || Receipt.OperatorId != Request.OperatorId ||
			Receipt.Reason != Request.Reason || Receipt.Changes.Num() != SortedDeltas.Num())
		{
			return false;
		}
		for (int32 Index = 0; Index < SortedDeltas.Num(); ++Index)
		{
			if (Receipt.Changes[Index].ResourceId != SortedDeltas[Index].ResourceId ||
				Receipt.Changes[Index].Delta != SortedDeltas[Index].Delta)
			{
				return false;
			}
		}
		return true;
	}
} // namespace

FSCWorldPersistence::FSCWorldPersistence(TSharedRef<FSCSaveSlotStore> InStore) : Store(MoveTemp(InStore))
{
}

TSharedRef<FSCWorldPersistence> FSCWorldPersistence::CreateDefault()
{
	TSharedRef<ISCPersistenceFileBackend> Backend = MakeShared<FSCNativeFileBackend>();
	TSharedRef<FSCSaveSlotStore> Store =
		MakeShared<FSCSaveSlotStore>(FSCSaveSlotStore::GetDefaultRootDirectory(), Backend);
	return MakeShared<FSCWorldPersistence>(Store);
}

bool FSCWorldPersistence::EvaluateGmPermission(const bool bDebugBuild, const bool bHasHostAuthority)
{
	return bDebugBuild && bHasHostAuthority;
}

FSCPersistenceResult FSCWorldPersistence::NoActiveSlot() const
{
	return FSCPersistenceResult::Failure(
		ESCPersistenceError::NotFound, TEXT("No active slot; load or create a slot first"));
}

FSCPersistenceResult FSCWorldPersistence::StartNewSlot(
	const FString& SlotId, const FSCPersistentSnapshot& InitialSnapshot, const FString& Label)
{
	const FGuid CommitId = FGuid::NewGuid();
	FSCPersistenceResult Result = Store->PublishSnapshot(SlotId, InitialSnapshot, Label, FGuid(), CommitId);
	if (Result.bIsSuccess)
	{
		bHasActiveSlot = true;
		ActiveSlotId = SlotId;
		ActiveSnapshot = InitialSnapshot;
		ActiveMetadata = Result.Metadata.GetValue();
	}
	return Result;
}

FSCPersistenceResult FSCWorldPersistence::LoadSlot(const FString& SlotId)
{
	FSCPersistenceResult Result = Store->ReadCommitted(SlotId);
	if (Result.bIsSuccess)
	{
		// Swap only after every referenced block has passed decoding and integrity checks.
		bHasActiveSlot = true;
		ActiveSlotId = SlotId;
		ActiveSnapshot = MoveTemp(Result.Snapshot.GetValue());
		ActiveMetadata = Result.Metadata.GetValue();
	}
	return Result;
}

TOptional<FSCPersistentSnapshot> FSCWorldPersistence::CreateCandidate() const
{
	return bHasActiveSlot ? TOptional<FSCPersistentSnapshot>(ActiveSnapshot) : TOptional<FSCPersistentSnapshot>();
}

FSCPersistenceResult FSCWorldPersistence::SaveCommitted(const FString& Label)
{
	if (!bHasActiveSlot)
	{
		return NoActiveSlot();
	}
	return CommitCandidate(ActiveSnapshot, Label);
}

FSCPersistenceResult FSCWorldPersistence::AcceptPublishedCandidate(
	const FSCPersistentSnapshot& Candidate, const FString& Label, const FGuid& NewCommitId)
{
	FSCPersistenceResult Result =
		Store->PublishSnapshot(ActiveSlotId, Candidate, Label, ActiveMetadata.CommitId, NewCommitId);
	if (Result.bIsSuccess)
	{
		ActiveSnapshot = Candidate;
		ActiveMetadata = Result.Metadata.GetValue();
	}
	return Result;
}

FSCPersistenceResult FSCWorldPersistence::CommitCandidate(const FSCPersistentSnapshot& Candidate, const FString& Label)
{
	return CommitCandidateWithId(Candidate, Label, FGuid::NewGuid());
}

FSCPersistenceResult FSCWorldPersistence::CommitCandidateWithId(
	const FSCPersistentSnapshot& Candidate, const FString& Label, const FGuid& CommitId)
{
	if (!bHasActiveSlot)
	{
		return NoActiveSlot();
	}
	if (Candidate.World.WorldId != ActiveSnapshot.World.WorldId)
	{
		return FSCPersistenceResult::Failure(
			ESCPersistenceError::InvalidArgument,
			TEXT("A candidate cannot change the stable WorldId of its active slot"));
	}
	return AcceptPublishedCandidate(Candidate, Label, CommitId);
}

FSCPersistenceResult FSCWorldPersistence::RestAtAnchor(
	const FString& AnchorId, const int32 TargetHour, const double RealSecondsPerGameMinute)
{
	if (!bHasActiveSlot)
	{
		return NoActiveSlot();
	}
	if (!ActiveSnapshot.World.ActivatedAnchorIds.Contains(AnchorId))
	{
		return FSCPersistenceResult::Failure(
			ESCPersistenceError::PermissionDenied, TEXT("Rest requires an activated anchor"));
	}
	if (TargetHour != 5 && TargetHour != 17)
	{
		return FSCPersistenceResult::Failure(
			ESCPersistenceError::InvalidArgument, TEXT("Rest target must be 05:00 or 17:00"));
	}
	if (!FMath::IsFinite(RealSecondsPerGameMinute) || RealSecondsPerGameMinute <= 0.0)
	{
		return FSCPersistenceResult::Failure(
			ESCPersistenceError::InvalidArgument, TEXT("RealSecondsPerGameMinute must be finite and positive"));
	}

	const int64 CurrentMinute = ActiveSnapshot.World.TotalMinutes % SCPersistence::MinutesPerDay;
	const int64 TargetMinute = TargetHour * 60;
	int64 DeltaMinutes = TargetMinute - CurrentMinute;
	if (DeltaMinutes <= 0)
	{
		DeltaMinutes += SCPersistence::MinutesPerDay;
	}

	FSCPersistentSnapshot Candidate = ActiveSnapshot;
	if (!SCPersistence::TryAddInt64(Candidate.World.TotalMinutes, DeltaMinutes, Candidate.World.TotalMinutes))
	{
		return FSCPersistenceResult::Failure(ESCPersistenceError::InvalidArgument, TEXT("World minute overflow"));
	}
	const double ElapsedSeconds = static_cast<double>(DeltaMinutes) * RealSecondsPerGameMinute;
	if (!FMath::IsFinite(ElapsedSeconds))
	{
		return FSCPersistenceResult::Failure(
			ESCPersistenceError::InvalidArgument, TEXT("Monster cooldown elapsed seconds overflow"));
	}

	TArray<FSCMonsterCooldown> RemainingCooldowns;
	RemainingCooldowns.Reserve(Candidate.World.MonsterCooldowns.Num());
	for (FSCMonsterCooldown Cooldown : Candidate.World.MonsterCooldowns)
	{
		Cooldown.RemainingSeconds -= ElapsedSeconds;
		if (Cooldown.RemainingSeconds > 0.0)
		{
			RemainingCooldowns.Add(MoveTemp(Cooldown));
		}
	}
	Candidate.World.MonsterCooldowns = MoveTemp(RemainingCooldowns);

	// PartialMinutes intentionally survives explicit whole-minute advancement, matching the source state.
	return AcceptPublishedCandidate(Candidate, TEXT("Anchor rest"), FGuid::NewGuid());
}

FSCPersistenceResult FSCWorldPersistence::ApplyResourceTransaction(const FSCResourceTransactionRequest& Request)
{
	return ApplyResourceTransactionInternal(Request, false);
}

FSCPersistenceResult FSCWorldPersistence::ApplyResourceTransactionInternal(
	const FSCResourceTransactionRequest& Request, const bool bAllowGmCommand)
{
	if (!bHasActiveSlot)
	{
		return NoActiveSlot();
	}
	if (!Request.TransactionId.IsValid() || !SCPersistence::IsValidCommandId(Request.CommandId) ||
		!SCPersistence::IsValidStableId(Request.OperatorId) || Request.Reason.Len() > MaxReasonLength ||
		Request.Deltas.IsEmpty() || Request.Deltas.Num() > 64 ||
		(!bAllowGmCommand && Request.CommandId.StartsWith(TEXT("gm."))))
	{
		return FSCPersistenceResult::Failure(
			ESCPersistenceError::InvalidTransaction,
			TEXT("Invalid resource transaction identity, command, operator, reason, or delta count"));
	}

	TArray<FSCResourceDelta> SortedDeltas = Request.Deltas;
	SortedDeltas.Sort(
		[](const FSCResourceDelta& Left, const FSCResourceDelta& Right) { return Left.ResourceId < Right.ResourceId; });
	for (int32 Index = 0; Index < SortedDeltas.Num(); ++Index)
	{
		if (!SCPersistence::IsValidStableId(SortedDeltas[Index].ResourceId) || SortedDeltas[Index].Delta == 0 ||
			(Index > 0 && SortedDeltas[Index - 1].ResourceId == SortedDeltas[Index].ResourceId))
		{
			return FSCPersistenceResult::Failure(
				ESCPersistenceError::InvalidTransaction,
				TEXT("Resource deltas must have unique stable IDs and non-zero values"));
		}
	}

	for (const FSCResourceReceipt& ExistingReceipt : ActiveSnapshot.Resources.Receipts)
	{
		if (ExistingReceipt.TransactionId != Request.TransactionId)
		{
			continue;
		}
		if (!ReceiptMatchesRequest(ExistingReceipt, Request, SortedDeltas))
		{
			return FSCPersistenceResult::Failure(
				ESCPersistenceError::InvalidTransaction,
				TEXT("Transaction ID was already used with a different payload"));
		}
		FSCPersistenceResult Replay = FSCPersistenceResult::Success();
		Replay.SlotId = ActiveSlotId;
		Replay.CommitId = ActiveMetadata.CommitId;
		Replay.CommitSequence = ActiveMetadata.CommitSequence;
		Replay.bWasIdempotentReplay = true;
		Replay.Receipt = ExistingReceipt;
		Replay.Metadata = ActiveMetadata;
		return Replay;
	}

	FSCPersistentSnapshot Candidate = ActiveSnapshot;
	FSCResourceReceipt Receipt;
	Receipt.TransactionId = Request.TransactionId;
	Receipt.CommitId = FGuid::NewGuid();
	Receipt.BaseCommitId = ActiveMetadata.CommitId;
	Receipt.BaseCommitSequence = ActiveMetadata.CommitSequence;
	if (!SCPersistence::TryAddInt64(ActiveMetadata.CommitSequence, 1, Receipt.CommitSequence))
	{
		return FSCPersistenceResult::Failure(ESCPersistenceError::InvalidTransaction, TEXT("Commit sequence overflow"));
	}
	Receipt.CommandId = Request.CommandId;
	Receipt.OperatorId = Request.OperatorId;
	Receipt.Reason = Request.Reason;

	for (const FSCResourceDelta& Delta : SortedDeltas)
	{
		const int64 Before = Candidate.Resources.Balances.FindRef(Delta.ResourceId);
		int64 After = 0;
		if (!SCPersistence::TryAddInt64(Before, Delta.Delta, After) || After < 0)
		{
			return FSCPersistenceResult::Failure(
				ESCPersistenceError::InvalidTransaction,
				FString::Printf(TEXT("Resource %s would become negative or overflow int64"), *Delta.ResourceId));
		}
		Receipt.Changes.Add({Delta.ResourceId, Before, Delta.Delta, After});
	}
	for (const FSCResourceChange& Change : Receipt.Changes)
	{
		Candidate.Resources.Balances.Add(Change.ResourceId, Change.After);
	}
	Candidate.Resources.Receipts.Add(Receipt);

	FSCPersistenceResult Result = AcceptPublishedCandidate(Candidate, Request.CommandId, Receipt.CommitId);
	Result.Receipt = Receipt;
	return Result;
}

FSCPersistenceResult FSCWorldPersistence::ExecuteNamedGmTransaction(
	const FSCResourceTransactionRequest& Request, const bool bHasHostAuthority)
{
	constexpr bool bDebugBuild = UE_BUILD_DEBUG != 0;
	if (!EvaluateGmPermission(bDebugBuild, bHasHostAuthority))
	{
		return FSCPersistenceResult::Failure(
			ESCPersistenceError::PermissionDenied,
			TEXT("Durable GM transactions require a Debug build and host authority"));
	}
	if (Request.CommandId != GmResourceAdjustCommand)
	{
		return FSCPersistenceResult::Failure(
			ESCPersistenceError::InvalidTransaction,
			TEXT("Unknown durable GM command; only gm.resource.adjust is available"));
	}
	return ApplyResourceTransactionInternal(Request, true);
}
