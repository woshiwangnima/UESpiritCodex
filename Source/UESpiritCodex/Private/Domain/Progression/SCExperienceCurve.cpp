#include "Domain/Progression/SCExperienceCurve.h"

#include "Domain/Progression/SCProgressionTypes.h"

FString FSCExperienceCurveQuery::Describe() const
{
	const TCHAR* StatusName = TEXT("UnknownCurve");
	switch (Status)
	{
	case ESCExperienceCurveStatus::Ok:
		StatusName = TEXT("Ok");
		break;
	case ESCExperienceCurveStatus::LevelOutOfRange:
		StatusName = TEXT("LevelOutOfRange");
		break;
	case ESCExperienceCurveStatus::MaxLevelReached:
		StatusName = TEXT("MaxLevelReached");
		break;
	case ESCExperienceCurveStatus::InvalidCurve:
		StatusName = TEXT("InvalidCurve");
		break;
	default:
		break;
	}
	return FString::Printf(TEXT("%s(%s, level=%d, value=%lld)"), StatusName, *CurveKey, Level, Value);
}

bool FSCExperienceCurve::Compile(const FSCExperienceCurveDefinition& Definition, FString& OutError)
{
	*this = FSCExperienceCurve();
	if (Definition.CurveKey.IsEmpty() ||
		(Definition.CurveType != TEXT("PerLevel") && Definition.CurveType != TEXT("Cumulative")) ||
		 Definition.MinLevel > Definition.MaxLevel || Definition.MaxLevel - Definition.MinLevel + 1 > 100000 ||
		 Definition.Points.Num() == 0)
	{
		OutError =
			FString::Printf(TEXT("%s: invalid identity, type, level span, or empty points"), *Definition.CurveKey);
		return false;
	}
	Key = Definition.CurveKey;
	MinimumLevel = Definition.MinLevel;
	MaximumLevel = Definition.MaxLevel;
	Definition.Points.GetKeys(PointLevels);
	PointLevels.Sort();
	for (int32 Level : PointLevels)
	{
		const double Value = Definition.Points.FindChecked(Level);
		if (!FMath::IsFinite(Value) || (Definition.CurveType == TEXT("PerLevel") && Value < 0.0))
		{
			OutError = FString::Printf(TEXT("%s: invalid point at level %d"), *Key, Level);
			return false;
		}
		PointValues.Add(Value);
	}

	CumulativeExperience.SetNum(MaximumLevel - MinimumLevel + 1);
	if (Definition.CurveType == TEXT("PerLevel"))
	{
		CumulativeExperience[0] = 0;
		for (int32 Offset = 1; Offset < CumulativeExperience.Num(); ++Offset)
		{
			int64 Delta = 0;
			if (!EvaluatePoint(MinimumLevel + Offset - 1, Delta) || Delta < 0 ||
				CumulativeExperience[Offset - 1] > MAX_int64 - Delta)
			{
				OutError = FString::Printf(
					TEXT("%s: invalid or overflowing PerLevel accumulation at level %d"),
						*Key,
						MinimumLevel + Offset - 1);
				return false;
			}
			CumulativeExperience[Offset] = CumulativeExperience[Offset - 1] + Delta;
		}
	}
	else
	{
		for (int32 Offset = 0; Offset < CumulativeExperience.Num(); ++Offset)
		{
			int64 Value = 0;
			if (!EvaluatePoint(MinimumLevel + Offset, Value) ||
				(Offset > 0 && Value < CumulativeExperience[Offset - 1]))
			{
				OutError = FString::Printf(
					TEXT("%s: non-monotonic or invalid Cumulative curve at level %d"), *Key, MinimumLevel + Offset);
				return false;
			}
			CumulativeExperience[Offset] = Value;
		}
	}
	return true;
}

FSCExperienceCurveQuery FSCExperienceCurve::BeginQuery(int32 Level) const
{
	FSCExperienceCurveQuery Result;
	Result.Status = ESCExperienceCurveStatus::Ok;
	Result.CurveKey = Key;
	Result.Level = Level;
	return Result;
}

FSCExperienceCurveQuery FSCExperienceCurve::MinLevel() const
{
	FSCExperienceCurveQuery Result = BeginQuery();
	Result.Value = MinimumLevel;
	return Result;
}

FSCExperienceCurveQuery FSCExperienceCurve::MaxLevel() const
{
	FSCExperienceCurveQuery Result = BeginQuery();
	Result.Value = MaximumLevel;
	return Result;
}

FSCExperienceCurveQuery FSCExperienceCurve::TotalExperienceToLevel(int32 Level) const
{
	FSCExperienceCurveQuery Result = BeginQuery(Level);
	if (Level < MinimumLevel || Level > MaximumLevel)
	{
		Result.Status = ESCExperienceCurveStatus::LevelOutOfRange;
		return Result;
	}
	Result.Value = CumulativeExperience[Level - MinimumLevel];
	return Result;
}

