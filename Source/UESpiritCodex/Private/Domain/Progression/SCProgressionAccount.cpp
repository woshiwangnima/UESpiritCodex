#include "Domain/Progression/SCProgressionAccount.h"

#include "Domain/Progression/SCProgressionTypes.h"

namespace
{
	bool CheckedAdd(int64 Left, int64 Right, int64& OutValue)
	{
		if ((Right > 0 && Left > MAX_int64 - Right) || (Right < 0 && Left < MIN_int64 - Right))
		{
			return false;
		}
		OutValue = Left + Right;
		return true;
	}

	FSCExperienceApplyResult ExperienceFailure(
		const FString& CharacterId, ESCProgressionError Error, const FString& Message)
	{
		FSCExperienceApplyResult Result;
		Result.CharacterId = CharacterId;
		Result.Result = FSCProgressionResult::Failure(Error, Message);
		return Result;
	}

	FSCAscensionResult AscensionFailure(ESCProgressionError Error, const FString& Message)
	{
		FSCAscensionResult Result;
		Result.Result = FSCProgressionResult::Failure(Error, Message);
		return Result;
	}

	FSCEquipmentEnhancementResult EnhancementFailure(ESCProgressionError Error, const FString& Message)
	{
		FSCEquipmentEnhancementResult Result;
		Result.Result = FSCProgressionResult::Failure(Error, Message);
		return Result;
	}
} // namespace

FSCProgressionResult FSCProgressionResult::Success()
{
	return FSCProgressionResult();
}

FSCProgressionResult FSCProgressionResult::Failure(ESCProgressionError InError, FString InMessage)
{
	FSCProgressionResult Result;
	Result.Error = InError;
	Result.Message = MoveTemp(InMessage);
	return Result;
}

bool FSCProgressionAccount::Initialize(const FSCProgressionDefinitionCatalog& InDefinitions, FString& OutError)
{
	const TArray<FSCDefinitionIssue> Issues = InDefinitions.Validate();
	if (!Issues.IsEmpty())
	{
		OutError = Issues[0].ToString();
		return false;
	}
	TArray<FString> CurveErrors;
	FSCExperienceCurveLibrary CandidateCurves;
	if (!CandidateCurves.Compile(InDefinitions.ExperienceCurves, CurveErrors))
	{
		OutError = CurveErrors[0];
		return false;
	}
	Definitions = InDefinitions;
	Curves = MoveTemp(CandidateCurves);
	Characters.Reset();
	Equipment.Reset();
	Materials.Reset();
	Credits = 0;
	StoredExperience = 0;
	return true;
}

FSCProgressionResult FSCProgressionAccount::AddCharacter(const FString& TemplateId, const FString& CharacterId)
{
	const FSCCharacterDefinition* Template = Definitions.FindCharacter(TemplateId);
	if (Template == nullptr)
	{
		return FSCProgressionResult::Failure(
			ESCProgressionError::InvalidDefinitions,
			FString::Printf(TEXT("Unknown character template: %s"), *TemplateId));
	}
	const FString NewId = CharacterId.IsEmpty() ? TemplateId : CharacterId;
	if (NewId.IsEmpty() || Characters.Contains(NewId))
	{
		return FSCProgressionResult::Failure(
			ESCProgressionError::DuplicateCharacter,
			FString::Printf(TEXT("Duplicate or empty character ID: %s"), *NewId));
	}
	FSCCharacterProgressionState Character;
	Character.CharacterId = NewId;
	Character.TemplateId = TemplateId;
	for (const FString& Stat : SCProgression::BasicStats())
	{
		Character.Aptitude.Add(Stat, FMath::TruncToInt(Definitions.AptitudeBaseline));
		Character.Nature.Add(Stat, TEXT("Neutral"));
		Character.Effort.Add(Stat, 0);
	}
	Characters.Add(NewId, MoveTemp(Character));
	return FSCProgressionResult::Success();
}

