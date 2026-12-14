#pragma once

#include "CoreMinimal.h"
#include "World/Rest/SCAnchorRestTypes.h"

struct FSCAnchorRestSaveResult
{
	bool bCommitted = false;
	FString FailureDetail;

	static FSCAnchorRestSaveResult Success()
	{
		FSCAnchorRestSaveResult Result;
		Result.bCommitted = true;
		return Result;
	}

	static FSCAnchorRestSaveResult Failure(FString Detail)
	{
		FSCAnchorRestSaveResult Result;
		Result.FailureDetail = MoveTemp(Detail);
		return Result;
	}
};

// Synchronous critical-save boundary: success means the new native manifest is readable; failure means the old commit remains current.
class ISCAnchorRestSaveAdapter
{
  public:
	virtual ~ISCAnchorRestSaveAdapter() = default;
	virtual FSCAnchorRestSaveResult CommitAnchorRestCandidate(const FSCAnchorRestCandidate& Candidate) = 0;
};
