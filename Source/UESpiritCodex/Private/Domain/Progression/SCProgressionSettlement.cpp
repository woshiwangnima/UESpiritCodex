#include "Domain/Progression/SCProgressionSettlement.h"

#include "Domain/Progression/SCProgressionTypes.h"

namespace
{
	void MergeBuckets(const FSCStatModifierBuckets& Source, FSCStatModifierBuckets& Target)
	{
		for (const TPair<FString, double>& Pair : Source.BasicFlat)
		{
			Target.BasicFlat.FindOrAdd(Pair.Key) += Pair.Value;
		}
		for (const TPair<FString, double>& Pair : Source.BasicPercent)
		{
			Target.BasicPercent.FindOrAdd(Pair.Key) += Pair.Value;
		}
		for (const TPair<FString, double>& Pair : Source.AdvancedFlat)
		{
			Target.AdvancedFlat.FindOrAdd(Pair.Key) += Pair.Value;
		}
		for (const TPair<FString, double>& Pair : Source.AdvancedPercent)
		{
			Target.AdvancedPercent.FindOrAdd(Pair.Key) += Pair.Value;
		}
	}

	FSCSettlementResult SettlementFailure(const FString& CharacterId, ESCProgressionError Error, const FString& Message)
	{
		FSCSettlementResult Result;
		Result.CharacterId = CharacterId;
		Result.Result = FSCProgressionResult::Failure(Error, Message);
		return Result;
	}
} // namespace