FSCProgressionResult FSCProgressionAccount::StoreEquipment(const FSCEquipmentProgressionState& InEquipment)
{
	if (InEquipment.UniqueId.IsEmpty() || Equipment.Contains(InEquipment.UniqueId))
	{
		return FSCProgressionResult::Failure(
			ESCProgressionError::DuplicateEquipment,
			FString::Printf(TEXT("Duplicate or empty equipment ID: %s"), *InEquipment.UniqueId));
	}
	const FSCEquipmentQualityDefinition* Quality = Definitions.FindEquipmentQuality(InEquipment.Quality);
	const FSCEquipmentSlotDefinition* Slot = Definitions.FindEquipmentSlot(InEquipment.Slot);
	if (Quality == nullptr || Slot == nullptr || InEquipment.TotalExperience < 0)
	{
		return FSCProgressionResult::Failure(
			ESCProgressionError::InvalidState,
			FString::Printf(TEXT("Invalid quality, slot, or experience: %s"), *InEquipment.UniqueId));
	}
	if (InEquipment.PrimaryStats.Num() != Slot->PrimaryCount || InEquipment.SubStats.Num() != Quality->SubStatCount)
	{
		return FSCProgressionResult::Failure(
			ESCProgressionError::InvalidState,
			FString::Printf(TEXT("Wrong primary/sub-stat count: %s"), *InEquipment.UniqueId));
	}
	TSet<FString> Seen;
	for (const FString& Stat : InEquipment.PrimaryStats)
	{
		if (Seen.Contains(Stat) || !Slot->PrimaryPool.Contains(Stat))
		{
			return FSCProgressionResult::Failure(
				ESCProgressionError::InvalidState,
				FString::Printf(TEXT("Invalid primary stat %s: %s"), *Stat, *InEquipment.UniqueId));
		}
		Seen.Add(Stat);
	}
	for (const TPair<FString, FSCSubStatDefinition>& Pair : InEquipment.SubStats)
	{
		if (Seen.Contains(Pair.Key) || !Definitions.EquipmentSubStatPool.Contains(Pair.Key))
		{
			return FSCProgressionResult::Failure(
				ESCProgressionError::InvalidState,
				FString::Printf(TEXT("Invalid sub-stat %s: %s"), *Pair.Key, *InEquipment.UniqueId));
		}
		Seen.Add(Pair.Key);
	}
	if (!InEquipment.SuitId.IsEmpty())
	{
		const FSCSuitDefinition* Suit = Definitions.FindSuit(InEquipment.SuitId);
		if (Suit == nullptr || Suit->Circle != Slot->Circle)
		{
			return FSCProgressionResult::Failure(
				ESCProgressionError::InvalidState,
				FString::Printf(TEXT("Invalid suit or circle: %s"), *InEquipment.UniqueId));
		}
	}
	Equipment.Add(InEquipment.UniqueId, InEquipment);
	return FSCProgressionResult::Success();
}

FSCProgressionResult FSCProgressionAccount::StoreEquipmentFixture(const FString& UniqueId)
{
	const FSCEquipmentDefinition* Fixture = Definitions.FindEquipmentFixture(UniqueId);
	if (Fixture == nullptr)
	{
		return FSCProgressionResult::Failure(
			ESCProgressionError::UnknownEquipment,
			FString::Printf(TEXT("Unknown source equipment fixture: %s"), *UniqueId));
	}
	FSCEquipmentProgressionState State;
	State.UniqueId = Fixture->UniqueId;
	State.Slot = Fixture->Slot;
	State.SuitId = Fixture->SuitId;
	State.Quality = Fixture->Quality;
	State.TotalExperience = Fixture->TotalExperience;
	State.PrimaryStats = Fixture->PrimaryStats;
	State.SubStats = Fixture->SubStats;
	State.EnhanceTable = Fixture->EnhanceTable;
	return StoreEquipment(State);
}

FSCCharacterProgressionState* FSCProgressionAccount::FindCharacter(const FString& CharacterId)
{
	return Characters.Find(CharacterId);
}

const FSCCharacterProgressionState* FSCProgressionAccount::FindCharacter(const FString& CharacterId) const
{
	return Characters.Find(CharacterId);
}

FSCEquipmentProgressionState* FSCProgressionAccount::FindEquipment(const FString& UniqueId)
{
	return Equipment.Find(UniqueId);
}

const FSCEquipmentProgressionState* FSCProgressionAccount::FindEquipment(const FString& UniqueId) const
{
	return Equipment.Find(UniqueId);
}

FSCProgressionResult FSCProgressionAccount::GrantCredits(int64 Amount)
{
	int64 NewValue = 0;
	if (Amount <= 0 || !CheckedAdd(Credits, Amount, NewValue))
	{
		return FSCProgressionResult::Failure(
			ESCProgressionError::InvalidAmount, TEXT("Credit grant must be positive and representable"));
	}
	Credits = NewValue;
	return FSCProgressionResult::Success();
}

FSCProgressionResult FSCProgressionAccount::GrantStoredExperience(int64 Amount)
{
	int64 NewValue = 0;
	if (Amount <= 0 || !CheckedAdd(StoredExperience, Amount, NewValue))
	{
		return FSCProgressionResult::Failure(
			ESCProgressionError::InvalidAmount, TEXT("Stored experience grant must be positive and representable"));
	}
	StoredExperience = NewValue;
	return FSCProgressionResult::Success();
}

