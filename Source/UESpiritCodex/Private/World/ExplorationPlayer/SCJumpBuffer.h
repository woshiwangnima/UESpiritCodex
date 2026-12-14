#pragma once

#include "CoreMinimal.h"

struct FSCJumpBuffer
{
	float Remaining = 0.f;

	bool Update(float Delta, bool bPressed, bool bEnabled)
	{
		Remaining = !bEnabled ? 0.f : bPressed ? .12f : FMath::Max(0.f, Remaining - Delta);
		return Remaining > 0.f;
	}
};
