#pragma once

#include "CoreMinimal.h"

enum class ESCGameplayPage : uint8
{
	Title,
	World,
	Battle,
	Party,
	Inventory
};

enum class ESCGameplayIntent : uint8
{
	NewGame,
	Continue,
	OpenParty,
	OpenInventory,
	Interact,
	Back,
	ChooseSkill,
	SubmitSkill,
	CancelAim,
	SelectMember,
	InspectItem,
	CastReserve
};