FSCProgressionResult FSCProgressionAccount::GrantMaterial(const FString& MaterialId, int32 Amount)
{
	if (MaterialId.IsEmpty() || Amount <= 0)
	{
		return FSCProgressionResult::Failure(
			ESCProgressionError::InvalidAmount, TEXT("Material grant requires an ID and positive amount"));
	}
	const int32 Current = Materials.FindRef(MaterialId);
	if (Current > MAX_int32 - Amount)
	{
		return FSCProgressionResult::Failure(ESCProgressionError::NumericOverflow, TEXT("Material balance overflow"));
	}
	Materials.Add(MaterialId, Current + Amount);
	return FSCProgressionResult::Success();
}

int32 FSCProgressionAccount::GetMaterialCount(const FString& MaterialId) const
{
	return Materials.FindRef(MaterialId);
}

int32 FSCProgressionAccount::LevelCap(const FString& CharacterId) const
{
	const FSCCharacterProgressionState* Character = FindCharacter(CharacterId);
	if (Character == nullptr)
	{
		return 0;
	}
	const FSCCharacterDefinition* Template = Definitions.FindCharacter(Character->TemplateId);
	if (Template == nullptr || Definitions.AscensionInterval <= 0)
	{
		return 0;
	}
	return FMath::Min((Character->Ascension + 1) * Definitions.AscensionInterval - 1, Template->MaxLevel);
}

FSCExperienceCurveQuery FSCProgressionAccount::CharacterExperienceRequired(const FString& CharacterId) const
{
	const FSCCharacterProgressionState* Character = FindCharacter(CharacterId);
	if (Character == nullptr)
	{
		return Curves.UnknownCurve(FString(), 0);
	}
	const FSCCharacterDefinition* Template = Definitions.FindCharacter(Character->TemplateId);
	if (Template == nullptr)
	{
		return Curves.UnknownCurve(Character->TemplateId, Character->Level);
	}
	const FSCExperienceCurve* Curve = Curves.Find(Template->ExperienceCurveKey);
	if (Curve == nullptr)
	{
		return Curves.UnknownCurve(Template->ExperienceCurveKey, Character->Level);
	}
	FSCExperienceCurveQuery Query = Curve->ExperienceRequired(Character->Level);
	if (!Query.IsOk() || (Character->Level + 1) % Definitions.AscensionInterval != 0)
	{
		return Query;
	}
	const int32 Stage = (Character->Level + 1) / Definitions.AscensionInterval;
	Query.Value = SCProgression::RoundHalfAwayFromZero(
		static_cast<double>(Query.Value) * (1.0 + Definitions.AscensionExperienceMultiplierStep * Stage));
	return Query;
}

bool FSCProgressionAccount::IsAtMaxLevel(const FString& CharacterId) const
{
	const FSCCharacterProgressionState* Character = FindCharacter(CharacterId);
	const FSCCharacterDefinition* Template =
		Character != nullptr ? Definitions.FindCharacter(Character->TemplateId) : nullptr;
	return Character != nullptr && Template != nullptr && Character->Level >= Template->MaxLevel;
}

bool FSCProgressionAccount::IsAtCap(const FString& CharacterId) const
{
	const FSCCharacterProgressionState* Character = FindCharacter(CharacterId);
	if (Character == nullptr || Character->Level < LevelCap(CharacterId))
	{
		return false;
	}
	if (IsAtMaxLevel(CharacterId))
	{
		return true;
	}
	const FSCExperienceCurveQuery Required = CharacterExperienceRequired(CharacterId);
	return Required.IsOk() && Character->Experience >= Required.Value;
}

FSCProgressionResult FSCProgressionAccount::ValidateCharacterForExperience(
	const FSCCharacterProgressionState& Character) const
{
	const FSCCharacterDefinition* Template = Definitions.FindCharacter(Character.TemplateId);
	if (Template == nullptr || Curves.Find(Template->ExperienceCurveKey) == nullptr)
	{
		return FSCProgressionResult::Failure(
			ESCProgressionError::CurveUnavailable,
			FString::Printf(TEXT("Missing template or curve: %s"), *Character.CharacterId));
	}
	if (Character.Level < 1 || Character.Level > Template->MaxLevel || Character.Experience < 0 ||
		Character.Ascension < 0 || Character.Level > LevelCap(Character.CharacterId))
	{
		return FSCProgressionResult::Failure(
			ESCProgressionError::LevelOutOfRange,
			FString::Printf(TEXT("Invalid level/experience/ascension state: %s"), *Character.CharacterId));
	}
	return FSCProgressionResult::Success();
}

