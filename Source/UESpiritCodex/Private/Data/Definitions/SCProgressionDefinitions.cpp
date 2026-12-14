#include "Data/Definitions/SCProgressionDefinitions.h"

#include "Misc/StringFormatArg.h"

namespace
{
	const TCHAR* BasicStats[] = {TEXT("HP"), TEXT("PATK"), TEXT("MATK"), TEXT("PDEF"), TEXT("MDEF"), TEXT("SPD") };
	const TCHAR* TierNames[] = {TEXT("Low"), TEXT("Medium"), TEXT("High") };
	const TCHAR* SlotNames[] = {TEXT("Mass"),
		TEXT("Time"), TEXT("Space"), TEXT("Qi"), TEXT("Spirit"), TEXT("Thought"), TEXT("Action"), TEXT("Momentum") };

	void AddIssue(
		TArray<FSCDefinitionIssue>& Issues,
		const FString& Path,
		const FString& Record,
		const FString& Field,
		const FString& Message)
	{
		FSCDefinitionIssue Issue;
		Issue.SourcePath = Path;
		Issue.RecordId = Record;
		Issue.Field = Field;
		Issue.Message = Message;
		Issues.Add(MoveTemp(Issue));
	}

	bool ContainsBasicStat(const FString& Stat)
	{
		for (const TCHAR* Candidate : BasicStats)
		{
			if (Stat == Candidate)
			{
				return true;
			}
		}
		return false;
	}
} // namespace

FString FSCDefinitionIssue::ToString() const
{
	return FString::Printf(TEXT("%s [%s].%s: %s"), *SourcePath, *RecordId, *Field, *Message);
}

const FSCExperienceCurveDefinition* FSCProgressionDefinitionCatalog::FindExperienceCurve(const FString& Key) const
{
	return ExperienceCurves.Find(Key);
}

const FSCCharacterDefinition* FSCProgressionDefinitionCatalog::FindCharacter(const FString& CharacterId) const
{
	return Characters.Find(CharacterId);
}

const FSCEquipmentQualityDefinition* FSCProgressionDefinitionCatalog::FindEquipmentQuality(int32 Quality) const
{
	return EquipmentQualities.Find(Quality);
}

const FSCEquipmentSlotDefinition* FSCProgressionDefinitionCatalog::FindEquipmentSlot(const FString& Slot) const
{
	return EquipmentSlots.Find(Slot);
}

const FSCSuitDefinition* FSCProgressionDefinitionCatalog::FindSuit(const FString& SuitId) const
{
	return Suits.Find(SuitId);
}

const FSCEquipmentDefinition* FSCProgressionDefinitionCatalog::FindEquipmentFixture(const FString& UniqueId) const
{
	return EquipmentFixtures.Find(UniqueId);
}

const FSCAscensionPhaseDefinition* FSCProgressionDefinitionCatalog::FindAscensionPhase(int32 Phase) const
{
	return AscensionPhases.Find(Phase);
}

bool FSCProgressionDefinitionCatalog::FindNature(int32 UpCount, int32 DownCount, FSCNatureDefinition& OutRow) const
{
	const FSCNatureDefinition* Row = NatureRows.Find(FString::Printf(TEXT("%d,%d"), UpCount, DownCount));
	if (Row == nullptr)
	{
		return false;
	}
	OutRow = *Row;
	return true;
}

