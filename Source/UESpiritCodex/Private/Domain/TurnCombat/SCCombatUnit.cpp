#include "Domain/TurnCombat/SCCombatUnit.h"

bool FSCCombatUnit::IsAlive() const
{
	return bAlive && HP > 0.0;
}

double FSCCombatUnit::GetRawStat(const FString& Key) const
{
	double Base = 0.0;
	if (Key == TEXT("HP"))
	{
		Base = MaxHP;
	}
	else if (Key == TEXT("PATK"))
	{
		Base = PATK;
	}
	else if (Key == TEXT("MATK"))
	{
		Base = MATK;
	}
	else if (Key == TEXT("PDEF"))
	{
		Base = PDEF;
	}
	else if (Key == TEXT("MDEF"))
	{
		Base = MDEF;
	}
	else if (Key == TEXT("SPD"))
	{
		Base = SPD;
	}
	return FMath::Max(0.0, Base + ExtraStats.FindRef(Key));
}

double FSCCombatUnit::GetEffectiveStat(const FString& Key, const TMap<FString, double>& Modifiers) const
{
	const double Ratio = Modifiers.FindRef(Key + TEXT("_RATIO"));
	return FMath::Max(0.0, GetRawStat(Key) * (1.0 + FMath::Max(-0.9, Ratio)));
}

FSCBuffInstance* FSCCombatUnit::FindStatus(const FString& BuffId)
{
	for (FSCBuffInstance& Instance : Statuses)
	{
		if (Instance.BuffId == BuffId)
		{
			return &Instance;
		}
	}
	return nullptr;
}

const FSCBuffInstance* FSCCombatUnit::FindStatus(const FString& BuffId) const
{
	for (const FSCBuffInstance& Instance : Statuses)
	{
		if (Instance.BuffId == BuffId)
		{
			return &Instance;
		}
	}
	return nullptr;
}

int32 FSCCombatUnit::GetStatusStacks(const FString& BuffId) const
{
	const FSCBuffInstance* Instance = FindStatus(BuffId);
	return Instance ? Instance->Stacks : 0;
}

int32 FSCCombatUnit::GetStatusTurns(const FString& BuffId) const
{
	const FSCBuffInstance* Instance = FindStatus(BuffId);
	return Instance ? Instance->RemainingTurns : 0;
}

void FSCCombatUnit::ClearShields()
{
	Shields.Reset();
	Shield = 0.0;
	ShieldTurns = 0;
}