FSCExperienceApplyResult FSCProgressionAccount::ApplyExperience(const FString& CharacterId, int64 Amount)
{
	const FSCCharacterProgressionState* Character = FindCharacter(CharacterId);
	if (Character == nullptr)
	{
		return ExperienceFailure(
			CharacterId,
			ESCProgressionError::UnknownCharacter,
			FString::Printf(TEXT("Unknown character: %s"), *CharacterId));
	}
	if (Amount < 0)
	{
		return ExperienceFailure(
			CharacterId, ESCProgressionError::InvalidAmount, TEXT("Experience must be non-negative"));
	}
	const FSCProgressionResult Validation = ValidateCharacterForExperience(*Character);
	if (!Validation.IsSuccess())
	{
		return ExperienceFailure(CharacterId, Validation.Error, Validation.Message);
	}
	return ApplyExperienceInPlace(CharacterId, Amount);
}

FSCExperienceApplyResult FSCProgressionAccount::ApplyExperienceInPlace(const FString& CharacterId, int64 Amount)
{
	FSCCharacterProgressionState& Character = Characters.FindChecked(CharacterId);
	const FSCCharacterDefinition& Template = Definitions.Characters.FindChecked(Character.TemplateId);
	FSCExperienceApplyResult Result;
	Result.Result = FSCProgressionResult::Success();
	Result.CharacterId = CharacterId;
	Result.FromLevel = Character.Level;
	Result.ToLevel = Character.Level;
	if (Amount == 0)
	{
		Result.bAtAscensionCap = IsAtCap(CharacterId);
		Result.bAtMaxLevel = IsAtMaxLevel(CharacterId);
		return Result;
	}
	if (Character.Level >= Template.MaxLevel)
	{
		Result.Leftover = Amount;
		Result.bAtMaxLevel = true;
		return Result;
	}

	int64 Remaining = Amount;
	while (Remaining > 0 && Character.Level < Template.MaxLevel)
	{
		const FSCExperienceCurveQuery Required = CharacterExperienceRequired(CharacterId);
		if (!Required.IsOk() || Required.Value <= 0)
		{
			return ExperienceFailure(CharacterId, ESCProgressionError::CurveUnavailable, Required.Describe());
		}
		const int64 Need = FMath::Max<int64>(0, Required.Value - Character.Experience);
		if (Remaining < Need)
		{
			Character.Experience += Remaining;
			Result.ExperienceGained += Remaining;
			Remaining = 0;
			break;
		}
		Remaining -= Need;
		Result.ExperienceGained += Need;
		if (Character.Level == LevelCap(CharacterId))
		{
			Character.Experience = Required.Value;
			break;
		}
		Character.Experience = 0;
		++Character.Level;
		++Result.LevelsGained;
	}
	Result.ToLevel = Character.Level;
	if (Character.Level >= Template.MaxLevel)
	{
		Result.Leftover = Remaining;
		Result.bAtMaxLevel = true;
	}
	else if (IsAtCap(CharacterId))
	{
		Result.Leftover = Remaining;
		Result.bAtAscensionCap = LevelCap(CharacterId) < Template.MaxLevel;
	}
	return Result;
}

FSCBattleExperienceResult FSCProgressionAccount::SettleBattleExperience(const TArray<FString>& Party, int64 Amount)
{
	if (Amount < 0)
	{
		FSCBattleExperienceResult Failure;
		Failure.Result = FSCProgressionResult::Failure(
			ESCProgressionError::InvalidAmount, TEXT("Battle experience must be non-negative"));
		return Failure;
	}
	FSCProgressionAccount Candidate = *this;
	FSCBattleExperienceResult Result = Candidate.SettleBattleExperienceInPlace(Party, Amount);
	if (Result.Result.IsSuccess())
	{
		*this = MoveTemp(Candidate);
	}
	return Result;
}

