#pragma once

#include "CoreMinimal.h"

enum class ESCCombatSide : uint8
{
	Ally,
	Enemy
};

enum class ESCCombatAdvantage : uint8
{
	None,
	Player,
	Enemy
};

enum class ESCDamageType : uint8
{
	Physical,
	Magical,
	True
};
