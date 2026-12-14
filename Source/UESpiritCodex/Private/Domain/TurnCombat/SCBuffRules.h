#pragma once

#include "CoreMinimal.h"
#include "SCBuffDefinition.h"

struct FSCBuffInstance;
struct FSCCombatUnit;

struct FSCBuffApplyOptions
{
	int32 Stacks = 1;
	int32 Turns = 0;
	FString SourceUnitId;
	bool bLockedTurns = false;
	bool bLockedStacks = false;
};

struct FSCBuffApplyResult
{
	bool bSucceeded = false;
	FString Error;
	bool bCreated = false;
	int32 Stacks = 0;
	int32 Turns = 0;
	bool bRefreshed = false;
	int64 InstanceId = 0;
};

struct FSCBuffExpiryResult
{
	int32 Stacks = 0;
	bool bKeep = false;
	bool bExpired = true;
};

struct FSCBuffElapsedEvent
{
	int64 Sequence = 0;
	int64 InstanceId = 0;
	FString BuffId;
	FString TargetUnitId;
	int32 Stacks = 0;
	int32 Turns = 0;
	bool bExpired = false;
};

/** Source-faithful, deterministic counterpart of buff_rules.gd. */
class FSCBuffRules
{
  public:
	static ESCBuffPolarity ResolvePolarity(const FSCBuffDefinition& Definition);
	static ESCBuffAddStackRule ResolveAddRule(const FSCBuffDefinition& Definition);
	static int32 MergeTurns(ESCBuffAddStackRule Rule, int32 CurrentTurns, int32 IncomingTurns);
	static FSCBuffApplyResult Apply(
		FSCCombatUnit& Unit,
		const FSCBuffDefinitionCatalog& Definitions,
		const FString& BuffId,
		const FSCBuffApplyOptions& Options = {});
	static bool ShouldTick(
		const FSCBuffDefinition& Definition,
		const FSCBuffInstance& Instance,
		const FSCCombatUnit* Owner,
		const FSCCombatUnit* Actor);
	static FSCBuffExpiryResult OnDurationEnd(const FSCBuffDefinition& Definition, const FSCBuffInstance& Instance);
	static TArray<FSCBuffElapsedEvent> ProcessTurnElapsed(
		FSCCombatUnit& Unit, const FSCBuffDefinitionCatalog& Definitions, const FSCCombatUnit* Actor);
	static FString Describe(const FSCBuffInstance& Instance, const FSCBuffDefinition& Definition);
	static int32 Consume(FSCCombatUnit& Unit, const FString& BuffId, int32 Stacks = 1);
	static TMap<FString, double> CollectModifiers(
		const FSCCombatUnit& Unit, const FSCBuffDefinitionCatalog& Definitions);
};