FSCBattleExperienceResult FSCProgressionAccount::SettleBattleExperienceInPlace(
	const TArray<FString>& Party, int64 Amount)
{
	FSCBattleExperienceResult Report;
	Report.Result = FSCProgressionResult::Success();
	Report.BattleExperience = Amount;
	Report.StoreRatio = Definitions.StoreRatio;
	int64 Pool = 0;
	for (const FString& CharacterId : Party)
	{
		if (FindCharacter(CharacterId) == nullptr)
		{
			continue;
		}
		FSCExperienceApplyResult Applied = ApplyExperienceInPlace(CharacterId, Amount);
		if (!Applied.Result.IsSuccess())
		{
			Report.Result = Applied.Result;
			return Report;
		}
		Applied.Overflow =
			SCProgression::RoundHalfAwayFromZero(static_cast<double>(Applied.Leftover) * Definitions.StoreRatio);
		Applied.Leftover = 0;
		if (!CheckedAdd(Pool, Applied.Overflow, Pool))
		{
			Report.Result = FSCProgressionResult::Failure(
				ESCProgressionError::NumericOverflow, TEXT("Battle overflow pool overflow"));
			return Report;
		}
		Report.OverflowTotal = Pool;
		Report.Characters.Add(MoveTemp(Applied));
	}

	TArray<FString> Eligible;
	for (const FString& CharacterId : Party)
	{
		if (FindCharacter(CharacterId) != nullptr && !IsAtMaxLevel(CharacterId) && !IsAtCap(CharacterId))
		{
			Eligible.Add(CharacterId);
		}
	}
	while (Pool > 0 && !Eligible.IsEmpty())
	{
		const int64 Share = Pool / Eligible.Num();
		if (Share <= 0)
		{
			break;
		}
		const int64 Remainder = Pool - Share * Eligible.Num();
		TArray<FString> NextEligible;
		int64 Unused = 0;
		for (const FString& CharacterId : Eligible)
		{
			FSCExperienceApplyResult Applied = ApplyExperienceInPlace(CharacterId, Share);
			if (!Applied.Result.IsSuccess())
			{
				Report.Result = Applied.Result;
				return Report;
			}
			if (!CheckedAdd(Report.ProxyDistributed, Applied.ExperienceGained, Report.ProxyDistributed) ||
				!CheckedAdd(Unused, Applied.Leftover, Unused))
			{
				Report.Result = FSCProgressionResult::Failure(
					ESCProgressionError::NumericOverflow, TEXT("Proxy experience overflow"));
				return Report;
			}
			if (!IsAtMaxLevel(CharacterId) && !IsAtCap(CharacterId))
			{
				NextEligible.Add(CharacterId);
			}
		}
		if (!CheckedAdd(Remainder, Unused, Pool))
		{
			Report.Result = FSCProgressionResult::Failure(
				ESCProgressionError::NumericOverflow, TEXT("Remaining experience overflow"));
			return Report;
		}
		Eligible = MoveTemp(NextEligible);
	}
	Report.Stored = Pool;
	if (!CheckedAdd(StoredExperience, Pool, StoredExperience))
	{
		Report.Result = FSCProgressionResult::Failure(
			ESCProgressionError::NumericOverflow, TEXT("Stored experience balance overflow"));
		return Report;
	}
	return Report;
}

FSCExperienceApplyResult FSCProgressionAccount::InjectStoredExperience(const FString& CharacterId, int64 Amount)
{
	const int64 Requested = Amount == -1 ? StoredExperience : Amount;
	if (Requested <= 0 || Requested > StoredExperience)
	{
		return ExperienceFailure(
			CharacterId,
			ESCProgressionError::InsufficientStoredExperience,
			TEXT("Requested stored experience is outside the available balance"));
	}
	if (FindCharacter(CharacterId) == nullptr)
	{
		return ExperienceFailure(
			CharacterId,
			ESCProgressionError::UnknownCharacter,
			FString::Printf(TEXT("Unknown character: %s"), *CharacterId));
	}
	if (IsAtCap(CharacterId))
	{
		return ExperienceFailure(
			CharacterId, ESCProgressionError::AscensionCapNotReady, TEXT("Character is already at the current cap"));
	}
	FSCExperienceApplyResult Applied = ApplyExperience(CharacterId, Requested);
	if (Applied.Result.IsSuccess())
	{
		StoredExperience -= Applied.ExperienceGained;
	}
	return Applied;
}

