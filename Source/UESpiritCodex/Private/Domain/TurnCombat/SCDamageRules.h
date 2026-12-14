#pragma once

#include "CoreMinimal.h"
#include "SCCombatParameters.h"
#include "Enums/TurnCombat/SCCombatEnums.h"
#include "SCShieldRules.h"

struct FSCCombatUnit;

struct FSCDamageHitResult
{
	bool bSucceeded = false;
	FString Error;
	int32 Amount = 0;
	double Raw = 0.0;
	double AfterDefense = 0.0;
	double Mitigation = 0.0;
	double Element = 0.0;
	bool bCritical = false;
	double Multiplier = 0.0;
};

struct FSCDamageApplication
{
	int32 Absorbed = 0;
	int32 HPLoss = 0;
	bool bLethal = false;
	TArray<FSCShieldConsumption> Consumed;
};

/** Deterministic damage/healing core. Critical rolls are injected, never read globally. */
class FSCDamageRules
{
  public:
	static double Mitigation(double Defense, int32 DefenderLevel, const FSCCombatParameters& Parameters);
	static FSCDamageHitResult ResolveHit(
		const FSCCombatUnit* Attacker,
		const FSCCombatUnit* Defender,
		double Coefficient,
		ESCDamageType DamageType,
		double ElementMultiplier,
		const FSCCombatParameters& Parameters,
		TOptional<double> CriticalRoll = {},
		const TMap<FString, double>& AttackerModifiers = {},
		const TMap<FString, double>& DefenderModifiers = {});
	static int32 TrueDamage(
		const FSCCombatUnit* Source, double Coefficient, const TMap<FString, double>& SourceModifiers = {});
	static int32 HealAmount(
		const FSCCombatUnit* Source, double Coefficient, const TMap<FString, double>& SourceModifiers = {});
	static int32 ShieldAmount(
		const FSCCombatUnit* Source,
		const FString& RatioStat,
		double Ratio,
		const TMap<FString, double>& SourceModifiers = {});
	static FSCDamageApplication ApplyDamage(FSCCombatUnit* Target, int32 Amount, const FString& DamageType = TEXT(""));
	static FSCDamageApplication ApplyTrueDamage(FSCCombatUnit* Target, int32 Amount);
	static int32 ApplyHeal(FSCCombatUnit* Target, int32 Amount);
};