FSCSettlementResult FSCProgressionSettlement::Settle(const FString& CharacterId) const
{
	const FSCCharacterProgressionState* Character = Account.FindCharacter(CharacterId);
	if (Character == nullptr)
	{
		return SettlementFailure(
			CharacterId,
			ESCProgressionError::UnknownCharacter,
			FString::Printf(TEXT("Unknown character: %s"), *CharacterId));
	}
	const FSCCharacterDefinition* Template = Account.GetDefinitions().FindCharacter(Character->TemplateId);
	if (Template == nullptr || Character->Level < 1 || Character->Level > Template->MaxLevel ||
		Character->Ascension < 0)
	{
		return SettlementFailure(
			CharacterId,
			ESCProgressionError::InvalidState,
			TEXT("Missing template or invalid character level/ascension"));
	}

	FSCSettlementResult Result;
	Result.Result = FSCProgressionResult::Success();
	Result.CharacterId = CharacterId;
	Result.Level = Character->Level;
	Result.Ascension = Character->Ascension;
	Result.MaxLevel = Template->MaxLevel;

	TArray<int32> Phases;
	Account.GetDefinitions().AscensionPhases.GetKeys(Phases);
	Phases.Sort();
	for (int32 Phase : Phases)
	{
		if (Phase > Character->Ascension)
		{
			continue;
		}
		const FSCAscensionPhaseDefinition& Definition = Account.GetDefinitions().AscensionPhases.FindChecked(Phase);
		TArray<FString> Stats;
		Definition.StatBonus.GetKeys(Stats);
		Stats.Sort();
		for (const FString& Stat : Stats)
		{
			Result.AscensionBonus.FindOrAdd(Stat) += Definition.StatBonus.FindChecked(Stat);
		}
	}

	int32 UpCount = 0;
	int32 DownCount = 0;
	int32 EffortTotal = 0;
	for (const FString& Stat : SCProgression::BasicStats())
	{
		const int32 Aptitude = Character->Aptitude.FindRef(Stat);
		const int32 Effort = Character->Effort.FindRef(Stat);
		const FString Nature = Character->Nature.FindRef(Stat);
		if (Aptitude < 1 || Aptitude > 100 || Effort < 0 || Effort > Account.GetDefinitions().EffortStatCap)
		{
			return SettlementFailure(
				CharacterId,
				ESCProgressionError::InvalidState,
				FString::Printf(TEXT("Aptitude or effort out of range: %s"), *Stat));
		}
		if (Nature != TEXT("Up") && Nature != TEXT("Down") && Nature != TEXT("Neutral"))
		{
			return SettlementFailure(
				CharacterId,
				ESCProgressionError::InvalidState,
				FString::Printf(TEXT("Unknown nature state: %s=%s"), *Stat, *Nature));
		}
		UpCount += Nature == TEXT("Up") ? 1 : 0;
		DownCount += Nature == TEXT("Down") ? 1 : 0;
		EffortTotal += Effort;
		const double Base = Template->BaseStats.FindChecked(Stat);
		const double Growth = Template->GrowthPerLevel.FindChecked(Stat);
		const double Race = Base + Growth * (Character->Level - 1) + Result.AscensionBonus.FindRef(Stat);
		const double AptitudeMultiplier = 1.0 + (Aptitude - Account.GetDefinitions().AptitudeBaseline) / 500.0;
		const double EffortMultiplier = 1.0 + static_cast<double>(Effort) / Account.GetDefinitions().EffortStatCap *
												  Account.GetDefinitions().EffortBonusAtCap;
		Result.RaceStats.Add(Stat, Race);
		Result.AptitudeMultipliers.Add(Stat, AptitudeMultiplier);
		Result.EffortMultipliers.Add(Stat, EffortMultiplier);
		Result.PreStats.Add(Stat, Race * AptitudeMultiplier * EffortMultiplier);
	}
	if (EffortTotal > Account.GetDefinitions().EffortTotalCap)
	{
		return SettlementFailure(CharacterId, ESCProgressionError::InvalidState, TEXT("Total effort exceeds its cap"));
	}

	FSCNatureDefinition NatureRow;
	const bool bHasNatureRow = Account.GetDefinitions().FindNature(UpCount, DownCount, NatureRow);
	if (!bHasNatureRow && UpCount > 0 && DownCount > 0)
	{
		Result.Warnings.Add(
			FString::Printf(TEXT("Missing nature row (%d,%d); using zero percent"), UpCount, DownCount));
	}
	for (const FString& Stat : SCProgression::BasicStats())
	{
		const FString Nature = Character->Nature.FindRef(Stat);
		double Multiplier = 1.0;
		if (Nature == TEXT("Up") && UpCount > 0)
		{
			Multiplier = 1.0 + NatureRow.UpPercent / (100.0 * UpCount);
		}
		else if (Nature == TEXT("Down") && DownCount > 0)
		{
			Multiplier = 1.0 - NatureRow.DownPercent / (100.0 * DownCount);
		}
		Result.NatureMultipliers.Add(Stat, Multiplier);
		Result.BaseStats.Add(
			Stat, SCProgression::RoundHalfAwayFromZero(Result.PreStats.FindChecked(Stat) * Multiplier));
	}

	AddEquipment(*Character, Result.EquipmentContribution, Result);
	MergeBuckets(Result.EquipmentContribution, Result.ExternalModifiers);
	AddSuits(*Character, Result.ExternalModifiers, Result);

	for (const FString& Stat : SCProgression::BasicStats())
	{
		const double Value =
			Result.BaseStats.FindChecked(Stat) + Result.ExternalModifiers.BasicFlat.FindRef(Stat) +
			Result.PreStats.FindChecked(Stat) * Result.ExternalModifiers.BasicPercent.FindRef(Stat) / 100.0;
		Result.FinalStats.Add(Stat, SCProgression::RoundHalfAwayFromZero(Value));
	}

	TSet<FString> AdvancedKeys;
	for (const TPair<FString, double>& Pair : Template->AdvancedStats)
	{
		AdvancedKeys.Add(Pair.Key);
	}
	for (const TPair<FString, double>& Pair : Result.ExternalModifiers.AdvancedFlat)
	{
		AdvancedKeys.Add(Pair.Key);
	}
	for (const TPair<FString, double>& Pair : Result.ExternalModifiers.AdvancedPercent)
	{
		AdvancedKeys.Add(Pair.Key);
	}
	TArray<FString> SortedAdvanced = AdvancedKeys.Array();
	SortedAdvanced.Sort();
	for (const FString& Stat : SortedAdvanced)
	{
		const double Base = Template->AdvancedStats.FindRef(Stat);
		Result.AdvancedStats.Add(
			Stat,
			Base + Result.ExternalModifiers.AdvancedFlat.FindRef(Stat) +
				Base * Result.ExternalModifiers.AdvancedPercent.FindRef(Stat) / 100.0);
	}
	return Result;
}

void FSCProgressionSettlement::AddModifier(const FString& StatKey, double Value, FSCStatModifierBuckets& Buckets) const
{
	FString Stat;
	FString Action;
	SCProgression::StatKeyToTarget(StatKey, Stat, Action);
	TMap<FString, double>* Bucket = nullptr;
	if (SCProgression::BasicStats().Contains(Stat))
	{
		Bucket = Action == TEXT("pct") ? &Buckets.BasicPercent : &Buckets.BasicFlat;
	}
	else
	{
		Bucket = Action == TEXT("pct") ? &Buckets.AdvancedPercent : &Buckets.AdvancedFlat;
	}
	Bucket->FindOrAdd(Stat) += Value;
}