FSCAscensionResult FSCProgressionAccount::Ascend(const FString& CharacterId)
{
	FSCCharacterProgressionState* Character = FindCharacter(CharacterId);
	if (Character == nullptr)
	{
		return AscensionFailure(
			ESCProgressionError::UnknownCharacter, FString::Printf(TEXT("Unknown character: %s"), *CharacterId));
	}
	const FSCCharacterDefinition* Template = Definitions.FindCharacter(Character->TemplateId);
	const FSCAscensionPhaseDefinition* Phase = Definitions.FindAscensionPhase(Character->Ascension + 1);
	const int32 RequiredLevel = (Character->Ascension + 1) * Definitions.AscensionInterval - 1;
	if (Template == nullptr || Phase == nullptr || IsAtMaxLevel(CharacterId) || RequiredLevel >= Template->MaxLevel)
	{
		return AscensionFailure(ESCProgressionError::AscensionUnavailable, TEXT("No ascension phase is available"));
	}
	if (Character->Level != RequiredLevel || !IsAtCap(CharacterId))
	{
		return AscensionFailure(
			ESCProgressionError::AscensionCapNotReady,
			FString::Printf(TEXT("Level %d with a full experience bar is required"), RequiredLevel));
	}
	if (Credits < Phase->CreditCost)
	{
		return AscensionFailure(
			ESCProgressionError::InsufficientCredits,
			FString::Printf(TEXT("Requires %lld credits"), Phase->CreditCost));
	}
	for (const TPair<FString, int32>& Material : Phase->Materials)
	{
		if (GetMaterialCount(Material.Key) < Material.Value)
		{
			return AscensionFailure(
				ESCProgressionError::InsufficientMaterial,
				FString::Printf(TEXT("Requires %d x %s"), Material.Value, *Material.Key));
		}
	}
	for (const TPair<FString, int32>& Material : Phase->Materials)
	{
		Materials.Add(Material.Key, GetMaterialCount(Material.Key) - Material.Value);
	}
	Credits -= Phase->CreditCost;
	const int32 OldPhase = Character->Ascension;
	++Character->Ascension;
	++Character->Level;
	Character->Experience = 0;
	FSCAscensionResult Result;
	Result.Result = FSCProgressionResult::Success();
	Result.OldPhase = OldPhase;
	Result.NewPhase = Character->Ascension;
	Result.NewLevelCap = LevelCap(CharacterId);
	return Result;
}

FSCProgressionResult FSCProgressionAccount::ValidateLoadout(
	const FSCCharacterProgressionState& Character, const TMap<FString, FString>& Loadout) const
{
	TArray<FString> Slots;
	Loadout.GetKeys(Slots);
	Slots.Sort();
	TSet<FString> Seen;
	for (const FString& SlotName : Slots)
	{
		const FString& UniqueId = Loadout.FindChecked(SlotName);
		const FSCEquipmentSlotDefinition* Slot = Definitions.FindEquipmentSlot(SlotName);
		const FSCEquipmentProgressionState* Item = FindEquipment(UniqueId);
		if (Slot == nullptr || Item == nullptr)
		{
			return FSCProgressionResult::Failure(
				ESCProgressionError::InvalidSlot,
				FString::Printf(TEXT("Unknown slot or equipment: %s/%s"), *SlotName, *UniqueId));
		}
		if (Seen.Contains(UniqueId))
		{
			return FSCProgressionResult::Failure(
				ESCProgressionError::DuplicateEquippedInstance,
				FString::Printf(TEXT("Duplicate equipped instance: %s"), *UniqueId));
		}
		Seen.Add(UniqueId);
		if (Item->Slot != SlotName)
		{
			return FSCProgressionResult::Failure(
				ESCProgressionError::InvalidSlot,
				FString::Printf(TEXT("%s belongs to %s, not %s"), *UniqueId, *Item->Slot, *SlotName));
		}
		const FSCEquipmentQualityDefinition* Quality = Definitions.FindEquipmentQuality(Item->Quality);
		if (Quality == nullptr || Character.Level < Quality->MinimumWearLevel)
		{
			return FSCProgressionResult::Failure(
				ESCProgressionError::WearLevelTooLow,
				FString::Printf(
					TEXT("%s requires character level %d"),
						*UniqueId,
						Quality != nullptr ? Quality->MinimumWearLevel : 0));
		}
		if (!Item->SuitId.IsEmpty())
		{
			const FSCSuitDefinition* Suit = Definitions.FindSuit(Item->SuitId);
			if (Suit == nullptr || Suit->Circle != Slot->Circle)
			{
				return FSCProgressionResult::Failure(
					ESCProgressionError::InvalidState, FString::Printf(TEXT("Suit circle mismatch: %s"), *UniqueId));
			}
		}
	}
	return FSCProgressionResult::Success();
}

void FSCProgressionAccount::AssignEquipment(const FString& UniqueId, const FString& CharacterId)
{
	FSCEquipmentProgressionState& Item = Equipment.FindChecked(UniqueId);
	if (FSCCharacterProgressionState* Previous = FindCharacter(Item.EquippedBy))
	{
		Previous->ActiveLoadout.Remove(Item.Slot);
	}
	Item.EquippedBy = CharacterId;
	if (FSCCharacterProgressionState* Target = FindCharacter(CharacterId))
	{
		const FString Replaced = Target->ActiveLoadout.FindRef(Item.Slot);
		if (FSCEquipmentProgressionState* ReplacedItem = FindEquipment(Replaced))
		{
			ReplacedItem->EquippedBy.Reset();
		}
		Target->ActiveLoadout.Add(Item.Slot, UniqueId);
	}
}

