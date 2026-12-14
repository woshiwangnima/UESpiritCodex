#include "Domain/TurnCombat/SCActionValueTimeline.h"

#include "Domain/TurnCombat/SCBuffDefinition.h"
#include "Domain/TurnCombat/SCBuffRules.h"
#include "Domain/TurnCombat/SCCombatUnit.h"

void FSCActionValueTimeline::SetStatusDefinitions(const FSCBuffDefinitionCatalog* InDefinitions)
{
	StatusDefinitions = InDefinitions;
}

void FSCActionValueTimeline::Setup(
	const TArray<FSCCombatUnit*>& Units, ESCCombatAdvantage InAdvantage, const FSCCombatParameters& Parameters)
{
	Base = FMath::Max(1.0, Parameters.ActionValueBase);
	Shift = FMath::Clamp(Parameters.InitiativeShift, 0.0, 1.0);
	RoundFirst = FMath::Max(1.0, Parameters.RoundFirst);
	RoundStep = FMath::Max(1.0, Parameters.RoundStep);
	Advantage = InAdvantage;
	Elapsed = 0.0;
	RoundIndex = 1;
	Inserted.Reset();
	const double OpeningProgress = FMath::Max(0.0, RoundStep - RoundFirst);
	for (FSCCombatUnit* Unit : Units)
	{
		if (!Unit)
		{
			continue;
		}
		const double Cost = CostOf(*Unit);
		double Delta = 0.0;
		if (Advantage == ESCCombatAdvantage::Player)
		{
			Delta = Unit->Side == ESCCombatSide::Ally ? -Cost * Shift : Cost * Shift;
		}
		else if (Advantage == ESCCombatAdvantage::Enemy)
		{
			Delta = Unit->Side == ESCCombatSide::Enemy ? -Cost * Shift : Cost * Shift;
		}
		Unit->AVRemaining = FMath::Max(0.0, Cost + Delta - OpeningProgress);
		Unit->bActedThisRound = false;
	}
}

FSCActionValueNext FSCActionValueTimeline::Next(const TArray<FSCCombatUnit*>& Units)
{
	FSCCombatUnit* Best = nullptr;
	double BestSpeed = -1.0;
	for (FSCCombatUnit* Unit : Units)
	{
		if (!Unit || !Unit->IsAlive())
		{
			continue;
		}
		if (!Best)
		{
			Best = Unit;
			BestSpeed = SpeedOf(*Unit);
			continue;
		}
		const double Difference = Unit->AVRemaining - Best->AVRemaining;
		if (Difference < -Epsilon)
		{
			Best = Unit;
			BestSpeed = SpeedOf(*Unit);
			continue;
		}
		if (FMath::Abs(Difference) <= Epsilon)
		{
			const double Speed = SpeedOf(*Unit);
			if (Speed > BestSpeed + Epsilon ||
				(FMath::Abs(Speed - BestSpeed) <= Epsilon && Tiebreak(*Unit) < Tiebreak(*Best)))
			{
				Best = Unit;
				BestSpeed = Speed;
			}
		}
	}

	FSCActionValueNext Result;
	Result.Round = RoundIndex;
	if (!Best)
	{
		return Result;
	}
	const double Delta = Best->AVRemaining;
	for (FSCCombatUnit* Unit : Units)
	{
		if (Unit)
		{
			Unit->AVRemaining = FMath::Max(0.0, Unit->AVRemaining - Delta);
		}
	}
	Elapsed += Delta;
	RoundIndex = RoundOf(Elapsed);
	Result.Unit = Best;
	Result.Delta = Delta;
	Result.Round = RoundIndex;
	return Result;
}

void FSCActionValueTimeline::Consume(FSCCombatUnit* Unit)
{
	if (!Unit)
	{
		return;
	}
	Unit->AVRemaining = CostOf(*Unit);
	Inserted.Remove(Unit->UnitId);
}

double FSCActionValueTimeline::Delay(FSCCombatUnit* Unit, double Ratio) const
{
	if (!Unit)
	{
		return 0.0;
	}
	const double Addition = CostOf(*Unit) * FMath::Max(0.0, Ratio);
	Unit->AVRemaining += Addition;
	return Addition;
}

void FSCActionValueTimeline::Insert(FSCCombatUnit* Unit)
{
	if (!Unit)
	{
		return;
	}
	Unit->AVRemaining = 0.0;
	Inserted.Add(Unit->UnitId);
}

int32 FSCActionValueTimeline::RoundOf(double Value) const
{
	if (Value < RoundFirst)
	{
		return 1;
	}
	return 2 + FMath::FloorToInt32((Value - RoundFirst) / RoundStep);
}

FSCActionValueRoundMarker FSCActionValueTimeline::NextRoundMarker() const
{
	FSCActionValueRoundMarker Result;
	Result.Round = RoundIndex;
	Result.RoundBudget = RoundIndex == 1 ? RoundFirst : RoundStep;
	const double Boundary = RoundFirst + static_cast<double>(RoundIndex - 1) * RoundStep;
	Result.AV = FMath::Max(0.0, Boundary - Elapsed);
	return Result;
}

