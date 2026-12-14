#pragma once

#include "Enums/Progression/SCExperienceCurveEnums.h"

#include "CoreMinimal.h"
#include "Data/Definitions/SCProgressionDefinitions.h"

struct FSCExperienceCurveQuery
{
	ESCExperienceCurveStatus Status = ESCExperienceCurveStatus::UnknownCurve;
	FString CurveKey;
	int32 Level = 0;
	int64 Value = 0;
	double Ratio = 0.0;

	bool IsOk() const
	{
		return Status == ESCExperienceCurveStatus::Ok;
	}
	FString Describe() const;
};

/** Immutable compiled curve. All queries are const and share no mutable cursor. */
class FSCExperienceCurve
{
  public:
	bool Compile(const FSCExperienceCurveDefinition& Definition, FString& OutError);

	FSCExperienceCurveQuery MinLevel() const;
	FSCExperienceCurveQuery MaxLevel() const;
	FSCExperienceCurveQuery TotalExperienceToLevel(int32 Level) const;
	FSCExperienceCurveQuery ExperienceRequired(int32 CurrentLevel) const;
	FSCExperienceCurveQuery ReachableLevel(int64 TotalExperience) const;
	FSCExperienceCurveQuery SurplusExperience(int64 TotalExperience) const;
	FSCExperienceCurveQuery MissingExperience(int64 TotalExperience) const;
	FSCExperienceCurveQuery LevelProgress(int64 TotalExperience) const;

  private:
	FSCExperienceCurveQuery BeginQuery(int32 Level = 0) const;
	int32 ReachableOffset(int64 TotalExperience) const;
	bool EvaluatePoint(int32 Level, int64& OutValue) const;

	FString Key;
	int32 MinimumLevel = 0;
	int32 MaximumLevel = 0;
	TArray<int32> PointLevels;
	TArray<double> PointValues;
	TArray<int64> CumulativeExperience;
};

class FSCExperienceCurveLibrary
{
  public:
	bool Compile(const TMap<FString, FSCExperienceCurveDefinition>& Definitions, TArray<FString>& OutErrors);
	const FSCExperienceCurve* Find(const FString& CurveKey) const;
	FSCExperienceCurveQuery UnknownCurve(const FString& CurveKey, int32 Level = 0) const;

  private:
	TMap<FString, FSCExperienceCurve> Curves;
};
