#pragma once

#include "CoreMinimal.h"
#include "World/Rest/SCAnchorRestSaveAdapter.h"
#include "World/Rest/SCAnchorRestTypes.h"

// Plain-C++ use case. Domain state is supplied by the session host and changes only after a successful save commit.
class FSCAnchorRestService
{
  public:
	bool Configure(TSharedRef<ISCAnchorRestSaveAdapter> InSaveAdapter, double InRealSecondsPerGameMinute = 1.0);
	void ClearSaveAdapter();

	FSCAnchorRestResult TryRest(
		FSCWorldClock& WorldClock,
		FSCMonsterCooldownSet& MonsterCooldowns,
		const FSCAnchorRestRequest& Request,
		const FSCAnchorRestInteractionContext& Context);

	bool IsRestInProgress() const
	{
		return bCommitInProgress;
	}
	FSCAnchorRestCommitted& OnCommitted()
	{
		return CommittedDelegate;
	}

  private:
	TSharedPtr<ISCAnchorRestSaveAdapter> SaveAdapter;
	FSCAnchorRestCommitted CommittedDelegate;
	double RealSecondsPerGameMinute = 1.0;
	bool bCommitInProgress = false;
};