TArray<FSCActionValueEntry> FSCActionValueTimeline::Preview(const TArray<FSCCombatUnit*>& Units, int32 Count) const
{
	TArray<FSCActionValueEntry> Working;
	for (const FSCCombatUnit* Unit : Units)
	{
		if (Unit && Unit->IsAlive())
		{
			Working.Add({Unit->UnitId, Unit->AVRemaining, SpeedOf(*Unit), Unit->Side, Unit->Slot});
		}
	}

	TArray<FSCActionValueEntry> Result;
	for (int32 Index = 0; Index < FMath::Max(0, Count) && Working.Num() > 0; ++Index)
	{
		Working.Sort(&FSCActionValueTimeline::EntryBefore);
		FSCActionValueEntry Head = Working[0];
		Result.Add(Head);
		const double Cost = FMath::Max(1.0, Base / Head.Speed);
		for (FSCActionValueEntry& Entry : Working)
		{
			Entry.AV = FMath::Max(0.0, Entry.AV - Head.AV);
		}
		Working[0].AV = Cost;
	}
	return Result;
}

TArray<FSCActionValueEntry> FSCActionValueTimeline::DisplayOrder(
	const TArray<const FSCCombatUnit*>& Units,
	const FString& CurrentId) const
{
	TArray<FSCActionValueEntry> Rows;
	TArray<FSCActionValueEntry> Working;
	TSet<FString> Unseen;
	for (const FSCCombatUnit* Unit : Units)
	{
		if (!Unit || !Unit->IsAlive())
		{
			continue;
		}
		FSCActionValueEntry Entry{Unit->UnitId, Unit->AVRemaining, SpeedOf(*Unit), Unit->Side, Unit->Slot};
		Working.Add(Entry);
		Unseen.Add(Entry.UnitId);
		if (Entry.UnitId == CurrentId)
		{
			Entry.AV = 0.0;
			Rows.Add(Entry);
		}
	}
	double Offset = 0.0;
	while (!Unseen.IsEmpty())
	{
		Working.Sort(&FSCActionValueTimeline::EntryBefore);
		const double Step = FMath::Max(0.0, Working[0].AV);
		for (FSCActionValueEntry& Entry : Working)
		{
			Entry.AV = FMath::Max(0.0, Entry.AV - Step);
		}
		Offset += Step;
		FSCActionValueEntry& Head = Working[0];
		Rows.Add(Head);
		Rows.Last().AV = Offset;
		Unseen.Remove(Head.UnitId);
		Head.AV = FMath::Max(1.0, Base / Head.Speed);
	}
	return Rows;
}

TArray<FSCActionValueEntry> FSCActionValueTimeline::Upcoming(const TArray<FSCCombatUnit*>& Units, int32 PerUnit) const
{
	TArray<FSCActionValueEntry> Rows;
	const int32 Times = FMath::Max(1, PerUnit);
	for (const FSCCombatUnit* Unit : Units)
	{
		if (!Unit || !Unit->IsAlive())
		{
			continue;
		}
		const double Cost = CostOf(*Unit);
		for (int32 Index = 0; Index < Times; ++Index)
		{
			Rows.Add({Unit->UnitId, Unit->AVRemaining + Cost * Index, SpeedOf(*Unit), Unit->Side, Unit->Slot});
		}
	}
	Rows.Sort(&FSCActionValueTimeline::EntryBefore);
	return Rows;
}

double FSCActionValueTimeline::SpeedOf(const FSCCombatUnit& Unit) const
{
	TMap<FString, double> Modifiers;
	if (StatusDefinitions)
	{
		Modifiers = FSCBuffRules::CollectModifiers(Unit, *StatusDefinitions);
	}
	return FMath::Max(1.0, Unit.GetEffectiveStat(TEXT("SPD"), Modifiers));
}

double FSCActionValueTimeline::CostOf(const FSCCombatUnit& Unit) const
{
	return FMath::Max(1.0, Base / SpeedOf(Unit));
}

bool FSCActionValueTimeline::EntryBefore(const FSCActionValueEntry& A, const FSCActionValueEntry& B)
{
	if (FMath::Abs(A.AV - B.AV) > Epsilon)
	{
		return A.AV < B.AV;
	}
	if (FMath::Abs(A.Speed - B.Speed) > Epsilon)
	{
		return A.Speed > B.Speed;
	}
	if (A.Side != B.Side)
	{
		return A.Side == ESCCombatSide::Ally;
	}
	return A.Slot < B.Slot;
}

int32 FSCActionValueTimeline::Tiebreak(const FSCCombatUnit& Unit) const
{
	return (Unit.Side == ESCCombatSide::Ally ? 0 : 1000) + Unit.Slot;
}
