#include "Domain/BattleSession/SCBattleSession.h"
#include "Data/Definitions/SCProgressionDefinitions.h"

FSCBattleSession::FSCBattleSession(int32 Seed, double EnteringHP) : Random(Seed)
{
	Ally.UnitId = TEXT("CH_0003");
	const FSCCharacterDefinition& Template = GetImportedCharacterTemplates().FindChecked(Ally.UnitId);
	Ally.MaxHP = Template.BaseStats.FindChecked(TEXT("HP"));
	Ally.HP = FMath::Clamp(EnteringHP, 0.0, Ally.MaxHP);
	Ally.PATK = Template.BaseStats.FindChecked(TEXT("PATK"));
	Ally.MATK = Template.BaseStats.FindChecked(TEXT("MATK"));
	Ally.PDEF = Template.BaseStats.FindChecked(TEXT("PDEF"));
	Ally.MDEF = Template.BaseStats.FindChecked(TEXT("MDEF"));
	Ally.SPD = Template.BaseStats.FindChecked(TEXT("SPD"));
	Ally.CritRate = Template.AdvancedStats.FindChecked(TEXT("CritRate")) / 100.0;
	Ally.ShieldPower = Template.AdvancedStats.FindChecked(TEXT("ShieldPower")) / 100.0;
	Enemy.UnitId = TEXT("slime_small");
	Enemy.Side = ESCCombatSide::Enemy;
	Enemy.HP = Enemy.MaxHP = 40;
	Enemy.PATK = 10;
	Enemy.MATK = 8.5;
	Enemy.PDEF = Enemy.MDEF = 4;
	Enemy.SPD = 90;
	Timeline.Setup({&Ally, &Enemy}, ESCCombatAdvantage::None, {});
	Advance();
}

void FSCBattleSession::ApplyReservePair(FSCCombatUnit& B1, FSCCombatUnit& B2, int32 SkillLevel)
{
	if (B1.UnitId !=
		TEXT("CH_0004") || B1.Side != ESCCombatSide::Ally || B2.Side != ESCCombatSide::Ally || B2.UnitId.IsEmpty())
	{
		return;
	}
	const double Ratio = 0.30 + 0.01 * (FMath::Max(1, SkillLevel) - 1);
	const double OriginalMATK = B1.MATK;
	B1.MATK += B2.PATK * Ratio;
	B2.PATK += OriginalMATK * Ratio;
}

void FSCBattleSession::Advance()
{
	if (!Ally.IsAlive())
	{
		State = ESCDuelState::Defeat;
	}
	else if (!Enemy.IsAlive())
	{
		State = ESCDuelState::Victory;
	}
	if (State == ESCDuelState::Running)
	{
		Actor = Timeline.Next({&Ally, &Enemy}).Unit->UnitId;
	}
	else
	{
		Actor.Reset();
	}
}

FString FSCBattleSession::Submit(const FString& Unit, const FString& Skill, const FString& Target)
{
	if (State != ESCDuelState::Running)
	{
		return TEXT("finished");
	}
	if (Skill == TEXT("escape"))
	{
		if (Unit != Ally.UnitId || !Target.IsEmpty())
		{
			return TEXT("invalid_retreat");
		}
		++Event.Sequence;
		Event.Actor = Unit;
		Event.Skill = Skill;
		Event.Target.Reset();
		Event.Damage = {};
		State = ESCDuelState::Retreat;
		Actor.Reset();
		return {};
	}
	if (Unit != Actor)
	{
		return TEXT("wrong_actor");
	}
	const bool bPlayer = Unit == Ally.UnitId;
	FSCCombatUnit& Caster = bPlayer ? Ally : Enemy;
	FSCCombatUnit& Opponent = bPlayer ? Enemy : Ally;
	const bool bPass = bPlayer && Skill == TEXT("pass");
	const bool bShield = bPlayer && Skill == TEXT("SK_YL_AS");
	if (!bPass && !bShield && Skill != (bPlayer ? TEXT("SK_YL_BA") : TEXT("SK_SLIME_BOUNCE")))
	{
		return TEXT("unknown_skill");
	}
	if (bPass ? !Target.IsEmpty() : Target != (bShield ? Caster.UnitId : Opponent.UnitId))
	{
		return TEXT("illegal_target");
	}
	if (bShield && Earth < 1)
	{
		return TEXT("insufficient_earth");
	}

	++Event.Sequence;
	Event.Actor = Unit;
	Event.Skill = Skill;
	Event.Target = Target;
	Event.Damage = {};
	if (bShield)
	{
		--Earth;
		for (bool bArmor : {true, false})
		{
			const FString Type = bArmor ? TEXT("armor") : TEXT("spirit");
			const int32 Amount = FSCDamageRules::ShieldAmount(&Caster, bArmor ? TEXT("PDEF") : TEXT("MDEF"), 0.165);
			FSCShieldRules::ApplyTyped(
				Caster,
				Amount,
				FMath::FloorToInt32((bArmor ? Caster.PDEF : Caster.MDEF) * 0.28),
				3,
				Unit + TEXT(":") + Type, Type, TEXT("element:Earth"), bArmor ? TEXT("physical") : TEXT("magical"));
		}
	}
	else if (!bPass)
	{
		const auto Hit = FSCDamageRules::ResolveHit(
			&Caster, &Opponent, bPlayer ? 0.21 : 0.65, ESCDamageType::Physical, 1.0, {}, Random.FRand());
		Event.Damage = FSCDamageRules::ApplyDamage(&Opponent, Hit.Amount, TEXT("physical"));
	}
	if (Opponent.IsAlive())
	{
		if (bPlayer && !bPass && !bShield)
		{
			Earth = FMath::Min(5, Earth + 1);
		}
		if (bPlayer && !bPass)
		{
			Energy = FMath::Min(240, Energy + (bShield ? 60 : 30));
		}
		FSCShieldRules::Tick(Caster, &Caster);
		Timeline.Consume(&Caster);
	}
	Advance();
	return {};
}