FSCProgressionResult FSCProgressionAccount::Equip(
	const FString& CharacterId, const FString& UniqueId, const FString& Slot)
{
	FSCCharacterProgressionState* Character = FindCharacter(CharacterId);
	const FSCEquipmentProgressionState* Item = FindEquipment(UniqueId);
	if (Character == nullptr)
	{
		return FSCProgressionResult::Failure(
			ESCProgressionError::UnknownCharacter, FString::Printf(TEXT("Unknown character: %s"), *CharacterId));
	}
	if (Item == nullptr)
	{
		return FSCProgressionResult::Failure(
			ESCProgressionError::UnknownEquipment, FString::Printf(TEXT("Unknown equipment: %s"), *UniqueId));
	}
	const FString TargetSlot = Slot.IsEmpty() ? Item->Slot : Slot;
	TMap<FString, FString> Candidate = Character->ActiveLoadout;
	Candidate.Add(TargetSlot, UniqueId);
	const FSCProgressionResult Validation = ValidateLoadout(*Character, Candidate);
	if (!Validation.IsSuccess())
	{
		return Validation;
	}
	AssignEquipment(UniqueId, CharacterId);
	return FSCProgressionResult::Success();
}

FSCProgressionResult FSCProgressionAccount::Unequip(const FString& CharacterId, const FString& Slot)
{
	FSCCharacterProgressionState* Character = FindCharacter(CharacterId);
	if (Character == nullptr)
	{
		return FSCProgressionResult::Failure(
			ESCProgressionError::UnknownCharacter, FString::Printf(TEXT("Unknown character: %s"), *CharacterId));
	}
	const FString UniqueId = Character->ActiveLoadout.FindRef(Slot);
	if (UniqueId.IsEmpty() || FindEquipment(UniqueId) == nullptr)
	{
		return FSCProgressionResult::Failure(
			ESCProgressionError::EmptySlot, FString::Printf(TEXT("Slot is empty or dangling: %s"), *Slot));
	}
	AssignEquipment(UniqueId, FString());
	return FSCProgressionResult::Success();
}

int32 FSCProgressionAccount::EquipmentLevel(const FSCEquipmentProgressionState& Item) const
{
	const FSCEquipmentQualityDefinition* Quality = Definitions.FindEquipmentQuality(Item.Quality);
	const FSCExperienceCurve* Curve = Quality != nullptr ? Curves.Find(Quality->ExperienceCurveKey) : nullptr;
	if (Quality == nullptr || Curve == nullptr)
	{
		return 0;
	}
	return FMath::Clamp(static_cast<int32>(Curve->ReachableLevel(Item.TotalExperience).Value), 1, Quality->LevelCap);
}

int64 FSCProgressionAccount::MaximumEquipmentExperience(int32 QualityValue) const
{
	const FSCEquipmentQualityDefinition* Quality = Definitions.FindEquipmentQuality(QualityValue);
	const FSCExperienceCurve* Curve = Quality != nullptr ? Curves.Find(Quality->ExperienceCurveKey) : nullptr;
	return Quality != nullptr && Curve != nullptr ? Curve->TotalExperienceToLevel(Quality->LevelCap).Value : 0;
}

FSCEquipmentEnhancementResult FSCProgressionAccount::PreviewEnhancement(
	const FString& UniqueId, int64 RequestedExperience) const
{
	const FSCEquipmentProgressionState* Item = FindEquipment(UniqueId);
	if (Item == nullptr)
	{
		return EnhancementFailure(
			ESCProgressionError::UnknownEquipment, FString::Printf(TEXT("Unknown equipment: %s"), *UniqueId));
	}
	if (RequestedExperience < 0 || Item->TotalExperience < 0)
	{
		return EnhancementFailure(
			ESCProgressionError::InvalidAmount, TEXT("Enhancement experience and current total must be non-negative"));
	}
	const FSCEquipmentQualityDefinition* Quality = Definitions.FindEquipmentQuality(Item->Quality);
	if (Quality == nullptr)
	{
		return EnhancementFailure(ESCProgressionError::InvalidDefinitions, TEXT("Unknown equipment quality"));
	}
	const int64 Actual = FMath::Min(
		RequestedExperience, FMath::Max<int64>(0, MaximumEquipmentExperience(Item->Quality) - Item->TotalExperience));
	if (Actual > MAX_int64 / Item->Quality)
	{
		return EnhancementFailure(ESCProgressionError::NumericOverflow, TEXT("Enhancement gold cost overflow"));
	}
	FSCEquipmentEnhancementResult Result;
	Result.Result = FSCProgressionResult::Success();
	Result.OldLevel = EquipmentLevel(*Item);
	Result.RequestedExperience = RequestedExperience;
	Result.ActualExperience = Actual;
	Result.OverflowExperience = RequestedExperience - Actual;
	Result.GoldCost = Actual * Item->Quality;
	FSCEquipmentProgressionState Candidate = *Item;
	Candidate.TotalExperience += Actual;
	Result.NewLevel = EquipmentLevel(Candidate);
	for (int32 Prime : Definitions.EquipmentPrimeLevels)
	{
		Result.EnhancementCount += Prime > Result.OldLevel && Prime <= Result.NewLevel ? 1 : 0;
	}
	return Result;
}

