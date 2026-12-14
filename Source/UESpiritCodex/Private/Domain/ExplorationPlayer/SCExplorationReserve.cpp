#include "Domain/ExplorationPlayer/SCExplorationReserve.h"
#include "Data/Definitions/SCReserveDefinitions.generated.inl"

namespace SCExplorationReserve
{
	EActivation FSession::TryActivate(const FContext& Context, int32& Points)
	{
		if (!Context.bGameplayWorld)
		{
			return EActivation::Blocked;
		}
		if (CooldownSeconds > 0)
		{
			return EActivation::CoolingDown;
		}
		const SCReserveDefinitions::FSCEffect* Effect = nullptr;
		for (const auto& Row : SCReserveDefinitions::Rows)
		{
			if (Context.TemplateId == Row.CharacterId && Context.SkillId == Row.SkillId)
			{
				Effect = Row.Effect;
				break;
			}
		}
		if (Context.ActiveId.IsNone() || !Effect || (!Effect->Radial && !Effect->Prepare))
		{
			return EActivation::Unsupported;
		}
		if (Points < Effect->SpareCost)
		{
			return EActivation::InsufficientPoints;
		}
		if (Effect->Radial)
		{
			if (!Context.bHasPlayer || ChargeSecondsLeft > 0)
			{
				return EActivation::CannotStart;
			}
			const auto& Radial = *Effect->Radial;
			Radius = FMath::Min(Radial.Max, Radial.Base + Radial.PerLevel * (FMath::Max(1, Context.SettledLevel) - 1));
			ChargeSecondsLeft = Radial.CastSeconds;
		}
		else
		{
			SandHolder = Context.ActiveId;
			GravelHolder = NAME_None;
			bArmed = true;
		}
		Points -= Effect->SpareCost;
		CooldownSeconds = Effect->CooldownSeconds;
		return Effect->Radial ? EActivation::Charging : EActivation::Prepared;
	}

	void FSession::AdvanceCooldown(double Seconds)
	{
		if (Seconds > 0 && FMath::IsFinite(Seconds))
		{
			CooldownSeconds = FMath::Max(0.0, CooldownSeconds - Seconds);
		}
	}

	ERadial FSession::AdvanceRadial(
		double Seconds, const TOptional<FVector2D>& PlayerPosition, const TArray<FTarget>& Targets, FHitSet& OutHits)
	{
		OutHits = {};
		if (ChargeSecondsLeft <= 0)
		{
			return ERadial::Idle;
		}
		if (Seconds > 0 && FMath::IsFinite(Seconds))
		{
			ChargeSecondsLeft = FMath::Max(0.0, ChargeSecondsLeft - Seconds);
		}
		if (ChargeSecondsLeft > 0)
		{
			return ERadial::Charging;
		}
		double BestDistanceSquared = TNumericLimits<double>::Max();
		if (PlayerPosition.IsSet())
		{
			for (const FTarget& Target : Targets)
			{
				const double D2 = (Target.Position - PlayerPosition.GetValue()).SizeSquared();
				if (Target.bAvailableHostile && !Target.InstanceId.IsNone() && D2 <= Radius * Radius)
				{
					OutHits.Instances.Add(Target.InstanceId);
					if (D2 < BestDistanceSquared)
					{
						BestDistanceSquared = D2;
						OutHits.Primary = Target.InstanceId;
					}
				}
			}
		}
		CancelRadial();
		return OutHits.Primary.IsNone() ? ERadial::Miss : ERadial::Encounter;
	}

	void FSession::CancelRadial()
	{
		Radius = 0;
		ChargeSecondsLeft = 0;
	}

	void FSession::OnActiveChanged(FName NewActive)
	{
		if (bArmed && !NewActive.IsNone())
		{
			if (!SandHolder.IsNone())
			{
				GravelHolder = NewActive;
			}
			bArmed = false;
		}
	}

	void FSession::ConsumePreparation()
	{
		SandHolder = NAME_None;
		GravelHolder = NAME_None;
		bArmed = false;
	}
} // namespace SCExplorationReserve
