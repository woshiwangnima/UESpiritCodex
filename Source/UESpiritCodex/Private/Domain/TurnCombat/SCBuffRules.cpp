#include "Domain/TurnCombat/SCBuffRules.h"

#include "Algo/Sort.h"
#include "Domain/TurnCombat/SCCombatUnit.h"

namespace
{
	const FSCBuffDefinition& EmptyDefinition()
	{
		static const FSCBuffDefinition Definition;
		return Definition;
	}

	FString FormatDescriptionNumber(double Value)
	{
		const double Rounded = FMath::RoundToDouble(Value);
		if (FMath::IsNearlyEqual(Value, Rounded))
		{
			return FString::FromInt(static_cast<int32>(Rounded));
		}
		return FString::Printf(TEXT("%.1f"), Value);
	}
} // namespace

ESCBuffPolarity FSCBuffRules::ResolvePolarity(const FSCBuffDefinition& Definition)
{
	if (Definition.Polarity.IsSet())
	{
		return Definition.Polarity.GetValue();
	}
	switch (Definition.Category)
	{
	case ESCBuffCategory::Buff:
		return ESCBuffPolarity::Positive;
	case ESCBuffCategory::Debuff:
	case ESCBuffCategory::Dot:
	case ESCBuffCategory::Control:
		return ESCBuffPolarity::Negative;
	default:
		return ESCBuffPolarity::Neutral;
	}
}

ESCBuffAddStackRule FSCBuffRules::ResolveAddRule(const FSCBuffDefinition& Definition)
{
	if (Definition.DurationOnAddStack.IsSet())
	{
		return Definition.DurationOnAddStack.GetValue();
	}
	// Both recognized legacy modes refresh. Direct BuffRules callers may still pass the
	// other rule names through add_rule(), even though StatusDefs rejects those rows.
	if (Definition.LegacyStackMode == TEXT("keep"))
	{
		return ESCBuffAddStackRule::Keep;
	}
	if (Definition.LegacyStackMode == TEXT("max"))
	{
		return ESCBuffAddStackRule::Max;
	}
	if (Definition.LegacyStackMode == TEXT("min"))
	{
		return ESCBuffAddStackRule::Min;
	}
	return ESCBuffAddStackRule::Refresh;
}

int32 FSCBuffRules::MergeTurns(ESCBuffAddStackRule Rule, int32 CurrentTurns, int32 IncomingTurns)
{
	switch (Rule)
	{
	case ESCBuffAddStackRule::Stack:
		return FMath::Max(0, CurrentTurns + IncomingTurns);
	case ESCBuffAddStackRule::Keep:
		return FMath::Max(0, CurrentTurns);
	case ESCBuffAddStackRule::Max:
		return FMath::Max(CurrentTurns, IncomingTurns);
	case ESCBuffAddStackRule::Min:
		return FMath::Min(CurrentTurns, IncomingTurns);
	default:
		return FMath::Max(0, IncomingTurns);
	}
}