FSCEquipmentEnhancementResult FSCProgressionAccount::EnhanceEquipment(
	const FString& UniqueId, int64 RequestedExperience, ISCProgressionRandomSource& RandomSource)
{
	FSCProgressionAccount Candidate = *this;
	FSCEquipmentEnhancementResult Result =
		Candidate.EnhanceEquipmentInPlace(UniqueId, RequestedExperience, RandomSource);
	if (Result.Result.IsSuccess())
	{
		*this = MoveTemp(Candidate);
	}
	return Result;
}

FSCEquipmentEnhancementResult FSCProgressionAccount::EnhanceEquipmentInPlace(
	const FString& UniqueId, int64 RequestedExperience, ISCProgressionRandomSource& RandomSource)
{
	FSCEquipmentEnhancementResult Result = PreviewEnhancement(UniqueId, RequestedExperience);
	if (!Result.Result.IsSuccess())
	{
		return Result;
	}
	if (Credits < Result.GoldCost)
	{
		Result.Result = FSCProgressionResult::Failure(
			ESCProgressionError::InsufficientCredits, FString::Printf(TEXT("Requires %lld credits"), Result.GoldCost));
		return Result;
	}
	Credits -= Result.GoldCost;
	FSCEquipmentProgressionState& Item = Equipment.FindChecked(UniqueId);
	Item.TotalExperience += Result.ActualExperience;

	for (int32 Count = 0; Count < Result.EnhancementCount; ++Count)
	{
		TArray<FString> Hidden;
		TArray<FString> Visible;
		Item.SubStats.GetKeys(Visible);
		Visible.Sort();
		for (const FString& Stat : Visible)
		{
			const FSCSubStatDefinition& Detail = Item.SubStats.FindChecked(Stat);
			if (Detail.bInitiallyHidden && Detail.Tiers.IsEmpty())
			{
				Hidden.Add(Stat);
			}
		}
		if (!Hidden.IsEmpty())
		{
			const int32 Selected = RandomSource.NextIndex(Hidden.Num());
			if (Selected < 0 || Selected >= Hidden.Num())
			{
				Result.Result = FSCProgressionResult::Failure(
					ESCProgressionError::InvalidState, TEXT("Random source returned an out-of-range hidden index"));
				return Result;
			}
			FSCSubStatDefinition& Detail = Item.SubStats.FindChecked(Hidden[Selected]);
			Detail.Tiers = {TEXT("High") };
			Detail.bInitiallyHidden = false;
			continue;
		}
		if (Visible.IsEmpty())
		{
			break;
		}
		const int32 Selected = RandomSource.NextIndex(Visible.Num());
		if (Selected < 0 || Selected >= Visible.Num())
		{
			Result.Result = FSCProgressionResult::Failure(
				ESCProgressionError::InvalidState, TEXT("Random source returned an out-of-range visible index"));
			return Result;
		}
		const TMap<FString, double>& Weights =
			Item.EnhanceTable == TEXT("B") ? Definitions.EquipmentTierTableB : Definitions.EquipmentTierTableA;
		double TotalWeight = 0.0;
		for (const TPair<FString, double>& Pair : Weights)
		{
			TotalWeight += Pair.Value;
		}
		double Roll = RandomSource.NextUnit() * TotalWeight;
		if (!FMath::IsFinite(Roll) || Roll < 0.0 || Roll >= TotalWeight)
		{
			Result.Result = FSCProgressionResult::Failure(
				ESCProgressionError::InvalidState, TEXT("Random source returned a value outside [0,1)"));
			return Result;
		}
		FString Picked = TEXT("High");
		for (const FString& Tier : {FString(TEXT("Low")), FString(TEXT("Medium")), FString(TEXT("High"))})
		{
			Roll -= Weights.FindChecked(Tier);
			if (Roll <= 0.0)
			{
				Picked = Tier;
				break;
			}
		}
		Item.SubStats.FindChecked(Visible[Selected]).Tiers.Add(Picked);
	}
	return Result;
}
