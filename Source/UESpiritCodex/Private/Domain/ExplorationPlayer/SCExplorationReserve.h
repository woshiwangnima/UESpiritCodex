#pragma once

#include "CoreMinimal.h"

namespace SCExplorationReserve
{
	enum class EActivation : uint8
	{
		Blocked,
		CoolingDown,
		Unsupported,
		InsufficientPoints,
		CannotStart,
		Charging,
		Prepared
	};
	enum class ERadial : uint8
	{
		Idle,
		Charging,
		Miss,
		Encounter
	};

	struct FContext
	{
		FName ActiveId, TemplateId, SkillId;
		int32 SettledLevel = 1;
		bool bGameplayWorld = false;
		bool bHasPlayer = false;
	};

	struct FTarget
	{
		FName InstanceId;
		FVector2D Position;
		bool bAvailableHostile = false;
	};

	struct FHitSet
	{
		FName Primary;
		TArray<FName> Instances;
	};

	// Owned by the exploration session. Points are borrowed from the resource owner.
	struct FSession
	{
		double CooldownSeconds = 0;
		double ChargeSecondsLeft = 0;
		double Radius = 0;
		FName SandHolder, GravelHolder;
		bool bArmed = false;

		EActivation TryActivate(const FContext& Context, int32& Points);
		void AdvanceCooldown(double Seconds);
		ERadial AdvanceRadial(
			double Seconds,
			const TOptional<FVector2D>& PlayerPosition,
			const TArray<FTarget>& Targets,
			FHitSet& OutHits);
		void CancelRadial();
		void OnActiveChanged(FName NewActive);
		void ConsumePreparation();
	};
} // namespace SCExplorationReserve
