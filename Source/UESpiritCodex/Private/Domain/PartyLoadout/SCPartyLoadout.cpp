#include "Domain/PartyLoadout/SCPartyLoadout.h"
#include "Domain/Progression/SCProgressionTypes.h"

bool FSCPartyLoadout::NewProfile(const FSCProgressionDefinitionCatalog& Definitions, FString& Error)
{
	if (!Account.Initialize(Definitions, Error))
	{
		return false;
	}
	Party = FSCPartySnapshot();
	RosterIds.Reset();
	ItemIds.Reset();
	MaterialIds.Reset();
	Specific.Reset();
	Resonance = 0;
	Revision = FGuid::NewGuid();
	return CreateTeam();
}

FSCProgressionResult FSCPartyLoadout::Recruit(const FString& Template, const FString& Instance, FRandomStream& Random)
{
	const FString Id = Instance.IsEmpty() ? Template : Instance;
	if (const auto* Existing = Account.FindCharacter(Id))
	{
		if (Existing->TemplateId != Template)
		{
			return FSCProgressionResult::Failure(
				ESCProgressionError::DuplicateCharacter, TEXT("Instance belongs to another template"));
		}
		int32& Count = Specific.FindOrAdd(Id);
		if (Count < 6)
		{
			++Count;
		}
		else if (Resonance < MAX_int32)
		{
			++Resonance;
		}
		else
		{
			return FSCProgressionResult::Failure(ESCProgressionError::NumericOverflow, TEXT("Resonance limit"));
		}
		return FSCProgressionResult::Success();
	}
	auto Result = Account.AddCharacter(Template, Id);
	if (!Result.IsSuccess())
	{
		return Result;
	}
	auto& Character = *Account.FindCharacter(Id);
	for (const FString& Stat : SCProgression::BasicStats())
	{
		Character.Aptitude.Add(Stat, Random.RandRange(1, 100));
	}
	for (int32 Attempt = 0; Attempt <= 1000; ++Attempt)
	{
		int32 Up = 0, Down = 0;
		for (const FString& Stat : SCProgression::BasicStats())
		{
			const int32 Side = Attempt == 1000 ? 2 : Random.RandRange(0, 2);
			Character.Nature.Add(Stat, Side == 0 ? TEXT("Up") : Side == 1 ? TEXT("Down") : TEXT("Neutral"));
			Up += Side == 0;
			Down += Side == 1;
		}
		if (Up <= 3 && Down <= 3)
		{
			break;
		}
	}
	RosterIds.Add(Id);
	return Result;
}

FSCProgressionResult FSCPartyLoadout::Store(const FSCEquipmentProgressionState& Item)
{
	auto Result = Account.StoreEquipment(Item);
	if (Result.IsSuccess())
	{
		ItemIds.Add(Item.UniqueId);
	}
	return Result;
}

FSCProgressionResult FSCPartyLoadout::GrantMaterial(const FString& Id, int32 Count)
{
	if (!Revision.IsValid())
	{
		return FSCProgressionResult::Failure(ESCProgressionError::InvalidState, TEXT("No profile"));
	}
	auto Result = Account.GrantMaterial(Id, Count);
	if (Result.IsSuccess())
	{
		MaterialIds.AddUnique(Id);
	}
	return Result;
}

TArray<FSCRecruitSnapshot> FSCPartyLoadout::ReadRoster() const
{
	TArray<FSCRecruitSnapshot> Rows;
	for (const FString& Id : RosterIds)
	{
		Rows.Add(FSCRecruitSnapshot{*Account.FindCharacter(Id), Specific.FindRef(Id)});
	}
	return Rows;
}

FSCPartyInventorySnapshot FSCPartyLoadout::ReadInventory() const
{
	FSCPartyInventorySnapshot Out;
	Out.Credits = Account.GetCredits();
	Out.StoredExperience = Account.GetStoredExperience();
	Out.ResonanceLifeblood = Resonance;
	for (const FString& Id : ItemIds)
	{
		Out.Equipment.Add(*Account.FindEquipment(Id));
	}
	for (const FString& Id : MaterialIds)
	{
		Out.Materials.Add(Id, Account.GetMaterialCount(Id));
	}
	return Out;
}

FSCBindingPreview FSCPartyLoadout::PreviewBinding(
	const FString& Character, const FString& Slot, const FString& Item) const
{
	FSCBindingPreview P;
	P.Character = Character;
	P.Slot = Slot;
	P.Item = Item;
	P.Revision = Revision;
	if (const auto* Gear = Account.FindEquipment(Item))
	{
		P.PreviousOwner = Gear->EquippedBy;
		if (P.Slot.IsEmpty())
		{
			P.Slot = Gear->Slot;
		}
	}
	if (const auto* Owner = Account.FindCharacter(Character))
	{
		P.PreviousItem = Owner->ActiveLoadout.FindRef(P.Slot);
	}
	FSCProgressionAccount Candidate = Account;
	P.Result = Item.IsEmpty() ? Candidate.Unequip(Character, P.Slot) : Candidate.Equip(Character, Item, P.Slot);
	return P;
}

