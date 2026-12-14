#pragma once

#include "CoreMinimal.h"

/** A source-located validation issue. Runtime code never opens the source JSON. */
struct FSCDefinitionIssue
{
	FString SourcePath;
	FString RecordId;
	FString Field;
	FString Message;

	FString ToString() const;
};

struct FSCExperienceCurveDefinition
{
	FString CurveKey;
	FString CurveType;
	int32 MinLevel = 0;
	int32 MaxLevel = 0;
	TMap<int32, double> Points;
};

struct FSCCharacterDefinition
{
	FString CharacterId;
	FString ExperienceCurveKey;
	int32 MaxLevel = 0;
	TMap<FString, double> BaseStats;
	TMap<FString, double> GrowthPerLevel;
	TMap<FString, double> AdvancedStats;
};

struct FSCEquipmentQualityDefinition
{
	int32 Quality = 0;
	int32 MinimumWearLevel = 0;
	int32 LevelCap = 0;
	int32 SubStatCount = 0;
	double Coefficient = 0.0;
	FString ExperienceCurveKey;
};

struct FSCEquipmentSlotDefinition
{
	FString Slot;
	FString Circle;
	int32 PrimaryCount = 0;
	TArray<FString> PrimaryPool;
};

struct FSCSubStatDefinition
{
	TArray<FString> Tiers;
	bool bInitiallyHidden = false;
};

/** Imported source fixture, not a save-game record or a runtime equipment definition. */
struct FSCEquipmentDefinition
{
	FString UniqueId;
	FString Slot;
	FString SuitId;
	int32 Quality = 0;
	int64 TotalExperience = 0;
	TArray<FString> PrimaryStats;
	TMap<FString, FSCSubStatDefinition> SubStats;
	FString EnhanceTable;
};

struct FSCSuitEffectDefinition
{
	int32 Threshold = 0;
	TMap<FString, double> GrowthAttributes;
};

struct FSCSuitDefinition
{
	FString SuitId;
	FString Circle;
	TArray<FSCSuitEffectDefinition> Effects;
};

struct FSCNatureDefinition
{
	double UpPercent = 0.0;
	double DownPercent = 0.0;
};

struct FSCAscensionPhaseDefinition
{
	int32 Phase = 0;
	int64 CreditCost = 0;
	TMap<FString, double> StatBonus;
	TMap<FString, int32> Materials;
};

/**
 * Immutable, generated progression catalog. JSON parsing and source-IO live only in
 * Tools/Migration/Definitions. EquipmentFixtures are development parity inputs;
 * production accounts own their mutable equipment instances.
 */
struct FSCProgressionDefinitionCatalog
{
	int32 SchemaVersion = 1;
	FString SourceCommit;
	FString ContentDigest;

	TMap<FString, FSCExperienceCurveDefinition> ExperienceCurves;
	TMap<FString, FSCCharacterDefinition> Characters;
	TMap<int32, FSCEquipmentQualityDefinition> EquipmentQualities;
	TMap<FString, FSCEquipmentSlotDefinition> EquipmentSlots;
	TMap<FString, double> EquipmentStatMaxima;
	TMap<FString, double> EquipmentTierPercents;
	TMap<FString, double> EquipmentTierTableA;
	TMap<FString, double> EquipmentTierTableB;
	double EquipmentSubToPrimaryRatio = 0.0;
	double EquipmentLevelRatioMinimum = 0.0;
	TArray<int32> EquipmentPrimeLevels;
	TArray<FString> EquipmentSubStatPool;
	TMap<FString, FSCSuitDefinition> Suits;
	TMap<FString, FSCEquipmentDefinition> EquipmentFixtures;
	TMap<FString, FSCNatureDefinition> NatureRows;
	TMap<int32, FSCAscensionPhaseDefinition> AscensionPhases;
	int32 AscensionInterval = 0;
	double AscensionExperienceMultiplierStep = 0.0;
	double AptitudeBaseline = 0.0;
	int32 EffortTotalCap = 0;
	int32 EffortStatCap = 0;
	double EffortBonusAtCap = 0.0;
	double StoreRatio = 0.0;

	const FSCExperienceCurveDefinition* FindExperienceCurve(const FString& Key) const;
	const FSCCharacterDefinition* FindCharacter(const FString& CharacterId) const;
	const FSCEquipmentQualityDefinition* FindEquipmentQuality(int32 Quality) const;
	const FSCEquipmentSlotDefinition* FindEquipmentSlot(const FString& Slot) const;
	const FSCSuitDefinition* FindSuit(const FString& SuitId) const;
	const FSCEquipmentDefinition* FindEquipmentFixture(const FString& UniqueId) const;
	const FSCAscensionPhaseDefinition* FindAscensionPhase(int32 Phase) const;
	bool FindNature(int32 UpCount, int32 DownCount, FSCNatureDefinition& OutRow) const;

	TArray<FSCDefinitionIssue> Validate() const;
};

/** Generated at the documented source baseline by import_definitions.py. */
const TMap<FString, FSCCharacterDefinition>& GetImportedCharacterTemplates();
FSCProgressionDefinitionCatalog CreateImportedProgressionDefinitions();
