#include "Data/Definitions/SCProgressionDefinitions.h"
#include "Domain/Progression/SCExperienceCurve.h"

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCImportedDefinitionsTest,
	"SC.Domain.Definitions.ImportedBaselineIsCompleteAndLocated",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCImportedDefinitionsTest::RunTest(const FString& Parameters)
{
	const FSCProgressionDefinitionCatalog Catalog = CreateImportedProgressionDefinitions();
	TestEqual(TEXT("Eight character/equipment curves are imported"), Catalog.ExperienceCurves.Num(), 8);
	TestEqual(TEXT("Four character templates are imported"), Catalog.Characters.Num(), 4);
	TestEqual(TEXT("Eleven real source equipment fixtures are imported"), Catalog.EquipmentFixtures.Num(), 11);
	TestEqual(
		TEXT("The documented source commit is preserved"),
			Catalog.SourceCommit,
			TEXT("987c87d5a0298ba64bef40f56f95c486b1f2f1ea"));
	TestEqual(TEXT("The content digest is preserved"), Catalog.ContentDigest.Len(), 64);
	const TArray<FSCDefinitionIssue> Issues = Catalog.Validate();
	if (!TestTrue(TEXT("Runtime catalog validation succeeds"), Issues.IsEmpty()) && !Issues.IsEmpty())
	{
		AddError(Issues[0].ToString());
	}
	FSCProgressionDefinitionCatalog Corrupt = Catalog;
	Corrupt.Characters.FindChecked(TEXT("CH_0001")).ExperienceCurveKey = TEXT("Exp.Missing");
	TestFalse(TEXT("Dangling references are rejected"), Corrupt.Validate().IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCRealExperienceCurveTest,
	"SC.Domain.Experience.RealSourceInterpolationAndQueries",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCRealExperienceCurveTest::RunTest(const FString& Parameters)
{
	FSCExperienceCurve Curve;
	FString Error;
	if (!TestTrue(
			TEXT("Real Exp.Output compiles"),
				Curve.Compile(
					CreateImportedProgressionDefinitions().ExperienceCurves.FindChecked(TEXT("Exp.Output")), Error)))
	{
		AddError(Error);
		return false;
	}
	TestEqual(TEXT("Lv1 requirement"), Curve.ExperienceRequired(1).Value, 100LL);
	TestEqual(TEXT("Lv9 sparse interpolation"), Curve.ExperienceRequired(9).Value, 689LL);
	TestEqual(TEXT("Lv19 sparse interpolation"), Curve.ExperienceRequired(19).Value, 1426LL);
	TestEqual(TEXT("Cumulative Lv20"), Curve.TotalExperienceToLevel(20).Value, 14500LL);
	TestEqual(TEXT("Cumulative Lv40"), Curve.TotalExperienceToLevel(40).Value, 106250LL);
	TestEqual(TEXT("One below Lv2 threshold"), Curve.ReachableLevel(99).Value, 1LL);
	TestEqual(TEXT("At Lv2 threshold"), Curve.ReachableLevel(100).Value, 2LL);
	TestEqual(TEXT("One below Lv20 threshold"), Curve.ReachableLevel(14499).Value, 19LL);
	TestEqual(TEXT("At Lv20 threshold"), Curve.ReachableLevel(14500).Value, 20LL);
	TestEqual(TEXT("Huge experience clamps to maximum"), Curve.ReachableLevel(MAX_int64).Value, 120LL);
	TestEqual(TEXT("Negative experience reaches minimum"), Curve.ReachableLevel(-5).Value, 1LL);
	TestEqual(TEXT("Surplus at exact threshold"), Curve.SurplusExperience(14500).Value, 0LL);
	TestEqual(TEXT("Surplus between levels"), Curve.SurplusExperience(15250).Value, 750LL);
	TestEqual(TEXT("Missing at Lv20"), Curve.MissingExperience(14500).Value, 1500LL);
	TestEqual(TEXT("Missing at maximum"), Curve.MissingExperience(MAX_int64).Value, 0LL);
	TestTrue(TEXT("Half-level progress"), FMath::IsNearlyEqual(Curve.LevelProgress(15250).Ratio, 0.5));
	TestEqual(TEXT("Maximum progress"), Curve.LevelProgress(MAX_int64).Ratio, 1.0);
	TestTrue(
		TEXT("Maximum requirement has a distinct status"),
			Curve.ExperienceRequired(120).Status == ESCExperienceCurveStatus::MaxLevelReached);
	TestTrue(
		TEXT("Out-of-range level has a distinct status"),
			Curve.TotalExperienceToLevel(121).Status == ESCExperienceCurveStatus::LevelOutOfRange);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCNegativeAndCumulativeCurveTest,
	"SC.Domain.Experience.NegativeLevelsAndCumulativeCurves",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCNegativeAndCumulativeCurveTest::RunTest(const FString& Parameters)
{
	FSCExperienceCurveDefinition Negative;
	Negative.CurveKey = TEXT("Test.Negative");
	Negative.CurveType = TEXT("PerLevel");
	Negative.MinLevel = -3;
	Negative.MaxLevel = 2;
	Negative.Points = {{-3, 10.0}, {-2, 20.0}, {0, 40.0}, {2, 100.0}};
	FSCExperienceCurve NegativeCurve;
	FString Error;
	TestTrue(TEXT("Negative levels are valid data"), NegativeCurve.Compile(Negative, Error));
	TestEqual(TEXT("Negative-level cumulative value"), NegativeCurve.TotalExperienceToLevel(-1).Value, 30LL);
	TestEqual(TEXT("Negative-level requirement"), NegativeCurve.ExperienceRequired(-2).Value, 20LL);
	TestEqual(TEXT("169 reaches level 1"), NegativeCurve.ReachableLevel(169).Value, 1LL);
	TestEqual(TEXT("170 reaches level 2"), NegativeCurve.ReachableLevel(170).Value, 2LL);
	TestEqual(TEXT("Below minimum remains a valid query"), NegativeCurve.ReachableLevel(-100).Value, -3LL);
	TestTrue(TEXT("Negative-level progress"), FMath::IsNearlyEqual(NegativeCurve.LevelProgress(40).Ratio, 1.0 / 3.0));

	FSCExperienceCurveDefinition Cumulative;
	Cumulative.CurveKey = TEXT("Test.Cumulative");
	Cumulative.CurveType = TEXT("Cumulative");
	Cumulative.MinLevel = 1;
	Cumulative.MaxLevel = 10;
	Cumulative.Points = {{1, 0.0}, {6, 300.0}, {11, 900.0}};
	FSCExperienceCurve CumulativeCurve;
	TestTrue(TEXT("Cumulative curve compiles"), CumulativeCurve.Compile(Cumulative, Error));
	TestEqual(TEXT("First segment interpolation"), CumulativeCurve.TotalExperienceToLevel(5).Value, 240LL);
	TestEqual(TEXT("Second segment interpolation"), CumulativeCurve.TotalExperienceToLevel(7).Value, 420LL);
	TestEqual(TEXT("Cumulative requirement"), CumulativeCurve.ExperienceRequired(6).Value, 120LL);
	TestEqual(TEXT("Cumulative reachable level"), CumulativeCurve.ReachableLevel(300).Value, 6LL);

	// Match curve G in Godot's exp_system_smoke.gd compile-validation cases.
	Cumulative.MaxLevel = 3;
	Cumulative.Points = {{1, 100.0}, {2, 50.0}};
	TestFalse(TEXT("Non-monotonic cumulative data is rejected"), CumulativeCurve.Compile(Cumulative, Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCRealEquipmentCurveTest,
	"SC.Domain.Experience.RealEquipmentCaps",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCRealEquipmentCurveTest::RunTest(const FString& Parameters)
{
	const FSCProgressionDefinitionCatalog Catalog = CreateImportedProgressionDefinitions();
	const TPair<FString, int64> Expected[] = {
		{TEXT("Equip.OneStar"), 1000},
		 {TEXT("Equip.TwoStar"), 3300},
		  {TEXT("Equip.ThreeStar"), 15750},
		   {TEXT("Equip.FourStar"), 29000},
			{TEXT("Equip.FiveStar"), 66000},
		   };
	for (const TPair<FString, int64>& Pair : Expected)
	{
		FSCExperienceCurve Curve;
		FString Error;
		TestTrue(
			TEXT("Equipment curve compiles"), Curve.Compile(Catalog.ExperienceCurves.FindChecked(Pair.Key), Error));
		TestEqual(
			Pair.Key +
			TEXT(" maximum experience"), Curve.TotalExperienceToLevel(Curve.MaxLevel().Value).Value, Pair.Value);
	}
	return true;
}

#endif
