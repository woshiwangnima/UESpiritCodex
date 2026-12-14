#pragma once

#include "Domain/Progression/SCProgressionAccount.h"

struct FSCFormationSnapshot
{
	FString Title;
	TArray<FString> Slots;
	int32 Active = 0;
};

struct FSCPartySnapshot
{
	TArray<FSCFormationSnapshot> Teams;
	int32 Deployed = 0;
	int32 Unlocked = 1;
};

struct FSCRecruitSnapshot
{
	FSCCharacterProgressionState Character;
	int32 SpecificLifeblood = 0;
};

struct FSCPartyInventorySnapshot
{
	TArray<FSCEquipmentProgressionState> Equipment;
	TMap<FString, int32> Materials;
	int64 Credits = 0;
	int64 StoredExperience = 0;
	int32 ResonanceLifeblood = 0;
};

struct FSCBindingPreview
{
	FSCProgressionResult Result;
	FString PreviousOwner;
	FString PreviousItem;

  private:
	friend class FSCPartyLoadout;
	FGuid Revision;
	FString Character, Slot, Item;
};

class FSCPartyLoadout
{
  public:
	bool NewProfile(const FSCProgressionDefinitionCatalog& Definitions, FString& Error);
	FSCProgressionResult Recruit(const FString& Template, const FString& Instance, FRandomStream& Random);
	FSCProgressionResult Store(const FSCEquipmentProgressionState& Item);
	FSCProgressionResult GrantMaterial(const FString& Id, int32 Count);
	FSCBindingPreview PreviewBinding(const FString& Character, const FString& Slot, const FString& Item) const;
	FSCProgressionResult CommitBinding(const FSCBindingPreview& Preview);
	FSCPartySnapshot ReadParty() const
	{
		return Party;
	}
	TArray<FSCRecruitSnapshot> ReadRoster() const;
	FSCPartyInventorySnapshot ReadInventory() const;
	const FSCProgressionAccount& ReadProgression() const
	{
		return Account;
	}
	bool CreateTeam();
	bool RenameTeam(int32 Team, FString Name);
	bool RemoveTeam(int32 Team);
	bool Deploy(int32 Team);
	bool RaiseSlotCap(int32 Count);
	bool Assign(int32 Team, int32 Slot, const FString& Character);
	bool Clear(int32 Team, int32 Slot);
	bool SwapSlots(int32 Team, int32 A, int32 B);
	bool SelectActive(int32 Team, int32 Slot);

  private:
	bool ValidSlot(int32 Team, int32 Slot) const;
	FSCProgressionAccount Account;
	FSCPartySnapshot Party;
	TArray<FString> RosterIds, ItemIds, MaterialIds;
	TMap<FString, int32> Specific;
	int32 Resonance = 0;
	FGuid Revision;
};
