#pragma once

#include "CoreMinimal.h"

/** Mutable runtime state. Definitions remain in FSCBuffDefinitionCatalog. */
struct FSCBuffInstance
{
	int64 InstanceId = 0;
	int64 ApplySequence = 0;
	FString BuffId;
	int32 Stacks = 1;
	int32 RemainingTurns = 1;
	FString SourceUnitId;
	FString TargetUnitId;
	int32 ElapsedTurns = 0;
	int32 TotalTurns = 0;
	bool bLockedTurns = false;
	bool bLockedStacks = false;

	FSCBuffInstance() = default;
	FSCBuffInstance(FString InBuffId, int32 InStacks, int32 InTurns, FString InSourceUnitId);

	bool IsInfinite() const;
	double GetRemainingRatio() const;
};