FSCExperienceCurveQuery FSCExperienceCurve::ExperienceRequired(int32 CurrentLevel) const
{
	FSCExperienceCurveQuery Result = BeginQuery(CurrentLevel);
	if (CurrentLevel < MinimumLevel || CurrentLevel > MaximumLevel)
	{
		Result.Status = ESCExperienceCurveStatus::LevelOutOfRange;
		return Result;
	}
	if (CurrentLevel == MaximumLevel)
	{
		Result.Status = ESCExperienceCurveStatus::MaxLevelReached;
		return Result;
	}
	const int32 Offset = CurrentLevel - MinimumLevel;
	Result.Value = CumulativeExperience[Offset + 1] - CumulativeExperience[Offset];
	return Result;
}

int32 FSCExperienceCurve::ReachableOffset(int64 TotalExperience) const
{
	if (TotalExperience < CumulativeExperience[0])
	{
		return 0;
	}
	int32 Low = 0;
	int32 High = CumulativeExperience.Num() - 1;
	while (Low < High)
	{
		const int32 Middle = Low + (High - Low + 1) / 2;
		if (CumulativeExperience[Middle] <= TotalExperience)
		{
			Low = Middle;
		}
		else
		{
			High = Middle - 1;
		}
	}
	return Low;
}

FSCExperienceCurveQuery FSCExperienceCurve::ReachableLevel(int64 TotalExperience) const
{
	FSCExperienceCurveQuery Result = BeginQuery();
	Result.Value = MinimumLevel + ReachableOffset(TotalExperience);
	return Result;
}

FSCExperienceCurveQuery FSCExperienceCurve::SurplusExperience(int64 TotalExperience) const
{
	FSCExperienceCurveQuery Result = BeginQuery();
	const int32 Offset = ReachableOffset(TotalExperience);
	Result.Value = TotalExperience - CumulativeExperience[Offset];
	return Result;
}

FSCExperienceCurveQuery FSCExperienceCurve::MissingExperience(int64 TotalExperience) const
{
	FSCExperienceCurveQuery Result = BeginQuery();
	const int32 Offset = ReachableOffset(TotalExperience);
	Result.Value = Offset == CumulativeExperience.Num() - 1 ? 0 : CumulativeExperience[Offset + 1] - TotalExperience;
	return Result;
}

FSCExperienceCurveQuery FSCExperienceCurve::LevelProgress(int64 TotalExperience) const
{
	FSCExperienceCurveQuery Result = BeginQuery();
	const int32 Offset = ReachableOffset(TotalExperience);
	if (Offset == CumulativeExperience.Num() - 1)
	{
		Result.Ratio = 1.0;
		return Result;
	}
	const int64 Required = CumulativeExperience[Offset + 1] - CumulativeExperience[Offset];
	const int64 Surplus = TotalExperience - CumulativeExperience[Offset];
	Result.Ratio =
		Required <= 0 ? 1.0 : FMath::Clamp(static_cast<double>(Surplus) / static_cast<double>(Required), 0.0, 1.0);
	return Result;
}

bool FSCExperienceCurve::EvaluatePoint(int32 Level, int64& OutValue) const
{
	if (PointLevels.Num() == 0)
	{
		return false;
	}
	double Value = 0.0;
	if (Level <= PointLevels[0])
	{
		Value = PointValues[0];
	}
	else if (Level >= PointLevels.Last())
	{
		Value = PointValues.Last();
	}
	else
	{
		int32 Low = 0;
		int32 High = PointLevels.Num() - 1;
		while (Low + 1 < High)
		{
			const int32 Middle = (Low + High) / 2;
			if (PointLevels[Middle] <= Level)
			{
				Low = Middle;
			}
			else
			{
				High = Middle;
			}
		}
		const int32 Left = PointLevels[Low];
		const int32 Right = PointLevels[High];
		const double Alpha = static_cast<double>(Level - Left) / static_cast<double>(Right - Left);
		Value = FMath::Lerp(PointValues[Low], PointValues[High], Alpha);
	}
	if (!FMath::IsFinite(Value) || FMath::Abs(Value) > static_cast<double>(MAX_int64 / 2))
	{
		return false;
	}
	OutValue = SCProgression::RoundHalfAwayFromZero(Value);
	return true;
}

bool FSCExperienceCurveLibrary::Compile(
	const TMap<FString, FSCExperienceCurveDefinition>& Definitions, TArray<FString>& OutErrors)
{
	OutErrors.Reset();
	TMap<FString, FSCExperienceCurve> Candidate;
	TArray<FString> Keys;
	Definitions.GetKeys(Keys);
	Keys.Sort();
	for (const FString& CurveKey : Keys)
	{
		FSCExperienceCurve Curve;
		FString Error;
		if (!Curve.Compile(Definitions.FindChecked(CurveKey), Error))
		{
			OutErrors.Add(Error);
			continue;
		}
		Candidate.Add(CurveKey, MoveTemp(Curve));
	}
	if (!OutErrors.IsEmpty())
	{
		return false;
	}
	Curves = MoveTemp(Candidate);
	return true;
}

const FSCExperienceCurve* FSCExperienceCurveLibrary::Find(const FString& CurveKey) const
{
	return Curves.Find(CurveKey);
}

FSCExperienceCurveQuery FSCExperienceCurveLibrary::UnknownCurve(const FString& CurveKey, int32 Level) const
{
	FSCExperienceCurveQuery Result;
	Result.Status = ESCExperienceCurveStatus::UnknownCurve;
	Result.CurveKey = CurveKey;
	Result.Level = Level;
	return Result;
}