void FSCProgressionSettlement::AddEquipment(
	const FSCCharacterProgressionState& Character, FSCStatModifierBuckets& Buckets, FSCSettlementResult& Result) const
{
	for (const FString& SlotName : SCProgression::EquipmentSlots())
	{
		const FString UniqueId = Character.ActiveLoadout.FindRef(SlotName);
		if (UniqueId.IsEmpty())
		{
			continue;
		}
		const FSCEquipmentProgressionState* Equipment = Account.FindEquipment(UniqueId);
		if (Equipment == nullptr)
		{
			Result.Warnings.Add(FString::Printf(TEXT("Missing equipment instance: %s"), *UniqueId));
			continue;
		}
		const FSCEquipmentQualityDefinition* Quality =
			Account.GetDefinitions().FindEquipmentQuality(Equipment->Quality);
		if (Quality == nullptr || Equipment->Slot != SlotName)
		{
			Result.Warnings.Add(FString::Printf(TEXT("Invalid equipment quality or slot: %s"), *UniqueId));
			continue;
		}
		const int32 Level = Account.EquipmentLevel(*Equipment);
		Result.EquipmentLevels.Add(UniqueId, Level);
		const double Ratio = Quality->LevelCap <= 1
								 ? 1.0
								 : FMath::Clamp(
									   Account.GetDefinitions().EquipmentLevelRatioMinimum +
										   (1.0 - Account.GetDefinitions().EquipmentLevelRatioMinimum) *
											   static_cast<double>(Level - 1) / (Quality->LevelCap - 1),
									   Account.GetDefinitions().EquipmentLevelRatioMinimum,
									   1.0);
		auto PrimaryValue = [&](const FString& Stat) -> double {
			return Account.GetDefinitions().EquipmentStatMaxima.FindRef(Stat) * Ratio * Quality->Coefficient;
		};
		for (const FString& Stat : Equipment->PrimaryStats)
		{
			AddModifier(Stat, PrimaryValue(Stat), Buckets);
		}
		TArray<FString> SubStats;
		Equipment->SubStats.GetKeys(SubStats);
		SubStats.Sort();
		for (const FString& Stat : SubStats)
		{
			const FSCSubStatDefinition& Detail = Equipment->SubStats.FindChecked(Stat);
			if (Detail.bInitiallyHidden && Detail.Tiers.IsEmpty())
			{
				continue;
			}
			double TierTotal = 0.0;
			for (const FString& Tier : Detail.Tiers)
			{
				TierTotal += Account.GetDefinitions().EquipmentTierPercents.FindRef(Tier);
			}
			AddModifier(
				Stat, PrimaryValue(Stat) * Account.GetDefinitions().EquipmentSubToPrimaryRatio * TierTotal, Buckets);
		}
	}
}

void FSCProgressionSettlement::AddSuits(
	const FSCCharacterProgressionState& Character, FSCStatModifierBuckets& Buckets, FSCSettlementResult& Result) const
{
	for (const FString& SlotName : SCProgression::EquipmentSlots())
	{
		const FString UniqueId = Character.ActiveLoadout.FindRef(SlotName);
		const FSCEquipmentProgressionState* Equipment = Account.FindEquipment(UniqueId);
		if (Equipment != nullptr && !Equipment->SuitId.IsEmpty())
		{
			Result.SuitPieceCounts.FindOrAdd(Equipment->SuitId) += 1;
		}
	}
	TArray<FString> SuitIds;
	Result.SuitPieceCounts.GetKeys(SuitIds);
	SuitIds.Sort();
	for (const FString& SuitId : SuitIds)
	{
		const FSCSuitDefinition* Suit = Account.GetDefinitions().FindSuit(SuitId);
		if (Suit == nullptr)
		{
			Result.Warnings.Add(FString::Printf(TEXT("Missing suit definition: %s"), *SuitId));
			continue;
		}
		TArray<FSCSuitEffectDefinition> Effects = Suit->Effects;
		Effects.Sort([](const FSCSuitEffectDefinition& Left, const FSCSuitEffectDefinition& Right) {
			return Left.Threshold < Right.Threshold;
		});
		for (const FSCSuitEffectDefinition& Effect : Effects)
		{
			if (Result.SuitPieceCounts.FindChecked(SuitId) < Effect.Threshold)
			{
				continue;
			}
			Result.SuitThresholds.FindOrAdd(SuitId).Add(Effect.Threshold);
			TArray<FString> Stats;
			Effect.GrowthAttributes.GetKeys(Stats);
			Stats.Sort();
			for (const FString& Stat : Stats)
			{
				AddModifier(Stat, Effect.GrowthAttributes.FindChecked(Stat), Buckets);
			}
		}
	}
}
