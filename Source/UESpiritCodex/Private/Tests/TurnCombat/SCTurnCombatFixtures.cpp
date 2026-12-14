#include "Tests/TurnCombat/SCTurnCombatFixtures.h"

FSCCombatUnit FSCTurnCombatFixtures::MakeUnit(const FString& UnitId, ESCCombatSide Side, int32 Slot)
{
	FSCCombatUnit Unit;
	Unit.UnitId = UnitId;
	Unit.DisplayName = UnitId;
	Unit.Side = Side;
	Unit.Slot = Slot;
	Unit.Level = 10;
	Unit.MaxHP = 300.0;
	Unit.HP = 300.0;
	Unit.PATK = 50.0;
	Unit.MATK = 40.0;
	Unit.PDEF = 30.0;
	Unit.MDEF = 30.0;
	Unit.SPD = 100.0;
	return Unit;
}

FSCBuffDefinitionCatalog FSCTurnCombatFixtures::MakeSourceStatusCatalog()
{
	TArray<FSCBuffDefinition> Rows;
	auto AddBase = [&Rows](
					   const FString& Id,
					   const FString& Name,
					   ESCBuffCategory Category,
					   int32 Turns,
					   int32 MaxStacks,
					   const FString& LegacyMode) {
		FSCBuffDefinition Row;
		Row.BuffId = Id;
		Row.DisplayName = Name;
		Row.Category = Category;
		Row.DurationTurns = Turns;
		Row.MaxStacks = MaxStacks;
		Row.LegacyStackMode = LegacyMode;
		Row.DurationOnAddStack = ESCBuffAddStackRule::Refresh;
		Row.StackOnDurationEnd = ESCBuffDurationEndRule::Clear;
		Rows.Add(MoveTemp(Row));
	};

	AddBase(TEXT("atk_up"), TEXT("攻击上升"), ESCBuffCategory::Buff, 3, 1, TEXT("stack"));
	Rows.Last().Modifiers = {{TEXT("PATK_RATIO"), 0.2}, {TEXT("MATK_RATIO"), 0.2}};
	Rows.Last().ApplyChance = 0.35;
	Rows.Last().Polarity = ESCBuffPolarity::Positive;
	Rows.Last().Description = TEXT("攻击 {value}%（{turns} 回合）");
	Rows.Last().DescriptionValue = 20.0;

	AddBase(TEXT("def_down"), TEXT("防御下降"), ESCBuffCategory::Debuff, 3, 1, TEXT("stack"));
	Rows.Last().Modifiers = {{TEXT("PDEF_RATIO"), -0.25}, {TEXT("MDEF_RATIO"), -0.25}};
	Rows.Last().ApplyChance = 0.5;
	Rows.Last().Polarity = ESCBuffPolarity::Negative;
	Rows.Last().Description = TEXT("防御 {value}%（{turns} 回合）");
	Rows.Last().DescriptionValue = -25.0;

	AddBase(TEXT("def_up"), TEXT("防御上升"), ESCBuffCategory::Buff, 3, 1, TEXT("stack"));
	Rows.Last().Modifiers = {{TEXT("PDEF_RATIO"), 0.25}, {TEXT("MDEF_RATIO"), 0.25}};
	Rows.Last().ApplyChance = 1.0;
	Rows.Last().Polarity = ESCBuffPolarity::Positive;
	Rows.Last().Description = TEXT("防御 {value}%（{turns} 回合）");
	Rows.Last().DescriptionValue = 25.0;

	AddBase(TEXT("poison"), TEXT("中毒"), ESCBuffCategory::Dot, 3, 3, TEXT("stack"));
	Rows.Last().ApplyChance = 0.5;
	Rows.Last().Polarity = ESCBuffPolarity::Negative;
	Rows.Last().StackOnDurationEnd = ESCBuffDurationEndRule::Reduce;
	Rows.Last().Dot.Ratio = 0.05;
	Rows.Last().Description = TEXT("每回合损失 {value}% 最大生命（{stacks} 层，剩 {turns} 回合）");
	Rows.Last().DescriptionValue = 5.0;

	AddBase(TEXT("stun"), TEXT("眩晕"), ESCBuffCategory::Control, 1, 1, TEXT("refresh"));
	Rows.Last().ApplyChance = 0.25;
	Rows.Last().Polarity = ESCBuffPolarity::Negative;
	Rows.Last().Control.bSkipAll = true;
	Rows.Last().Control.BlockedKinds = {TEXT("basic"), TEXT("active"), TEXT("ultimate") };
	Rows.Last().Description = TEXT("无法行动（剩 {turns} 回合）");

	AddBase(TEXT("root"), TEXT("禁锢"), ESCBuffCategory::Control, 2, 1, TEXT("refresh"));
	Rows.Last().ApplyChance = 0.35;
	Rows.Last().Polarity = ESCBuffPolarity::Negative;
	Rows.Last().Control.BlockedKinds = {TEXT("basic") };
	Rows.Last().Description = TEXT("禁用普攻（剩 {turns} 回合）");

	AddBase(TEXT("taunt"), TEXT("嘲讽"), ESCBuffCategory::Control, 2, 1, TEXT("refresh"));
	Rows.Last().ApplyChance = 0.6;
	Rows.Last().Polarity = ESCBuffPolarity::Negative;
	Rows.Last().DurationType = ESCBuffDurationType::Creator;
	Rows.Last().Control.bForceTargetSource = true;
	Rows.Last().Description = TEXT("强制攻击施加者（剩 {turns} 回合）");

	AddBase(TEXT("shield"), TEXT("护盾"), ESCBuffCategory::Shield, 3, 1, TEXT("refresh"));
	Rows.Last().Polarity = ESCBuffPolarity::Positive;
	Rows.Last().Description = TEXT("吸收伤害护盾（剩 {turns} 回合）");

	AddBase(TEXT("rock_taunt"), TEXT("嘲讽"), ESCBuffCategory::Control, 1, 1, TEXT("refresh"));
	Rows.Last().ApplyChance = 0.0;
	Rows.Last().Polarity = ESCBuffPolarity::Negative;
	Rows.Last().Control.bForceTargetSource = true;
	Rows.Last().Description = TEXT("强制攻击施加者（剩 {turns} 回合）");

	AddBase(TEXT("rock_guard"), TEXT("岩鳞格挡"), ESCBuffCategory::Buff, 3, 1, TEXT("stack"));
	Rows.Last().Modifiers = {{TEXT("DAMAGE_TAKEN_RATIO"), 0.9}};
	Rows.Last().ApplyChance = 0.35;
	Rows.Last().Polarity = ESCBuffPolarity::Positive;
	Rows.Last().bInfinite = true;
	Rows.Last().Description = TEXT("受到的伤害降低 90%");
	Rows.Last().DescriptionValue = 20.0;

	AddBase(TEXT("rock_resonance"), TEXT("岩鳞共鸣"), ESCBuffCategory::Buff, 3, 11, TEXT("stack"));
	Rows.Last().Modifiers = {{TEXT("PATK_RATIO"), 0.03}};
	Rows.Last().ApplyChance = 0.35;
	Rows.Last().Polarity = ESCBuffPolarity::Positive;
	Rows.Last().bInfinite = true;
	Rows.Last().Description = TEXT("每层提高 3% 攻击");
	Rows.Last().DescriptionValue = 20.0;

	AddBase(TEXT("earth_mark"), TEXT("岩层印"), ESCBuffCategory::Debuff, 3, 5, TEXT("stack"));
	Rows.Last().ApplyChance = 0.0;
	Rows.Last().Polarity = ESCBuffPolarity::Negative;
	Rows.Last().StackOnDurationEnd = ESCBuffDurationEndRule::Reduce;
	Rows.Last().Description = TEXT("岩层印 {stacks} 层（剩 {turns} 回合），每层使自身受到的反击伤害 +3%");

	AddBase(TEXT("tuber_surge"), TEXT("珠脉迸发"), ESCBuffCategory::Buff, 2, 18, TEXT("stack"));
	Rows.Last().Modifiers = {{TEXT("CRIT_RATE_ADD"), 0.003}, {TEXT("CRIT_DAMAGE_ADD"), 0.006}};
	Rows.Last().ApplyChance = 0.0;
	Rows.Last().Polarity = ESCBuffPolarity::Positive;
	Rows.Last().Description = TEXT("每层暴击率 +0.3%、暴击伤害 +0.6%（持续 2 个自身回合，最多 18 层）");

	AddBase(TEXT("ultimate_exalt"), TEXT("千层判意"), ESCBuffCategory::Buff, 0, 3, TEXT("stack"));
	Rows.Last().Modifiers = {{TEXT("ULTIMATE_DAMAGE_RATIO"), 0.05}};
	Rows.Last().ApplyChance = 0.0;
	Rows.Last().Polarity = ESCBuffPolarity::Positive;
	Rows.Last().bInfinite = true;
	Rows.Last().bDispellable = false;
	Rows.Last().Description = TEXT("必杀技增伤 +{stacks}×5%（最多 3 层）");
	Rows.Last().DescriptionValue = 5.0;

	FSCBuffDefinitionCatalog Catalog;
	Catalog.SetDefinitions(MoveTemp(Rows));
	return Catalog;
}
