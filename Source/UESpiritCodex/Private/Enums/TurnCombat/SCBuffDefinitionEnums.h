#pragma once

#include "CoreMinimal.h"

enum class ESCBuffCategory : uint8
{
	Buff,
	Debuff,
	Dot,
	Control,
	Shield
};

enum class ESCBuffPolarity : uint8
{
	Positive,
	Negative,
	Neutral
};

enum class ESCBuffDurationType : uint8
{
	Owner,
	Character,
	Creator,
	Friendly,
	Enemy
};

enum class ESCBuffAddStackRule : uint8
{
	Stack,
	Refresh,
	Keep,
	Max,
	Min
};

enum class ESCBuffDurationEndRule : uint8
{
	Clear,
	Reduce,
	HalveCeil,
	HalveFloor
};
