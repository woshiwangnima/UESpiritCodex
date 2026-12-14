#include "Domain/TurnCombat/SCDamageRules.h"

#include "Domain/TurnCombat/SCCombatUnit.h"

double FSCDamageRules::Mitigation(double Defense, int32 DefenderLevel, const FSCCombatParameters& Parameters)
{
	const double K = Parameters.DefenseK + Parameters.DefenseKPerLevel * FMath::Max(1, DefenderLevel);
	const double Value = FMath::Max(0.0, Defense) * Parameters.DefenseRatio;
	if (K <= 0.0)
	{
		return 1.0;
	}
	return FMath::Clamp(K / (K + Value), 0.0, 1.0);
}

FSCDamageHitResult FSCDamageRules::ResolveHit(
	const FSCCombatUnit* Attacker,
	const FSCCombatUnit* Defender,
	double Coefficient,
	ESCDamageType DamageType,
	double ElementMultiplier,
	const FSCCombatParameters& Parameters,
	TOptional<double> CriticalRoll,
	const TMap<FString, double>& AttackerModifiers,
	const TMap<FString, double>& DefenderModifiers)
{
	FSCDamageHitResult Result;
	const int32 MinimumDamage = FMath::Max(1, Parameters.MinimumDamage);
	if (!Attacker || !Defender)
	{
		Result.Error = TEXT("missing_unit");
		return Result;
	}
	const bool bPhysical = DamageType == ESCDamageType::Physical;
	const double Attack = Attacker->GetEffectiveStat(bPhysical ? TEXT("PATK") : TEXT("MATK"), AttackerModifiers);
	const double Defense = Defender->GetEffectiveStat(bPhysical ? TEXT("PDEF") : TEXT("MDEF"), DefenderModifiers);
	const double Raw = Attack * FMath::Max(0.0, Coefficient);
	const double Reduction = Mitigation(Defense, Defender->Level, Parameters);
	const double Mitigated = FMath::Max(static_cast<double>(MinimumDamage), Raw * Reduction);
	const double Element = FMath::Max(0.0, ElementMultiplier);
	const double CritRate =
		FMath::Clamp(Attacker->CritRate + AttackerModifiers.FindRef(TEXT("CRIT_RATE_ADD")), 0.0, 1.0);
	const bool bCritical = CriticalRoll.IsSet() && CriticalRoll.GetValue() < CritRate;
	const double CritBonus = Attacker->CritDamage > 0.0 ? Attacker->CritDamage : Parameters.CriticalDamage;
	const double CritMultiplier =
		bCritical ? 1.0 + CritBonus + AttackerModifiers.FindRef(TEXT("CRIT_DAMAGE_ADD")) : 1.0;
	const double Vulnerable = 1.0 + (Defender->bBroken ? Parameters.BrokenVulnerable : 0.0);
	const double Dealt = 1.0 + Attacker->DamageDealt + AttackerModifiers.FindRef(TEXT("DAMAGE_DEALT_RATIO"));
	const double Taken =
		1.0 - FMath::Clamp(Defender->DamageTaken + DefenderModifiers.FindRef(TEXT("DAMAGE_TAKEN_RATIO")), 0.0, 0.9);
	const int32 Amount = FMath::Max(
		MinimumDamage,
		FMath::FloorToInt32(
			Mitigated * Element * CritMultiplier * Vulnerable * FMath::Max(0.0, Dealt) * FMath::Max(0.0, Taken)));

	Result.bSucceeded = true;
	Result.Amount = Amount;
	Result.Raw = Raw;
	Result.AfterDefense = Mitigated;
	Result.Mitigation = Reduction;
	Result.Element = Element;
	Result.bCritical = bCritical;
	Result.Multiplier = Element * CritMultiplier * Vulnerable * Dealt * Taken;
	return Result;
}

int32 FSCDamageRules::TrueDamage(
	const FSCCombatUnit* Source, double Coefficient, const TMap<FString, double>& SourceModifiers)
{
	if (!Source || Coefficient <= 0.0)
	{
		return 0;
	}
	const double MATK = Source->GetEffectiveStat(TEXT("MATK"), SourceModifiers);
	return FMath::Max(1, FMath::FloorToInt32(FMath::Max(0.0, MATK) * Coefficient));
}

int32 FSCDamageRules::HealAmount(
	const FSCCombatUnit* Source, double Coefficient, const TMap<FString, double>& SourceModifiers)
{
	if (!Source)
	{
		return 0;
	}
	const double MATK = Source->GetEffectiveStat(TEXT("MATK"), SourceModifiers);
	const double Amount = MATK * FMath::Max(0.0, Coefficient) * (1.0 + Source->HealPower);
	return FMath::Max(1, FMath::FloorToInt32(Amount));
}

int32 FSCDamageRules::ShieldAmount(
	const FSCCombatUnit* Source, const FString& RatioStat, double Ratio, const TMap<FString, double>& SourceModifiers)
{
	if (!Source)
	{
		return 0;
	}
	const double Base = Source->GetEffectiveStat(RatioStat, SourceModifiers);
	return FMath::Max(0, FMath::FloorToInt32(Base * FMath::Max(0.0, Ratio) * (1.0 + Source->ShieldPower)));
}

FSCDamageApplication FSCDamageRules::ApplyDamage(FSCCombatUnit* Target, int32 Amount, const FString& DamageType)
{
	FSCDamageApplication Result;
	if (!Target || Amount <= 0)
	{
		return Result;
	}
	int32 Remaining = Amount;
	if (Target->Shields.Num() == 0 && Target->Shield > 0.0)
	{
		FSCShieldRules::Apply(
			*Target,
			FMath::CeilToInt32(Target->Shield),
			FMath::Max(1, Target->ShieldTurns),
			TEXT("legacy"), TEXT("护盾"), TEXT("generic"));
	}
	if (Target->Shields.Num() > 0)
	{
		const FSCShieldAbsorbResult Absorbed = FSCShieldRules::Absorb(*Target, Remaining, DamageType);
		Result.Absorbed = Absorbed.Absorbed;
		Result.Consumed = Absorbed.Consumed;
		Remaining -= Result.Absorbed;
	}
	Result.HPLoss = FMath::Min(Remaining, FMath::CeilToInt32(Target->HP));
	Target->HP = FMath::Max(0.0, Target->HP - Result.HPLoss);
	if (Target->HP <= 0.0)
	{
		Target->HP = 0.0;
		Target->bAlive = false;
		Target->ClearShields();
	}
	Result.bLethal = !Target->bAlive;
	return Result;
}

FSCDamageApplication FSCDamageRules::ApplyTrueDamage(FSCCombatUnit* Target, int32 Amount)
{
	FSCDamageApplication Result;
	if (!Target || Amount <= 0)
	{
		return Result;
	}
	Result.HPLoss = FMath::Min(Amount, FMath::CeilToInt32(Target->HP));
	Target->HP = FMath::Max(0.0, Target->HP - Result.HPLoss);
	if (Target->HP <= 0.0)
	{
		Target->HP = 0.0;
		Target->bAlive = false;
		Target->ClearShields();
	}
	Result.bLethal = !Target->bAlive;
	return Result;
}

int32 FSCDamageRules::ApplyHeal(FSCCombatUnit* Target, int32 Amount)
{
	if (!Target || Amount <= 0 || !Target->IsAlive())
	{
		return 0;
	}
	const double Before = Target->HP;
	Target->HP = FMath::Min(Target->MaxHP, Target->HP + Amount);
	return FMath::RoundToInt32(Target->HP - Before);
}