FSCBuffApplyResult FSCBuffRules::Apply(
	FSCCombatUnit& Unit,
	const FSCBuffDefinitionCatalog& Definitions,
	const FString& BuffId,
	const FSCBuffApplyOptions& Options)
{
	FSCBuffApplyResult Result;
	const FSCBuffDefinition* Definition = Definitions.Find(BuffId);
	if (!Definition)
	{
		Result.Error = TEXT("unknown_status");
		return Result;
	}
	if (!Unit.IsAlive())
	{
		Result.Error = TEXT("target_dead");
		return Result;
	}

	const int32 MaxStacks = Definitions.GetMaxStacks(BuffId);
	const int32 IncomingStacks = FMath::Max(1, Options.Stacks);
	int32 IncomingTurns = Options.Turns;
	if (IncomingTurns <= 0)
	{
		IncomingTurns = Definitions.GetDuration(BuffId);
	}
	if (Definition->bInfinite)
	{
		IncomingTurns = 0;
	}

	FSCBuffInstance* Existing = Unit.FindStatus(BuffId);
	if (!Existing)
	{
		FSCBuffInstance Created(BuffId, FMath::Min(MaxStacks, IncomingStacks), IncomingTurns, Options.SourceUnitId);
		Created.InstanceId = Unit.NextBuffInstanceId++;
		Created.ApplySequence = Unit.NextApplySequence++;
		Created.TargetUnitId = Unit.UnitId;
		Created.TotalTurns = IncomingTurns;
		Created.bLockedTurns = Options.bLockedTurns;
		Created.bLockedStacks = Options.bLockedStacks;
		Unit.Statuses.Add(MoveTemp(Created));
		Existing = &Unit.Statuses.Last();
		Result.bSucceeded = true;
		Result.bCreated = true;
		Result.Stacks = Existing->Stacks;
		Result.Turns = Existing->RemainingTurns;
		Result.InstanceId = Existing->InstanceId;
		return Result;
	}

	Result.InstanceId = Existing->InstanceId;
	if (Existing->bLockedStacks)
	{
		Result.bSucceeded = true;
		Result.Stacks = Existing->Stacks;
		Result.Turns = Existing->RemainingTurns;
		return Result;
	}

	const int32 BeforeStacks = Existing->Stacks;
	Existing->Stacks = FMath::Min(MaxStacks, Existing->Stacks + IncomingStacks);
	if (!Existing->bLockedTurns)
	{
		// Full stacks still refresh, exactly as the source's two equivalent branches do.
		Existing->RemainingTurns = MergeTurns(ResolveAddRule(*Definition), Existing->RemainingTurns, IncomingTurns);
	}
	Existing->TotalTurns = FMath::Max(Existing->TotalTurns, Existing->RemainingTurns);
	if (!Options.SourceUnitId.IsEmpty())
	{
		Existing->SourceUnitId = Options.SourceUnitId;
	}
	Existing->ApplySequence = Unit.NextApplySequence++;

	Result.bSucceeded = true;
	Result.Stacks = Existing->Stacks;
	Result.Turns = Existing->RemainingTurns;
	// Preserve the legacy comparison (turns != previous stacks), including its observable quirk.
	Result.bRefreshed = Existing->Stacks > BeforeStacks || Existing->RemainingTurns != BeforeStacks;
	return Result;
}

bool FSCBuffRules::ShouldTick(
	const FSCBuffDefinition& Definition,
	const FSCBuffInstance& Instance,
	const FSCCombatUnit* Owner,
	const FSCCombatUnit* Actor)
{
	if (Instance.bLockedTurns || Definition.bInfinite)
	{
		return false;
	}
	if (!Actor || !Owner)
	{
		return true;
	}
	switch (Definition.DurationType)
	{
	case ESCBuffDurationType::Owner:
		return Actor->UnitId == Owner->UnitId;
	case ESCBuffDurationType::Character:
		return true;
	case ESCBuffDurationType::Creator:
		return Actor->UnitId == Instance.SourceUnitId;
	case ESCBuffDurationType::Friendly:
		return Actor->Side == ESCCombatSide::Ally;
	case ESCBuffDurationType::Enemy:
		return Actor->Side == ESCCombatSide::Enemy;
	default:
		return Actor->UnitId == Owner->UnitId;
	}
}

FSCBuffExpiryResult FSCBuffRules::OnDurationEnd(const FSCBuffDefinition& Definition, const FSCBuffInstance& Instance)
{
	FSCBuffExpiryResult Result;
	Result.Stacks = Instance.Stacks;
	switch (Definition.StackOnDurationEnd)
	{
	case ESCBuffDurationEndRule::Clear:
		Result.Stacks = 0;
		break;
	case ESCBuffDurationEndRule::HalveCeil:
		Result.Stacks = (Instance.Stacks + 1) / 2;
		break;
	case ESCBuffDurationEndRule::HalveFloor:
		Result.Stacks = Instance.Stacks / 2;
		break;
	default:
		Result.Stacks = Instance.Stacks - 1;
		break;
	}
	Result.Stacks = FMath::Max(0, Result.Stacks);
	Result.bKeep = Result.Stacks > 0;
	Result.bExpired = Result.Stacks <= 0;
	return Result;
}

