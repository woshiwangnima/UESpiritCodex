#pragma once

#include "CoreMinimal.h"
#include "Domain/Progression/SCProgressionAccount.h"

inline TUniquePtr<FSCProgressionAccount> MakeProgressionTestAccount()
{
	TUniquePtr<FSCProgressionAccount> Account = MakeUnique<FSCProgressionAccount>();
	FString Error;
	if (!Account->Initialize(CreateImportedProgressionDefinitions(), Error))
	{
		return nullptr;
	}
	return Account;
}

inline FSCCharacterProgressionState& AddNeutralTestCharacter(
	FSCProgressionAccount& Account, const FString& CharacterId = TEXT("CH_0001"))
{
	Account.AddCharacter(CharacterId);
	FSCCharacterProgressionState& Character = *Account.FindCharacter(CharacterId);
	for (const FString& Stat : {FString(
			 TEXT("HP")),
			 FString(
				 TEXT("PATK")),
				 FString(TEXT("MATK")), FString(TEXT("PDEF")), FString(TEXT("MDEF")), FString(TEXT("SPD"))})
	{
		Character.Aptitude.Add(Stat, 50);
		Character.Nature.Add(Stat, TEXT("Neutral"));
		Character.Effort.Add(Stat, 0);
	}
	return Character;
}

class FSCScriptedProgressionRandom final : public ISCProgressionRandomSource
{
  public:
	FSCScriptedProgressionRandom(std::initializer_list<int32> InIndices, std::initializer_list<double> InUnits)
		: Indices(InIndices), Units(InUnits)
	{
	}

	virtual double NextUnit() override
	{
		return Units.IsValidIndex(UnitCursor++) ? Units[UnitCursor - 1] : 0.0;
	}

	virtual int32 NextIndex(int32 ExclusiveMax) override
	{
		(void)ExclusiveMax;
		return Indices.IsValidIndex(IndexCursor++) ? Indices[IndexCursor - 1] : 0;
	}

  private:
	TArray<int32> Indices;
	TArray<double> Units;
	int32 IndexCursor = 0;
	int32 UnitCursor = 0;
};
