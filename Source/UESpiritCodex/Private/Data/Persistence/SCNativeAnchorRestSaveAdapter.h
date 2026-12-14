#pragma once

#include "CoreMinimal.h"
#include "SCWorldPersistence.h"
#include "World/Rest/SCAnchorRestSaveAdapter.h"
#include "Templates/SharedPointer.h"

// Implements the world's existing rest port without giving it direct file or ledger access.
class FSCNativeAnchorRestSaveAdapter final : public ISCAnchorRestSaveAdapter
{
  public:
	explicit FSCNativeAnchorRestSaveAdapter(TSharedRef<FSCWorldPersistence> InPersistence);

	virtual FSCAnchorRestSaveResult CommitAnchorRestCandidate(const FSCAnchorRestCandidate& Candidate) override;

  private:
	TSharedRef<FSCWorldPersistence> Persistence;
};
