#pragma once

#include "Enums/BattleSession/SCBattleSessionEnums.h"

#include "Domain/TurnCombat/SCActionValueTimeline.h"
#include "Domain/TurnCombat/SCCombatUnit.h"
#include "Domain/TurnCombat/SCDamageRules.h"

struct FSCDuelEvent
{
	int32 Sequence = 0;
	FString Skill, Actor, Target;
	FSCDamageApplication Damage;
};

// Level-one CH_0003 versus slime_small. No world, presentation or persistent state.
class FSCBattleSession
{
  public:
	explicit FSCBattleSession(int32 Seed, double EnteringHP = 160.0);
	const FSCCombatUnit& GetAlly() const
	{
		return Ally;
	}
	const FSCCombatUnit& GetEnemy() const
	{
		return Enemy;
	}
	const FString& CurrentActor() const
	{
		return Actor;
	}
	ESCDuelState Outcome() const
	{
		return State;
	}
	int32 EarthPoints() const
	{
		return Earth;
	}
	TArray<FSCActionValueEntry> GetDisplayOrder() const
	{
		if (State != ESCDuelState::Running)
		{
			return {};
		}
		return Timeline.DisplayOrder({&Ally, &Enemy}, Actor);
	}
	int32 EnergyPoints() const
	{
		return Energy;
	}
	const FSCDuelEvent& LastEvent() const
	{
		return Event;
	}
	// Empty on success. Rejection leaves state and random stream untouched.
	FString Submit(const FString& Unit, const FString& Skill, const FString& Target);

	// Apply to local prepared snapshots only; B1 must hold SK_LCQ_RES.
	static void ApplyReservePair(FSCCombatUnit& B1, FSCCombatUnit& B2, int32 SkillLevel);

  private:
	void Advance();
	FSCCombatUnit Ally, Enemy;
	FSCActionValueTimeline Timeline;
	FRandomStream Random;
	FString Actor;
	FSCDuelEvent Event;
	ESCDuelState State = ESCDuelState::Running;
	int32 Earth = 3, Energy = 0;
};
