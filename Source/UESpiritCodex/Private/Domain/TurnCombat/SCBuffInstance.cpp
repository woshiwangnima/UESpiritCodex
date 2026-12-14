#include "Domain/TurnCombat/SCBuffInstance.h"

FSCBuffInstance::FSCBuffInstance(FString InBuffId, int32 InStacks, int32 InTurns, FString InSourceUnitId)
	: BuffId(MoveTemp(InBuffId))
	, Stacks(FMath::Max(1, InStacks))
	, RemainingTurns(FMath::Max(0, InTurns))
	, SourceUnitId(MoveTemp(InSourceUnitId))
	, TotalTurns(FMath::Max(0, InTurns))
{
}

bool FSCBuffInstance::IsInfinite() const
{
	return TotalTurns <= 0 && RemainingTurns <= 0;
}

double FSCBuffInstance::GetRemainingRatio() const
{
	if (IsInfinite())
	{
		return 1.0;
	}
	if (TotalTurns <= 0)
	{
		return 0.0;
	}
	return FMath::Clamp(static_cast<double>(RemainingTurns) / TotalTurns, 0.0, 1.0);
}
