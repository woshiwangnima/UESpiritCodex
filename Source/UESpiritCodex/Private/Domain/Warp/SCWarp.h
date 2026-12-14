#pragma once

#include "Data/Persistence/SCPersistenceTypes.h"
#include "Math/RandomStream.h"

namespace SCWarp
{
	// Projection from the progression/instance owner, never retained. Remaining is
	// max awakening minus awakening, or max refinement minus highest refinement.
	struct FOwnership
	{
		bool bOwned;
		int32 Remaining;
	};
	struct FDrop
	{
		FString Item;
		FString Granted;
		int32 Stars;
		int32 Amount;
		bool bFeatured;
		bool bDuplicate;
	};
	struct FPlan
	{
		FSCResourceTransactionRequest Request;
		TArray<FDrop> Drops;
	};

	// Random is a disposable candidate. Resume its seed from warp.rng if present.
	// Successful first acquisitions create durable claim.<id> entitlements. The
	// instance owner consumes a claim only when publishing the resulting instance.
	bool Pull(
		const FSCResourceLedger& Ledger,
		const FString& Pool,
		int32 Count,
		FRandomStream Random,
		TFunctionRef<FOwnership(const FString&)> Ownership,
		const FGuid& Transaction,
		const FString& Operator,
		FPlan& Out);
	bool Exchange(
		const FSCResourceLedger& Ledger,
		const FString& Pool,
		int32 Tickets,
		const FGuid& Transaction,
		const FString& Operator,
		FPlan& Out);
} // namespace SCWarp
