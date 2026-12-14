#pragma once

#include "CoreMinimal.h"
#include "SCBuffInstance.h"
#include "Enums/TurnCombat/SCCombatEnums.h"

struct FSCShieldLayer
{
	FString SourceKey;
	FString DisplayName;
	FString ColorKey = TEXT("generic");
	FString DamageType = TEXT("all");
	double Value = 0.0;
	double MaxValue = 0.0;
	int32 Turns = 1;
};

/** Plain combat snapshot; no Actor, ASC, timer, world, or save-game ownership. */
struct FSCCombatUnit
{
	FString UnitId;
	FString DisplayName;
	ESCCombatSide Side = ESCCombatSide::Ally;
	int32 Slot = 0;
	int32 Level = 1;

	double MaxHP = 1.0;
	double HP = 1.0;
	double PATK = 0.0;
	double MATK = 0.0;
	double PDEF = 0.0;
	double MDEF = 0.0;
	double SPD = 1.0;
	double CritRate = 0.0;
	double CritDamage = 0.0;
	double HealPower = 0.0;
	double ShieldPower = 0.0;
	double DamageDealt = 0.0;
	double DamageTaken = 0.0;
	bool bBroken = false;
	bool bAlive = true;

	double AVRemaining = 0.0;
	bool bActedThisRound = false;

	TArray<FSCBuffInstance> Statuses;
	TArray<FSCShieldLayer> Shields;
	double Shield = 0.0;
	int32 ShieldTurns = 0;

	TMap<FString, double> ExtraStats;
	TMap<FString, double> AuraModifiers;
	int64 NextBuffInstanceId = 1;
	int64 NextApplySequence = 1;

	bool IsAlive() const;
	double GetRawStat(const FString& Key) const;
	double GetEffectiveStat(const FString& Key, const TMap<FString, double>& Modifiers) const;
	FSCBuffInstance* FindStatus(const FString& BuffId);
	const FSCBuffInstance* FindStatus(const FString& BuffId) const;
	int32 GetStatusStacks(const FString& BuffId) const;
	int32 GetStatusTurns(const FString& BuffId) const;
	void ClearShields();
};