TArray<FSCBuffElapsedEvent> FSCBuffRules::ProcessTurnElapsed(
	FSCCombatUnit& Unit, const FSCBuffDefinitionCatalog& Definitions, const FSCCombatUnit* Actor)
{
	TArray<FSCBuffElapsedEvent> Events;
	TArray<FSCBuffInstance> Kept;
	Kept.Reserve(Unit.Statuses.Num());
	for (const FSCBuffInstance& Original : Unit.Statuses)
	{
		FSCBuffInstance Instance = Original;
		const FSCBuffDefinition* Found = Definitions.Find(Instance.BuffId);
		const FSCBuffDefinition& Definition = Found ? *Found : EmptyDefinition();
		if (!ShouldTick(Definition, Instance, &Unit, Actor))
		{
			Kept.Add(MoveTemp(Instance));
			continue;
		}

		++Instance.ElapsedTurns;
		Instance.RemainingTurns = FMath::Max(0, Instance.RemainingTurns - 1);
		FSCBuffElapsedEvent Event;
		Event.Sequence = Events.Num() + 1;
		Event.InstanceId = Instance.InstanceId;
		Event.BuffId = Instance.BuffId;
		Event.TargetUnitId = Unit.UnitId;
		Event.Stacks = Instance.Stacks;
		if (Instance.RemainingTurns > 0)
		{
			Event.Turns = Instance.RemainingTurns;
			Kept.Add(MoveTemp(Instance));
			Events.Add(MoveTemp(Event));
			continue;
		}

		const FSCBuffExpiryResult Outcome = OnDurationEnd(Definition, Instance);
		Event.Stacks = Outcome.Stacks;
		Event.Turns = 0;
		Event.bExpired = Outcome.bExpired;
		Events.Add(MoveTemp(Event));
		if (Outcome.bKeep)
		{
			Instance.Stacks = Outcome.Stacks;
			Instance.RemainingTurns = FMath::Max(1, Definitions.GetDuration(Instance.BuffId));
			Instance.TotalTurns = FMath::Max(Instance.TotalTurns, Instance.RemainingTurns);
			Kept.Add(MoveTemp(Instance));
		}
	}
	Unit.Statuses = MoveTemp(Kept);
	return Events;
}

FString FSCBuffRules::Describe(const FSCBuffInstance& Instance, const FSCBuffDefinition& Definition)
{
	if (Definition.Description.IsEmpty())
	{
		return TEXT("");
	}
	FString Text = Definition.Description;
	Text = Text.Replace(TEXT("{stacks}"), *FString::FromInt(Instance.Stacks));
	Text =
		Text.Replace(TEXT("{turns}"), Instance.IsInfinite() ? TEXT("∞") : *FString::FromInt(Instance.RemainingTurns));
	Text = Text.Replace(TEXT("{value}"), *FormatDescriptionNumber(Definition.DescriptionValue));
	return Text;
}

int32 FSCBuffRules::Consume(FSCCombatUnit& Unit, const FString& BuffId, int32 Stacks)
{
	FSCBuffInstance* Instance = Unit.FindStatus(BuffId);
	if (!Instance || Stacks <= 0)
	{
		return 0;
	}
	const int32 Used = FMath::Min(Stacks, Instance->Stacks);
	Instance->Stacks -= Used;
	if (Instance->Stacks <= 0)
	{
		const int32 Index =
			Unit.Statuses.IndexOfByPredicate([&BuffId](const FSCBuffInstance& Item) { return Item.BuffId == BuffId; });
		if (Index != INDEX_NONE)
		{
			Unit.Statuses.RemoveAt(Index);
		}
	}
	return Used;
}

TMap<FString, double> FSCBuffRules::CollectModifiers(
	const FSCCombatUnit& Unit, const FSCBuffDefinitionCatalog& Definitions)
{
	TMap<FString, double> Result;
	for (const FSCBuffInstance& Instance : Unit.Statuses)
	{
		const FSCBuffDefinition* Definition = Definitions.Find(Instance.BuffId);
		if (!Definition)
		{
			continue;
		}
		TArray<FString> Keys;
		Definition->Modifiers.GenerateKeyArray(Keys);
		Algo::Sort(Keys);
		for (const FString& Key : Keys)
		{
			Result.FindOrAdd(Key) += Definition->Modifiers[Key] * Instance.Stacks;
		}
	}
	TArray<FString> AuraKeys;
	Unit.AuraModifiers.GenerateKeyArray(AuraKeys);
	Algo::Sort(AuraKeys);
	for (const FString& Key : AuraKeys)
	{
		Result.FindOrAdd(Key) += Unit.AuraModifiers[Key];
	}
	return Result;
}