FSCProgressionResult FSCPartyLoadout::CommitBinding(const FSCBindingPreview& P)
{
	if (!P.Result.IsSuccess())
	{
		return P.Result;
	}
	if (!Revision.IsValid() || P.Revision != Revision)
	{
		return FSCProgressionResult::Failure(ESCProgressionError::InvalidState, TEXT("Expired equipment preview"));
	}
	auto Result = P.Item.IsEmpty() ? Account.Unequip(P.Character, P.Slot) : Account.Equip(P.Character, P.Item, P.Slot);
	if (Result.IsSuccess())
	{
		Revision = FGuid::NewGuid();
	}
	return Result;
}

bool FSCPartyLoadout::CreateTeam()
{
	if (!Revision.IsValid() || Party.Teams.Num() >= 8)
	{
		return false;
	}
	FSCFormationSnapshot Team;
	Team.Title = FString::Printf(TEXT("\u961f\u4f0d %d"), Party.Teams.Num() + 1);
	Team.Slots.SetNum(4);
	if (Party.Teams.IsValidIndex(Party.Deployed))
	{
		const auto& Old = Party.Teams[Party.Deployed];
		Team.Slots[0] = Old.Slots[Old.Active];
	}
	Party.Teams.Add(MoveTemp(Team));
	return true;
}

bool FSCPartyLoadout::RenameTeam(int32 Team, FString Name)
{
	Name.TrimStartAndEndInline();
	if (!Party.Teams.IsValidIndex(Team) || Name.IsEmpty() || Name.Len() > 16)
	{
		return false;
	}
	Party.Teams[Team].Title = MoveTemp(Name);
	return true;
}

bool FSCPartyLoadout::RemoveTeam(int32 Team)
{
	if (!Party.Teams.IsValidIndex(Team) || Party.Deployed == Team)
	{
		return false;
	}
	Party.Teams.RemoveAt(Team);
	if (Party.Deployed > Team)
	{
		--Party.Deployed;
	}
	return true;
}

bool FSCPartyLoadout::Deploy(int32 Team)
{
	if (!Party.Teams.IsValidIndex(Team) || Party.Teams[Team].Slots[Party.Teams[Team].Active].IsEmpty())
	{
		return false;
	}
	Party.Deployed = Team;
	return true;
}

bool FSCPartyLoadout::RaiseSlotCap(int32 Count)
{
	Count = FMath::Clamp(Count, 1, 4);
	if (!Revision.IsValid() || Count <= Party.Unlocked)
	{
		return false;
	}
	Party.Unlocked = Count;
	return true;
}

bool FSCPartyLoadout::ValidSlot(int32 Team, int32 Slot) const
{
	return Party.Teams.IsValidIndex(Team) && Slot >= 0 && Slot < Party.Unlocked;
}

bool FSCPartyLoadout::Assign(int32 Team, int32 Slot, const FString& Character)
{
	if (!ValidSlot(Team, Slot) || !Account.FindCharacter(Character))
	{
		return false;
	}
	auto& Formation = Party.Teams[Team];
	const int32 Old = Formation.Slots.Find(Character);
	if (Old != INDEX_NONE && Old != Slot)
	{
		return false;
	}
	Formation.Slots[Slot] = Character;
	if (Formation.Slots[Formation.Active].IsEmpty())
	{
		Formation.Active = Slot;
	}
	return true;
}

bool FSCPartyLoadout::SelectActive(int32 Team, int32 Slot)
{
	if (!ValidSlot(Team, Slot) || Party.Teams[Team].Slots[Slot].IsEmpty())
	{
		return false;
	}
	Party.Teams[Team].Active = Slot;
	return true;
}

bool FSCPartyLoadout::Clear(int32 Team, int32 Slot)
{
	if (!ValidSlot(Team, Slot))
	{
		return false;
	}
	auto& Formation = Party.Teams[Team];
	if (Formation.Slots[Slot].IsEmpty())
	{
		return true;
	}
	if (Formation.Active == Slot)
	{
		int32 Next = 0;
		while (Next < Party.Unlocked && (Next == Slot || Formation.Slots[Next].IsEmpty()))
		{
			++Next;
		}
		if (Next == Party.Unlocked)
		{
			return false;
		}
		Formation.Active = Next;
	}
	Formation.Slots[Slot].Reset();
	return true;
}

bool FSCPartyLoadout::SwapSlots(int32 Team, int32 A, int32 B)
{
	if (!ValidSlot(Team, A) || !ValidSlot(Team, B))
	{
		return false;
	}
	auto& Formation = Party.Teams[Team];
	Formation.Slots.Swap(A, B);
	if (Formation.Active == A)
	{
		Formation.Active = B;
	}
	else if (Formation.Active == B)
	{
		Formation.Active = A;
	}
	return true;
}
