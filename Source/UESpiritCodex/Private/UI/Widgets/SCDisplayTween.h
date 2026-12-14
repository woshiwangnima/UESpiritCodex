#pragma once
#include "CoreMinimal.h"

struct FSCDisplayTween
{
	double From = 0, Goal = 0, Start = 0, Duration = 0;
	bool bInitialized = false;
	double Value(double Now) const
	{
		if (Duration <= 0 || Now >= Start + Duration) return Goal;
		const double T = FMath::Clamp((Now - Start) / Duration, 0., 1.);
		return FMath::Lerp(From, Goal, T*T*(3.-2.*T));
	}
	void Target(double Next, double Now, double Seconds)
	{
		if (bInitialized && Next == Goal && Seconds > 0) return;
		From = bInitialized ? Value(Now) : Next;
		Start = Now;
		Duration = From == Next ? 0 : Seconds;
		Goal = Next;
		bInitialized = true;
	}
	bool Moving(double Now) const { return Now < Start + Duration; }
};
