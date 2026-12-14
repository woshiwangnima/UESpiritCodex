#pragma once

#include "CoreMinimal.h"

enum class ESCExperienceCurveStatus : uint8
{
	Ok,
	UnknownCurve,
	LevelOutOfRange,
	MaxLevelReached,
	InvalidCurve,
};