TArray<FSCDefinitionIssue> FSCProgressionDefinitionCatalog::Validate() const
{
	TArray<FSCDefinitionIssue> Issues;
	if (SchemaVersion != 1)
	{
		AddIssue(
			Issues,
			TEXT("generated"), TEXT("catalog"), TEXT("schemaVersion"), TEXT("Only schema version 1 is supported"));
	}
	if (SourceCommit.IsEmpty() || ContentDigest.IsEmpty())
	{
		AddIssue(
			Issues,
			TEXT("generated"), TEXT("catalog"), TEXT("source"), TEXT("Source commit and content digest are required"));
	}

	for (const TPair<FString, FSCExperienceCurveDefinition>& Pair : ExperienceCurves)
	{
		const FSCExperienceCurveDefinition& Curve = Pair.Value;
		const FString Path = Curve.CurveKey.StartsWith(TEXT("Equip."))
							 ? TEXT("data/data_assets/progression/equip_curves.json")
							 : TEXT("data/data_assets/progression/exp_curves.json");
		if (Pair.Key.IsEmpty() || Pair.Key != Curve.CurveKey)
		{
			AddIssue(Issues, Path, Pair.Key, TEXT("curve_key"), TEXT("Curve key is empty or differs from its index"));
		}
		if (Curve.CurveType != TEXT("PerLevel") && Curve.CurveType != TEXT("Cumulative"))
		{
			AddIssue(Issues, Path, Pair.Key, TEXT("curve_type"), TEXT("Unknown curve type"));
		}
		if (Curve.MinLevel > Curve.MaxLevel || Curve.MaxLevel - Curve.MinLevel >= 100000)
		{
			AddIssue(Issues, Path, Pair.Key, TEXT("min_level/max_level"), TEXT("Invalid or excessive level span"));
		}
		if (Curve.Points.Num() == 0)
		{
			AddIssue(Issues, Path, Pair.Key, TEXT("points"), TEXT("At least one point is required"));
		}
		for (const TPair<int32, double>& Point : Curve.Points)
		{
			if (!FMath::IsFinite(Point.Value) || (Curve.CurveType == TEXT("PerLevel") && Point.Value < 0.0))
			{
				AddIssue(
					Issues,
					Path,
					Pair.Key,
					FString::Printf(
						TEXT("points.%d"), Point.Key),
						TEXT("Point must be finite and PerLevel points must be non-negative"));
			}
		}
	}

	int32 HighestRequiredAscension = 0;
	for (const TPair<FString, FSCCharacterDefinition>& Pair : Characters)
	{
		const FSCCharacterDefinition& Character = Pair.Value;
		const FString Path = TEXT("data/data_assets/progression/character_templates.json");
		const FSCExperienceCurveDefinition* Curve = FindExperienceCurve(Character.ExperienceCurveKey);
		if (Pair.Key.IsEmpty() || Pair.Key != Character.CharacterId)
		{
			AddIssue(
				Issues, Path, Pair.Key, TEXT("character_id"), TEXT("Character ID is empty or differs from its index"));
		}
		if (Curve == nullptr)
		{
			AddIssue(Issues, Path, Pair.Key, TEXT("exp_curve_key"), TEXT("Dangling experience curve reference"));
		}
		else if (Character.MaxLevel < Curve->MinLevel || Character.MaxLevel > Curve->MaxLevel)
		{
			AddIssue(
				Issues,
				Path,
				Pair.Key,
				TEXT("max_level"), TEXT("Character level range is outside its experience curve"));
		}
		for (const TCHAR* Stat : BasicStats)
		{
			if (!Character.BaseStats.Contains(Stat) || !FMath::IsFinite(Character.BaseStats.FindChecked(Stat)))
			{
				AddIssue(
					Issues,
					Path,
					Pair.Key,
					FString::Printf(TEXT("base_stats.%s"), Stat), TEXT("Missing or non-finite base stat"));
			}
			if (!Character.GrowthPerLevel.Contains(Stat) ||
				!FMath::IsFinite(Character.GrowthPerLevel.FindChecked(Stat)))
			{
				AddIssue(
					Issues,
					Path,
					Pair.Key,
					FString::Printf(TEXT("stat_growth_per_level.%s"), Stat), TEXT("Missing or non-finite growth stat"));
			}
		}
		if (AscensionInterval > 0)
		{
			HighestRequiredAscension = FMath::Max(HighestRequiredAscension, Character.MaxLevel / AscensionInterval);
		}
	}

	for (const TPair<int32, FSCEquipmentQualityDefinition>& Pair : EquipmentQualities)
	{
		const FSCEquipmentQualityDefinition& Quality = Pair.Value;
		const FString Path = TEXT("data/data_tables/equipment_table.json");
		const FSCExperienceCurveDefinition* Curve = FindExperienceCurve(Quality.ExperienceCurveKey);
		if (Pair.Key != Quality.Quality || Pair.Key < 1)
		{
			AddIssue(Issues, Path, FString::FromInt(Pair.Key), TEXT("quality_defs"), TEXT("Invalid quality key"));
		}
		if (Curve == nullptr)
		{
			AddIssue(
				Issues,
				Path,
				FString::FromInt(Pair.Key),
				TEXT("curve_key"), TEXT("Dangling equipment experience curve reference"));
		}
		else if (Curve->MinLevel != 1 || Quality.LevelCap != Curve->MaxLevel)
		{
			AddIssue(
				Issues,
				Path,
				FString::FromInt(Pair.Key),
				TEXT("level_cap"), TEXT("Quality level cap must match its curve"));
		}
		if (Quality.MinimumWearLevel < 0 || Quality.SubStatCount < 0 || !FMath::IsFinite(Quality.Coefficient) ||
			Quality.Coefficient < 0.0)
		{
			AddIssue(
				Issues,
				Path,
				FString::FromInt(Pair.Key),
				TEXT("quality_defs"), TEXT("Invalid wear level, sub-stat count, or coefficient"));
		}
	}

	for (const TCHAR* RequiredSlot : SlotNames)
	{
		const FSCEquipmentSlotDefinition* Slot = FindEquipmentSlot(RequiredSlot);
		if (Slot == nullptr)
		{
			AddIssue(
				Issues,
				TEXT("data/data_tables/equipment_table.json"),
					RequiredSlot,
					TEXT("slot_defs"), TEXT("Required slot is missing"));
			continue;
		}
		if (Slot->Circle != TEXT("Inner") && Slot->Circle != TEXT("Outer"))
		{
			AddIssue(
				Issues,
				TEXT("data/data_tables/equipment_table.json"),
					RequiredSlot,
					TEXT("circle"), TEXT("Unknown equipment circle"));
		}
		if (Slot->PrimaryCount < 1 || Slot->PrimaryCount > Slot->PrimaryPool.Num())
		{
			AddIssue(
				Issues,
				TEXT("data/data_tables/equipment_table.json"),
					RequiredSlot,
					TEXT("primary_count"), TEXT("Primary count exceeds its pool"));
		}
		TSet<FString> UniqueStats;
		for (const FString& Stat : Slot->PrimaryPool)
		{
			if (UniqueStats.Contains(Stat) || !EquipmentStatMaxima.Contains(Stat))
			{
				AddIssue(
					Issues,
					TEXT("data/data_tables/equipment_table.json"),
						RequiredSlot,
						TEXT("primary_pool"), TEXT("Duplicate stat or missing stat maximum"));
			}
			UniqueStats.Add(Stat);
		}
	}

	for (const TPair<FString, double>& Pair : EquipmentStatMaxima)
	{
		if (!FMath::IsFinite(Pair.Value) || Pair.Value < 0.0)
		{
			AddIssue(
				Issues,
				TEXT("data/data_tables/equipment_table.json"),
					Pair.Key,
					TEXT("stat_max"), TEXT("Stat maximum must be finite and non-negative"));
		}
	}
	for (const TCHAR* Tier : TierNames)
	{
		if (!EquipmentTierPercents.Contains(Tier) || !FMath::IsFinite(EquipmentTierPercents.FindChecked(Tier)) ||
			EquipmentTierPercents.FindChecked(Tier) < 0.0)
		{
			AddIssue(
				Issues,
				TEXT("data/data_tables/equipment_table.json"),
					Tier,
					TEXT("sub_stat_tiers.tier_percent"), TEXT("Missing or invalid tier percentage"));
		}
		for (const TMap<FString, double>* Table : {&EquipmentTierTableA, &EquipmentTierTableB})
		{
			if (!Table->Contains(Tier) || !FMath::IsFinite(Table->FindChecked(Tier)) || Table->FindChecked(Tier) <= 0.0)
			{
				AddIssue(
					Issues,
					TEXT("data/data_tables/equipment_table.json"),
						Tier,
						TEXT("sub_stat_tiers.table_a/table_b"), TEXT("Missing or invalid tier weight"));
			}
		}
	}
	if (!FMath::IsFinite(EquipmentSubToPrimaryRatio) || EquipmentSubToPrimaryRatio < 0.0 ||
		!FMath::IsFinite(EquipmentLevelRatioMinimum) || EquipmentLevelRatioMinimum < 0.0 ||
		EquipmentLevelRatioMinimum > 1.0)
	{
		AddIssue(
			Issues,
			TEXT("data/data_tables/equipment_table.json"),
				TEXT("equipment"), TEXT("level_ratio/sub_to_primary_ratio"), TEXT("Invalid equipment formula ratio"));
	}

	for (const TPair<FString, FSCSuitDefinition>& Pair : Suits)
	{
		const FSCSuitDefinition& Suit = Pair.Value;
		const int32 MaximumPieces = Suit.Circle == TEXT("Inner") ? 3 : 5;
		if (Pair.Key != Suit.SuitId || (Suit.Circle != TEXT("Inner") && Suit.Circle != TEXT("Outer")))
		{
			AddIssue(
				Issues,
				TEXT("data/data_assets/progression/suit_defs.json"),
					Pair.Key,
					TEXT("suit_id/circle_kind"), TEXT("Invalid suit identity or circle"));
		}
		TSet<int32> Thresholds;
		for (const FSCSuitEffectDefinition& Effect : Suit.Effects)
		{
			if (Thresholds.Contains(Effect.Threshold) || Effect.Threshold < 1 || Effect.Threshold > MaximumPieces)
			{
				AddIssue(
					Issues,
					TEXT("data/data_assets/progression/suit_defs.json"),
						Pair.Key,
						TEXT("effects_by_piece_count"), TEXT("Duplicate or out-of-range threshold"));
			}
			Thresholds.Add(Effect.Threshold);
		}
	}

	for (const TPair<FString, FSCEquipmentDefinition>& Pair : EquipmentFixtures)
	{
		const FSCEquipmentDefinition& Equipment = Pair.Value;
		const FString Path = TEXT("data/data_assets/progression/equipment_instances.json");
		const FSCEquipmentQualityDefinition* Quality = FindEquipmentQuality(Equipment.Quality);
		const FSCEquipmentSlotDefinition* Slot = FindEquipmentSlot(Equipment.Slot);
		if (Pair.Key.IsEmpty() || Pair.Key != Equipment.UniqueId || Equipment.TotalExperience < 0)
		{
			AddIssue(
				Issues,
				Path,
				Pair.Key,
				TEXT("unique_id/total_exp"), TEXT("Invalid fixture identity or negative experience"));
		}
		if (Quality == nullptr || Slot == nullptr)
		{
			AddIssue(Issues, Path, Pair.Key, TEXT("quality/slot"), TEXT("Dangling quality or slot reference"));
			continue;
		}
		if (Equipment.PrimaryStats.Num() != Slot->PrimaryCount)
		{
			AddIssue(Issues, Path, Pair.Key, TEXT("primary_stats"), TEXT("Primary stat count differs from its slot"));
		}
		TSet<FString> SeenStats;
		for (const FString& Stat : Equipment.PrimaryStats)
		{
			if (SeenStats.Contains(Stat) || !Slot->PrimaryPool.Contains(Stat))
			{
				AddIssue(
					Issues,
					Path,
					Pair.Key,
					TEXT("primary_stats"), TEXT("Duplicate primary stat or stat outside the slot pool"));
			}
			SeenStats.Add(Stat);
		}
		if (Equipment.SubStats.Num() != Quality->SubStatCount)
		{
			AddIssue(Issues, Path, Pair.Key, TEXT("sub_stats"), TEXT("Sub-stat count differs from its quality"));
		}
		int32 HiddenCount = 0;
		for (const TPair<FString, FSCSubStatDefinition>& SubPair : Equipment.SubStats)
		{
			if (SeenStats.Contains(SubPair.Key) || !EquipmentSubStatPool.Contains(SubPair.Key) ||
				!EquipmentStatMaxima.Contains(SubPair.Key))
			{
				AddIssue(
					Issues,
					Path,
					Pair.Key,
					FString::Printf(
						TEXT("sub_stats.%s"), *SubPair.Key),
						TEXT("Primary/sub overlap, unknown stat, or missing maximum"));
			}
			SeenStats.Add(SubPair.Key);
			HiddenCount += SubPair.Value.bInitiallyHidden && SubPair.Value.Tiers.Num() == 0 ? 1 : 0;
			for (const FString& Tier : SubPair.Value.Tiers)
			{
				if (!EquipmentTierPercents.Contains(Tier))
				{
					AddIssue(
						Issues,
						Path,
						Pair.Key,
						FString::Printf(TEXT("sub_stats.%s.tiers"), *SubPair.Key), TEXT("Unknown tier"));
				}
			}
		}
		if (HiddenCount > 1)
		{
			AddIssue(Issues, Path, Pair.Key, TEXT("sub_stats"), TEXT("More than one currently hidden sub-stat"));
		}
		if (!Equipment.SuitId.IsEmpty())
		{
			const FSCSuitDefinition* Suit = FindSuit(Equipment.SuitId);
			if (Suit == nullptr || Suit->Circle != Slot->Circle)
			{
				AddIssue(Issues, Path, Pair.Key, TEXT("suit_id"), TEXT("Dangling suit reference or circle mismatch"));
			}
		}
		if (Equipment.EnhanceTable != TEXT("A") && Equipment.EnhanceTable != TEXT("B"))
		{
			AddIssue(Issues, Path, Pair.Key, TEXT("enhance_table"), TEXT("Unknown enhancement table"));
		}
	}

	for (int32 Up = 0; Up <= 6; ++Up)
	{
		for (int32 Down = 0; Down <= 6; ++Down)
		{
			FSCNatureDefinition Unused;
			if (!FindNature(Up, Down, Unused))
			{
				AddIssue(
					Issues,
					TEXT("data/data_tables/nature_table.json"),
						FString::Printf(TEXT("%d,%d"), Up, Down), TEXT("table"), TEXT("Missing nature combination"));
			}
		}
	}
	if (AscensionInterval <= 0 || !FMath::IsFinite(AscensionExperienceMultiplierStep) ||
		AscensionExperienceMultiplierStep < 0.0)
	{
		AddIssue(
			Issues,
			TEXT("data/data_assets/progression/ascension_phases.json"),
				TEXT("ascension"),
					TEXT("interval/exp_multiplier_step"), TEXT("Invalid ascension interval or experience multiplier"));
	}
	for (int32 Phase = 0; Phase <= HighestRequiredAscension; ++Phase)
	{
		if (FindAscensionPhase(Phase) == nullptr)
		{
			AddIssue(
				Issues,
				TEXT("data/data_assets/progression/ascension_phases.json"),
					FString::FromInt(Phase),
					TEXT("phases"), TEXT("Missing ascension phase"));
		}
	}
	if (AptitudeBaseline < 1.0 || AptitudeBaseline > 100.0 || EffortTotalCap < 0 || EffortStatCap <= 0 ||
		!FMath::IsFinite(EffortBonusAtCap) || EffortBonusAtCap < 0.0 || !FMath::IsFinite(StoreRatio) ||
		StoreRatio < 0.0 || StoreRatio > 1.0)
	{
		AddIssue(
			Issues,
			TEXT("data/data_assets/progression"),
				TEXT("progression"), TEXT("aptitude/effort/store_ratio"), TEXT("Invalid progression configuration"));
	}
	return Issues;
}
