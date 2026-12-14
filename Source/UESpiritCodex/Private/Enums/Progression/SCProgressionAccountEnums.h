#pragma once

#include "CoreMinimal.h"

enum class ESCProgressionError : uint8
{
	None,
	InvalidDefinitions,
	UnknownCharacter,
	DuplicateCharacter,
	UnknownEquipment,
	DuplicateEquipment,
	InvalidAmount,
	InvalidState,
	CurveUnavailable,
	LevelOutOfRange,
	InsufficientStoredExperience,
	InsufficientCredits,
	InsufficientMaterial,
	AscensionUnavailable,
	AscensionCapNotReady,
	InvalidSlot,
	WearLevelTooLow,
	DuplicateEquippedInstance,
	EmptySlot,
	NumericOverflow,
};
