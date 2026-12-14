#pragma once

#include "CoreMinimal.h"

namespace SCProgression
{
	const TArray<FString>& BasicStats();
	const TArray<FString>& EquipmentSlots();

	/** Matches the source rule: halves round away from zero, never banker's rounding. */
	int64 RoundHalfAwayFromZero(double Value);

	/** Equipment key to target stat and "flat"/"pct" bucket. */
	void StatKeyToTarget(const FString& Key, FString& OutStat, FString& OutAction);
} // namespace SCProgression
