#include "Domain/TurnCombat/SCShieldRules.h"

FSCShieldApplyResult FSCShieldRules::Apply(
	FSCCombatUnit& Unit,
	int32 Amount,
	int32 Turns,
	const FString& SourceKey,
	const FString& DisplayName,
	const FString& ColorKey)
{
	FSCShieldApplyResult Result;
	if (!Unit.IsAlive())
	{
		Result.Error = TEXT("target_unavailable");
		return Result;
	}
	if (Amount <= 0)
	{
		Result.Error = TEXT("invalid_amount");
		return Result;
	}

	const FString LayerKey = SourceKey.IsEmpty() ? TEXT("generic") : SourceKey;
	FSCShieldLayer Layer;
	Layer.SourceKey = LayerKey;
	Layer.DisplayName = DisplayName.IsEmpty() ? LayerKey : DisplayName;
	Layer.ColorKey = ColorKey.IsEmpty() ? TEXT("generic") : ColorKey;
	Layer.DamageType = TEXT("all");
	Layer.Value = Amount;
	Layer.MaxValue = Amount;
	Layer.Turns = FMath::Max(1, Turns);

	const int32 Index = IndexOf(Unit, LayerKey);
	Result.bRefreshed = Index >= 0;
	if (Result.bRefreshed)
	{
		FSCShieldLayer& Existing = Unit.Shields[Index];
		Existing.Value = FMath::Max(Existing.Value, static_cast<double>(Amount));
		Existing.MaxValue = FMath::Max(Existing.MaxValue, static_cast<double>(Amount));
		Existing.Turns = FMath::Max(Existing.Turns, FMath::Max(1, Turns));
		Existing.DisplayName = Layer.DisplayName;
		Existing.ColorKey = Layer.ColorKey;
	}
	else
	{
		Unit.Shields.Add(MoveTemp(Layer));
		Trim(Unit);
	}
	Sync(Unit);
	Result.bSucceeded = true;
	Result.Total = Total(Unit);
	return Result;
}

FSCShieldApplyResult FSCShieldRules::ApplyTyped(
	FSCCombatUnit& Unit,
	int32 Amount,
	int32 Cap,
	int32 Turns,
	const FString& SourceKey,
	const FString& DisplayName,
	const FString& ColorKey,
	const FString& DamageType)
{
	FSCShieldApplyResult Result;
	if (!Unit.IsAlive() || Amount <= 0 || Cap <= 0)
	{
		Result.Error = TEXT("target_unavailable");
		return Result;
	}
	const FString Key = SourceKey.IsEmpty() ? FString::Printf(TEXT("typed:%s"), *DamageType) : SourceKey;
	const int32 Index = IndexOf(Unit, Key);
	Result.bRefreshed = Index >= 0;
	if (Result.bRefreshed)
	{
		FSCShieldLayer& Existing = Unit.Shields[Index];
		Existing.Value = FMath::Min(static_cast<double>(Cap), Existing.Value + Amount);
		Existing.MaxValue = Cap;
		Existing.Turns = FMath::Max(1, Turns);
		Existing.DisplayName = DisplayName;
		Existing.ColorKey = ColorKey;
	}
	else
	{
		FSCShieldLayer Layer;
		Layer.SourceKey = Key;
		Layer.DisplayName = DisplayName;
		Layer.ColorKey = ColorKey;
		Layer.DamageType = DamageType;
		Layer.Value = FMath::Min(Cap, Amount);
		Layer.MaxValue = Cap;
		Layer.Turns = FMath::Max(1, Turns);
		Unit.Shields.Add(MoveTemp(Layer));
		Trim(Unit);
	}
	Sync(Unit);
	Result.bSucceeded = true;
	Result.Total = Total(Unit);
	return Result;
}

FSCShieldAbsorbResult FSCShieldRules::Absorb(FSCCombatUnit& Unit, double Damage, const FString& DamageType)
{
	FSCShieldAbsorbResult Result;
	if (Damage <= 0.0 || Unit.Shields.Num() == 0)
	{
		return Result;
	}
	double Remaining = Damage;
	double Absorbed = 0.0;
	for (int32 Index = Unit.Shields.Num() - 1; Index >= 0 && Remaining > MinValue; --Index)
	{
		FSCShieldLayer Layer = Unit.Shields[Index];
		if (Layer.DamageType != TEXT("all") && Layer.DamageType != DamageType)
		{
			continue;
		}
		if (Layer.Value > 0.0)
		{
			const double Taken = FMath::Min(Layer.Value, Remaining);
			Layer.Value -= Taken;
			Remaining -= Taken;
			Absorbed += Taken;
			Result.Consumed.Add({Layer.SourceKey, Layer.ColorKey, FMath::RoundToInt32(Taken)});
			if (Layer.Value <= MinValue)
			{
				Unit.Shields.RemoveAt(Index);
			}
			else
			{
				Unit.Shields[Index] = MoveTemp(Layer);
			}
		}
	}
	Sync(Unit);
	Result.Absorbed = FMath::RoundToInt32(Absorbed);
	return Result;
}

TArray<FSCShieldLayer> FSCShieldRules::Tick(FSCCombatUnit& Unit, const FSCCombatUnit* Actor)
{
	TArray<FSCShieldLayer> Expired;
	if (Unit.Shields.Num() == 0 || (Actor && Actor != &Unit))
	{
		return Expired;
	}
	TArray<FSCShieldLayer> Kept;
	for (FSCShieldLayer Layer : Unit.Shields)
	{
		--Layer.Turns;
		if (Layer.Turns <= 0)
		{
			Expired.Add(MoveTemp(Layer));
		}
		else
		{
			Kept.Add(MoveTemp(Layer));
		}
	}
	Unit.Shields = MoveTemp(Kept);
	Sync(Unit);
	return Expired;
}

void FSCShieldRules::Clear(FSCCombatUnit& Unit)
{
	Unit.ClearShields();
}

void FSCShieldRules::Sync(FSCCombatUnit& Unit)
{
	double Sum = 0.0;
	int32 MaxTurns = 0;
	for (const FSCShieldLayer& Layer : Unit.Shields)
	{
		Sum += FMath::Max(0.0, Layer.Value);
		MaxTurns = FMath::Max(MaxTurns, Layer.Turns);
	}
	Unit.Shield = Sum;
	Unit.ShieldTurns = MaxTurns;
}

double FSCShieldRules::Total(const FSCCombatUnit& Unit)
{
	double Sum = 0.0;
	for (const FSCShieldLayer& Layer : Unit.Shields)
	{
		Sum += FMath::Max(0.0, Layer.Value);
	}
	return Sum;
}

int32 FSCShieldRules::IndexOf(const FSCCombatUnit& Unit, const FString& SourceKey)
{
	for (int32 Index = 0; Index < Unit.Shields.Num(); ++Index)
	{
		if (Unit.Shields[Index].SourceKey == SourceKey)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

void FSCShieldRules::Trim(FSCCombatUnit& Unit)
{
	while (Unit.Shields.Num() > MaxLayers)
	{
		Unit.Shields.RemoveAt(0);
	}
}
