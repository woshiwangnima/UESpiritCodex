#pragma once

#include "CoreMinimal.h"

struct FSCWorldClock
{
  public:
	FSCWorldClock() = default;

	int64 GetTotalMinutes() const;

	// Advances the clock without allowing negative deltas or signed overflow.
	bool AdvanceMinutes(int64 Delta);

	// Returns minutes until the next 05:00 or 17:00; unsupported target hours return -1.
	int32 MinutesUntilRest(int32 TargetHour) const;

  private:
	// Day 1, 08:00, measured from day 1 at 00:00.
	int64 TotalMinutes = 480;
};
