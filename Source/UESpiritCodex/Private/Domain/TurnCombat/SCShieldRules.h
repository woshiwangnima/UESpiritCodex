#pragma once

#include "CoreMinimal.h"
#include "SCCombatUnit.h"

struct FSCShieldConsumption
{
	FString SourceKey;
	FString ColorKey;
	int32 Amount = 0;
};

struct FSCShieldApplyResult
{
	bool bSucceeded = false;
	bool bRefreshed = false;
	FString Error;
	double Total = 0.0;
};

struct FSCShieldAbsorbResult
{
	int32 Absorbed = 0;
	TArray<FSCShieldConsumption> Consumed;
};

class FSCShieldRules
{
  public:
	static constexpr int32 MaxLayers = 6;
	static constexpr double MinValue = 0.5;

	static FSCShieldApplyResult Apply(
		FSCCombatUnit& Unit,
		int32 Amount,
		int32 Turns,
		const FString& SourceKey,
		const FString& DisplayName,
		const FString& ColorKey);
	static FSCShieldApplyResult ApplyTyped(
		FSCCombatUnit& Unit,
		int32 Amount,
		int32 Cap,
		int32 Turns,
		const FString& SourceKey,
		const FString& DisplayName,
		const FString& ColorKey,
		const FString& DamageType);
	static FSCShieldAbsorbResult Absorb(FSCCombatUnit& Unit, double Damage, const FString& DamageType = TEXT(""));
	static TArray<FSCShieldLayer> Tick(FSCCombatUnit& Unit, const FSCCombatUnit* Actor = nullptr);
	static void Clear(FSCCombatUnit& Unit);
	static void Sync(FSCCombatUnit& Unit);
	static double Total(const FSCCombatUnit& Unit);

  private:
	static int32 IndexOf(const FSCCombatUnit& Unit, const FString& SourceKey);
	static void Trim(FSCCombatUnit& Unit);
};
