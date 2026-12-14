#pragma once

#include "CoreMinimal.h"
#include "Domain/Progression/SCProgressionAccount.h"

struct FSCStatModifierBuckets
{
	TMap<FString, double> BasicFlat;
	TMap<FString, double> BasicPercent;
	TMap<FString, double> AdvancedFlat;
	TMap<FString, double> AdvancedPercent;
};

struct FSCSettlementResult
{
	FSCProgressionResult Result;
	FString CharacterId;
	int32 Level = 0;
	int32 Ascension = 0;
	int32 MaxLevel = 0;
	TMap<FString, double> RaceStats;
	TMap<FString, double> PreStats;
	TMap<FString, int64> BaseStats;
	TMap<FString, int64> FinalStats;
	TMap<FString, double> AdvancedStats;
	TMap<FString, double> AptitudeMultipliers;
	TMap<FString, double> EffortMultipliers;
	TMap<FString, double> NatureMultipliers;
	TMap<FString, double> AscensionBonus;
	FSCStatModifierBuckets EquipmentContribution;
	FSCStatModifierBuckets ExternalModifiers;
	TMap<FString, int32> EquipmentLevels;
	TMap<FString, int32> SuitPieceCounts;
	TMap<FString, TArray<int32>> SuitThresholds;
	TArray<FString> Warnings;
};

/** Pure long-term progression settlement; no weapon, talent, awakening, or combat Buff input. */
class FSCProgressionSettlement
{
  public:
	explicit FSCProgressionSettlement(const FSCProgressionAccount& InAccount) : Account(InAccount)
	{
	}
	FSCSettlementResult Settle(const FString& CharacterId) const;

  private:
	void AddModifier(const FString& StatKey, double Value, FSCStatModifierBuckets& Buckets) const;
	void AddEquipment(
		const FSCCharacterProgressionState& Character,
		FSCStatModifierBuckets& Buckets,
		FSCSettlementResult& Result) const;
	void AddSuits(
		const FSCCharacterProgressionState& Character,
		FSCStatModifierBuckets& Buckets,
		FSCSettlementResult& Result) const;

	const FSCProgressionAccount& Account;
};
