#pragma once

#include "CoreMinimal.h"

enum class ESCAnchorRestTarget : uint8
{
	Invalid = 0,
	Dawn,
	Dusk,
};

enum class ESCAnchorRestError : uint8
{
	None = 0,
	ReentrantRequest,
	InvalidAnchor,
	AnchorNotCurrent,
	AnchorOutOfRange,
	InBattle,
	InCutscene,
	InSpecialRoom,
	MonsterAlerted,
	AnchorNotActivated,
	InvalidTarget,
	SaveAdapterUnavailable,
	InvalidTimeScale,
	ClockOverflow,
	InvalidCooldown,
	SaveCommitFailed,
};
