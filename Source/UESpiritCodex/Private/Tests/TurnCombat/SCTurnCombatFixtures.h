#pragma once

#include "CoreMinimal.h"
#include "Domain/TurnCombat/SCBuffDefinition.h"
#include "Domain/TurnCombat/SCCombatUnit.h"

/** Literal fixtures transcribed from the pinned Godot JSON, not UE-generated expectations. */
class FSCTurnCombatFixtures
{
  public:
	static FSCCombatUnit MakeUnit(const FString& UnitId, ESCCombatSide Side, int32 Slot = 0);
	static FSCBuffDefinitionCatalog MakeSourceStatusCatalog();
};
