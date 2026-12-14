#pragma once
#include "Commandlets/Commandlet.h"
#include "SCTitleAuthorCommandlet.generated.h"
UCLASS()
class USCTitleAuthorCommandlet : public UCommandlet
{
	GENERATED_BODY()
	virtual int32 Main(const FString& Params) override;
};
