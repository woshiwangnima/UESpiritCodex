#include "Domain/TurnCombat/SCBuffDefinition.h"

#include "Algo/Sort.h"

void FSCBuffDefinitionCatalog::SetDefinitions(TArray<FSCBuffDefinition> InDefinitions)
{
	Definitions = MoveTemp(InDefinitions);
}

TArray<FString> FSCBuffDefinitionCatalog::Validate() const
{
	TArray<FString> Errors;
	TSet<FString> Seen;
	const TSet<FString> ModifierKeys = {TEXT("PATK_RATIO"),
		TEXT("MATK_RATIO"),
			TEXT("PDEF_RATIO"),
				TEXT("MDEF_RATIO"),
					TEXT("SPD_RATIO"),
						TEXT("CRIT_RATE_ADD"),
							TEXT("CRIT_DAMAGE_ADD"),
								TEXT("DAMAGE_TAKEN_RATIO"),
									TEXT("DAMAGE_DEALT_RATIO"),
										TEXT("ULTIMATE_DAMAGE_RATIO"),
											TEXT("ELEMENT_CAP_FIVE"), TEXT("ELEMENT_CAP_THREE") };
	const TSet<FString> FiveElements = {TEXT("Metal"), TEXT("Wood"), TEXT("Water"), TEXT("Fire"), TEXT("Earth") };

	if (Definitions.Num() == 0)
	{
		Errors.Add(TEXT("status_effects.statuses must be a non-empty array"));
		return Errors;
	}

	for (const FSCBuffDefinition& Definition : Definitions)
	{
		if (Definition.BuffId.IsEmpty())
		{
			Errors.Add(TEXT("status is missing status_id"));
			continue;
		}
		if (Seen.Contains(Definition.BuffId))
		{
			Errors.Add(FString::Printf(TEXT("duplicate status id: %s"), *Definition.BuffId));
			continue;
		}
		Seen.Add(Definition.BuffId);
		if (!Definition.bInfinite && Definition.DurationTurns < 1)
		{
			Errors.Add(FString::Printf(TEXT("%s: duration_turns must be >= 1"), *Definition.BuffId));
		}
		if (Definition.MaxStacks < 1)
		{
			Errors.Add(FString::Printf(TEXT("%s: max_stacks must be >= 1"), *Definition.BuffId));
		}
		if (Definition.LegacyStackMode != TEXT("stack") && Definition.LegacyStackMode != TEXT("refresh"))
		{
			Errors.Add(
				FString::Printf(TEXT("%s: invalid stack_mode %s"), *Definition.BuffId, *Definition.LegacyStackMode));
		}

		TArray<FString> Keys;
		Definition.Modifiers.GenerateKeyArray(Keys);
		Algo::Sort(Keys);
		for (const FString& Key : Keys)
		{
			bool bCapTarget = false;
			if (Key.StartsWith(TEXT("ELEMENT_CAP_FIVE_")))
			{
				bCapTarget = FiveElements.Contains(Key.RightChop(FCString::Strlen(TEXT("ELEMENT_CAP_FIVE_"))));
			}
			if (!ModifierKeys.Contains(Key) && !bCapTarget)
			{
				Errors.Add(FString::Printf(TEXT("%s: unknown modifier key %s"), *Definition.BuffId, *Key));
			}
		}
	}
	return Errors;
}

bool FSCBuffDefinitionCatalog::Has(const FString& BuffId) const
{
	return Find(BuffId) != nullptr;
}

const FSCBuffDefinition* FSCBuffDefinitionCatalog::Find(const FString& BuffId) const
{
	for (const FSCBuffDefinition& Definition : Definitions)
	{
		if (Definition.BuffId == BuffId)
		{
			return &Definition;
		}
	}
	return nullptr;
}

TArray<FString> FSCBuffDefinitionCatalog::GetOrderedIds() const
{
	TArray<FString> Result;
	Result.Reserve(Definitions.Num());
	for (const FSCBuffDefinition& Definition : Definitions)
	{
		Result.Add(Definition.BuffId);
	}
	return Result;
}

int32 FSCBuffDefinitionCatalog::GetMaxStacks(const FString& BuffId) const
{
	const FSCBuffDefinition* Definition = Find(BuffId);
	return Definition ? FMath::Max(1, Definition->MaxStacks) : 1;
}

int32 FSCBuffDefinitionCatalog::GetDuration(const FString& BuffId) const
{
	const FSCBuffDefinition* Definition = Find(BuffId);
	return Definition ? FMath::Max(1, Definition->DurationTurns) : 1;
}

double FSCBuffDefinitionCatalog::GetApplyChance(const FString& BuffId, double Fallback) const
{
	const FSCBuffDefinition* Definition = Find(BuffId);
	return Definition && Definition->ApplyChance.IsSet() ? Definition->ApplyChance.GetValue() : Fallback;
}
