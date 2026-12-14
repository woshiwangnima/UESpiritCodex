#pragma once

#include "CoreMinimal.h"

struct FSCBattleVitals
{
	FText Name;
	double Health = 0;
	double Maximum = 1;
	// Oldest first, matching combat storage, not consumption order.
	TArray<TPair<FString, double>> Shields;
};

TSharedRef<class SWidget> SCMakeBattleVitals(const FSCBattleVitals& Data, TSharedPtr<struct FSCDisplayTween> HealthMotion = nullptr);
