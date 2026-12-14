#pragma once

#include "CoreMinimal.h"
#include "SCCombatParameters.h"
#include "Enums/TurnCombat/SCCombatEnums.h"

class FSCBuffDefinitionCatalog;
struct FSCCombatUnit;

struct FSCActionValueNext
{
	FSCCombatUnit* Unit = nullptr;
	double Delta = 0.0;
	int32 Round = 1;
};

struct FSCActionValueEntry
{
	FString UnitId;
	double AV = 0.0;
	double Speed = 0.0;
	ESCCombatSide Side = ESCCombatSide::Ally;
	int32 Slot = 0;
};

struct FSCActionValueRoundMarker
{
	bool bRoundMarker = true;
	int32 Round = 1;
	double RoundBudget = 100.0;
	double AV = 100.0;
};

/** Owns AV arithmetic only; insertion bookkeeping is separate from action commands. */
class FSCActionValueTimeline
{
  public:
	static constexpr double Epsilon = 0.001;

	void SetStatusDefinitions(const FSCBuffDefinitionCatalog* InDefinitions);
	void Setup(
		const TArray<FSCCombatUnit*>& Units, ESCCombatAdvantage InAdvantage, const FSCCombatParameters& Parameters);
	FSCActionValueNext Next(const TArray<FSCCombatUnit*>& Units);
	void Consume(FSCCombatUnit* Unit);
	double Delay(FSCCombatUnit* Unit, double Ratio) const;
	void Insert(FSCCombatUnit* Unit);
	int32 RoundOf(double Value) const;
	FSCActionValueRoundMarker NextRoundMarker() const;
	TArray<FSCActionValueEntry> Preview(const TArray<FSCCombatUnit*>& Units, int32 Count = 6) const;
	TArray<FSCActionValueEntry> DisplayOrder(
		const TArray<const FSCCombatUnit*>& Units,
		const FString& CurrentId) const;
	TArray<FSCActionValueEntry> Upcoming(const TArray<FSCCombatUnit*>& Units, int32 PerUnit = 2) const;
	double SpeedOf(const FSCCombatUnit& Unit) const;
	double CostOf(const FSCCombatUnit& Unit) const;
	double GetElapsed() const
	{
		return Elapsed;
	}
	int32 GetRoundIndex() const
	{
		return RoundIndex;
	}
	bool IsInserted(const FString& UnitId) const
	{
		return Inserted.Contains(UnitId);
	}

  private:
	static bool EntryBefore(const FSCActionValueEntry& A, const FSCActionValueEntry& B);
	int32 Tiebreak(const FSCCombatUnit& Unit) const;

	double Elapsed = 0.0;
	int32 RoundIndex = 1;
	double Base = 10000.0;
	double Shift = 0.30;
	double RoundFirst = 100.0;
	double RoundStep = 150.0;
	ESCCombatAdvantage Advantage = ESCCombatAdvantage::None;
	const FSCBuffDefinitionCatalog* StatusDefinitions = nullptr;
	TSet<FString> Inserted;
};
