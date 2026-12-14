#pragma once

#include "Enums/Progression/SCProgressionAccountEnums.h"

#include "CoreMinimal.h"
#include "Data/Definitions/SCProgressionDefinitions.h"
#include "Domain/Progression/SCExperienceCurve.h"

struct FSCProgressionResult
{
	ESCProgressionError Error = ESCProgressionError::None;
	FString Message;

	bool IsSuccess() const
	{
		return Error == ESCProgressionError::None;
	}
	static FSCProgressionResult Success();
	static FSCProgressionResult Failure(ESCProgressionError InError, FString InMessage);
};

struct FSCCharacterProgressionState
{
	FString CharacterId;
	FString TemplateId;
	int32 Level = 1;
	int64 Experience = 0;
	int32 Ascension = 0;
	TMap<FString, int32> Aptitude;
	TMap<FString, FString> Nature;
	TMap<FString, int32> Effort;
	TMap<FString, FString> ActiveLoadout;
};

struct FSCEquipmentProgressionState
{
	FString UniqueId;
	FString EquippedBy;
	FString Slot;
	FString SuitId;
	int32 Quality = 0;
	int64 TotalExperience = 0;
	TArray<FString> PrimaryStats;
	TMap<FString, FSCSubStatDefinition> SubStats;
	FString EnhanceTable;
};

struct FSCExperienceApplyResult
{
	FSCProgressionResult Result;
	FString CharacterId;
	int32 FromLevel = 0;
	int32 ToLevel = 0;
	int64 ExperienceGained = 0;
	int32 LevelsGained = 0;
	int64 Leftover = 0;
	int64 Overflow = 0;
	bool bAtAscensionCap = false;
	bool bAtMaxLevel = false;
};

struct FSCBattleExperienceResult
{
	FSCProgressionResult Result;
	int64 BattleExperience = 0;
	double StoreRatio = 0.0;
	int64 OverflowTotal = 0;
	int64 ProxyDistributed = 0;
	int64 Stored = 0;
	TArray<FSCExperienceApplyResult> Characters;
};

struct FSCAscensionResult
{
	FSCProgressionResult Result;
	int32 OldPhase = 0;
	int32 NewPhase = 0;
	int32 NewLevelCap = 0;
};

struct FSCEquipmentEnhancementResult
{
	FSCProgressionResult Result;
	int32 OldLevel = 0;
	int32 NewLevel = 0;
	int64 RequestedExperience = 0;
	int64 ActualExperience = 0;
	int64 OverflowExperience = 0;
	int64 GoldCost = 0;
	int32 EnhancementCount = 0;
};

/** Domain RNG port. Implementations must return [0,1) and [0,ExclusiveMax). */
class ISCProgressionRandomSource
{
  public:
	virtual ~ISCProgressionRandomSource() = default;
	virtual double NextUnit() = 0;
	virtual int32 NextIndex(int32 ExclusiveMax) = 0;
};

/** Owns mutable character/equipment instances and is their sole settlement writer. */
class FSCProgressionAccount
{
  public:
	bool Initialize(const FSCProgressionDefinitionCatalog& InDefinitions, FString& OutError);

	FSCProgressionResult AddCharacter(const FString& TemplateId, const FString& CharacterId = FString());
	FSCProgressionResult StoreEquipment(const FSCEquipmentProgressionState& Equipment);
	FSCProgressionResult StoreEquipmentFixture(const FString& UniqueId);

	FSCCharacterProgressionState* FindCharacter(const FString& CharacterId);
	const FSCCharacterProgressionState* FindCharacter(const FString& CharacterId) const;
	FSCEquipmentProgressionState* FindEquipment(const FString& UniqueId);
	const FSCEquipmentProgressionState* FindEquipment(const FString& UniqueId) const;

	FSCProgressionResult GrantCredits(int64 Amount);
	FSCProgressionResult GrantStoredExperience(int64 Amount);
	FSCProgressionResult GrantMaterial(const FString& MaterialId, int32 Amount);
	int64 GetCredits() const
	{
		return Credits;
	}
	int64 GetStoredExperience() const
	{
		return StoredExperience;
	}
	int32 GetMaterialCount(const FString& MaterialId) const;

	int32 LevelCap(const FString& CharacterId) const;
	bool IsAtCap(const FString& CharacterId) const;
	bool IsAtMaxLevel(const FString& CharacterId) const;
	FSCExperienceCurveQuery CharacterExperienceRequired(const FString& CharacterId) const;
	FSCExperienceApplyResult ApplyExperience(const FString& CharacterId, int64 Amount);
	FSCBattleExperienceResult SettleBattleExperience(const TArray<FString>& Party, int64 Amount);
	FSCExperienceApplyResult InjectStoredExperience(const FString& CharacterId, int64 Amount = -1);
	FSCAscensionResult Ascend(const FString& CharacterId);

	FSCProgressionResult Equip(const FString& CharacterId, const FString& UniqueId, const FString& Slot = FString());
	FSCProgressionResult Unequip(const FString& CharacterId, const FString& Slot);
	FSCEquipmentEnhancementResult PreviewEnhancement(const FString& UniqueId, int64 RequestedExperience) const;
	FSCEquipmentEnhancementResult EnhanceEquipment(
		const FString& UniqueId, int64 RequestedExperience, ISCProgressionRandomSource& RandomSource);
	int32 EquipmentLevel(const FSCEquipmentProgressionState& Equipment) const;

	const FSCProgressionDefinitionCatalog& GetDefinitions() const
	{
		return Definitions;
	}
	const FSCExperienceCurveLibrary& GetCurves() const
	{
		return Curves;
	}

  private:
	FSCExperienceApplyResult ApplyExperienceInPlace(const FString& CharacterId, int64 Amount);
	FSCBattleExperienceResult SettleBattleExperienceInPlace(const TArray<FString>& Party, int64 Amount);
	FSCEquipmentEnhancementResult EnhanceEquipmentInPlace(
		const FString& UniqueId, int64 RequestedExperience, ISCProgressionRandomSource& RandomSource);
	FSCProgressionResult ValidateLoadout(
		const FSCCharacterProgressionState& Character, const TMap<FString, FString>& Loadout) const;
	FSCProgressionResult ValidateCharacterForExperience(const FSCCharacterProgressionState& Character) const;
	void AssignEquipment(const FString& UniqueId, const FString& CharacterId);
	int64 MaximumEquipmentExperience(int32 Quality) const;

	FSCProgressionDefinitionCatalog Definitions;
	FSCExperienceCurveLibrary Curves;
	TMap<FString, FSCCharacterProgressionState> Characters;
	TMap<FString, FSCEquipmentProgressionState> Equipment;
	TMap<FString, int32> Materials;
	int64 Credits = 0;
	int64 StoredExperience = 0;
};
