#pragma once

#include "CoreMinimal.h"
#include "World/Rest/SCAnchorRestSaveAdapter.h"

class FSCAnchorRestTestSaveAdapter final : public ISCAnchorRestSaveAdapter
{
  public:
	virtual FSCAnchorRestSaveResult CommitAnchorRestCandidate(const FSCAnchorRestCandidate& Candidate) override
	{
		++CommitCalls;
		LastCandidate = Candidate;
		if (BeforeResult)
		{
			BeforeResult();
		}
		if (bFailCommits)
		{
			return FSCAnchorRestSaveResult::Failure(TEXT("Injected native manifest publish failure."));
		}

		CommittedCandidate = Candidate;
		++CommittedCount;
		return FSCAnchorRestSaveResult::Success();
	}

	int32 CommitCalls = 0;
	int32 CommittedCount = 0;
	bool bFailCommits = false;
	TOptional<FSCAnchorRestCandidate> LastCandidate;
	TOptional<FSCAnchorRestCandidate> CommittedCandidate;
	TFunction<void()> BeforeResult;
};
