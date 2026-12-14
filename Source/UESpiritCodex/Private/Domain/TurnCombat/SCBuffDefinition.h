#pragma once

#include "Enums/TurnCombat/SCBuffDefinitionEnums.h"

#include "CoreMinimal.h"

struct FSCBuffDotDefinition
{
	bool bUseMaxHealth = true;
	double Ratio = 0.0;
};

struct FSCBuffControlDefinition
{
	bool bSkipAll = false;
	bool bForceTargetSource = false;
	TArray<FString> BlockedKinds;
};

/** Typed counterpart of one status_effects.json entry. */
struct FSCBuffDefinition
{
	FString BuffId;
	FString DisplayName;
	ESCBuffCategory Category = ESCBuffCategory::Buff;
	int32 DurationTurns = 1;
	int32 MaxStacks = 1;
	FString LegacyStackMode = TEXT("stack");
	bool bDispellable = true;
	TMap<FString, double> Modifiers;
	TOptional<double> ApplyChance;
	TOptional<ESCBuffPolarity> Polarity;
	ESCBuffDurationType DurationType = ESCBuffDurationType::Owner;
	TOptional<ESCBuffAddStackRule> DurationOnAddStack;
	ESCBuffDurationEndRule StackOnDurationEnd = ESCBuffDurationEndRule::Reduce;
	bool bInfinite = false;
	bool bVisible = true;
	FString Description;
	double DescriptionValue = 0.0;
	FString EffectHook;
	FSCBuffDotDefinition Dot;
	FSCBuffControlDefinition Control;
};

/** Ordered, read-only-after-validation definitions; no file or UObject dependency. */
class FSCBuffDefinitionCatalog
{
  public:
	void SetDefinitions(TArray<FSCBuffDefinition> InDefinitions);
	TArray<FString> Validate() const;
	bool Has(const FString& BuffId) const;
	const FSCBuffDefinition* Find(const FString& BuffId) const;
	TArray<FString> GetOrderedIds() const;
	int32 GetMaxStacks(const FString& BuffId) const;
	int32 GetDuration(const FString& BuffId) const;
	double GetApplyChance(const FString& BuffId, double Fallback) const;

  private:
	TArray<FSCBuffDefinition> Definitions;
};
