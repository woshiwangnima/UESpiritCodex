#pragma once

#include "CoreMinimal.h"

/** Values default to data/data_assets/combat/combat_params.json at the documented baseline. */
struct FSCCombatParameters
{
	double ActionValueBase = 10000.0;
	double InitiativeShift = 0.30;
	double RoundFirst = 100.0;
	double RoundStep = 150.0;

	double DefenseRatio = 1.0;
	double DefenseK = 120.0;
	double DefenseKPerLevel = 12.0;
	int32 MinimumDamage = 1;
	double CriticalDamage = 0.5;
	double BrokenVulnerable = 0.1;
};
