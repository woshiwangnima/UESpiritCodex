#include "Domain/Progression/SCProgressionSettlement.h"
#include "Domain/Progression/SCProgressionTypes.h"
#include "Tests/Progression/SCProgressionTestFixtures.h"

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCSimpleSettlementTest,
	"SC.Domain.Settlement.SimpleSourceAnchor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCSimpleSettlementTest::RunTest(const FString& Parameters)
{
	TUniquePtr<FSCProgressionAccount> Account = MakeProgressionTestAccount();
	if (!TestTrue(TEXT("Account initializes"), Account.IsValid()))
	{
		return false;
	}
	AddNeutralTestCharacter(*Account);
	const FSCSettlementResult Result = FSCProgressionSettlement(*Account).Settle(TEXT("CH_0001"));
	TestTrue(TEXT("Simple settlement succeeds"), Result.Result.IsSuccess());
	const TPair<FString, int64> Expected[] = {
		{TEXT("HP"), 100},
		 {TEXT("PATK"), 50},
		  {TEXT("MATK"), 40},
		   {TEXT("PDEF"), 30},
			{TEXT("MDEF"), 25},
			 {TEXT("SPD"), 100},
			};
	for (const TPair<FString, int64>& Pair : Expected)
	{
		TestEqual(Pair.Key + TEXT(" matches source SIMPLE"), Result.FinalStats.FindChecked(Pair.Key), Pair.Value);
	}
	TestEqual(TEXT("Template critical rate"), Result.AdvancedStats.FindChecked(TEXT("CritRate")), 5.0);
	TestEqual(TEXT("Template critical damage"), Result.AdvancedStats.FindChecked(TEXT("CritDamage")), 50.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCComplexSettlementTest,
	"SC.Domain.Settlement.ComplexSourceMultiplierAnchor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCComplexSettlementTest::RunTest(const FString& Parameters)
{
	TUniquePtr<FSCProgressionAccount> Account = MakeProgressionTestAccount();
	if (!TestTrue(TEXT("Account initializes"), Account.IsValid()))
	{
		return false;
	}
	FSCCharacterProgressionState& Character = AddNeutralTestCharacter(*Account);
	Character.Level = 40;
	Character.Aptitude = {
		{TEXT("HP"), 80},
		 {TEXT("PATK"), 60},
		  {TEXT("MATK"), 40},
		   {TEXT("PDEF"), 50},
			{TEXT("MDEF"), 50},
			 {TEXT("SPD"), 50},
			};
	Character.Nature = {
		{TEXT("HP"), TEXT("Up") },
		 {TEXT("PATK"), TEXT("Up") },
		  {TEXT("MATK"), TEXT("Down") },
		   {TEXT("PDEF"), TEXT("Neutral") },
			{TEXT("MDEF"), TEXT("Neutral") },
			 {TEXT("SPD"), TEXT("Neutral") },
			};
	Character.Effort = {
		{TEXT("HP"), 200},
		 {TEXT("PATK"), 200},
		  {TEXT("MATK"), 0},
		   {TEXT("PDEF"), 50},
			{TEXT("MDEF"), 50},
			 {TEXT("SPD"), 0},
			};
	const FSCSettlementResult Result = FSCProgressionSettlement(*Account).Settle(TEXT("CH_0001"));
	TestTrue(TEXT("Complex settlement succeeds"), Result.Result.IsSuccess());
	const TPair<FString, int64> Expected[] = {
		{TEXT("HP"), 578},
		 {TEXT("PATK"), 278},
		  {TEXT("MATK"), 160},
		   {TEXT("PDEF"), 152},
			{TEXT("MDEF"), 127},
			 {TEXT("SPD"), 120},
			};
	for (const TPair<FString, int64>& Pair : Expected)
	{
		TestEqual(
			Pair.Key + TEXT(" matches source complex anchor"), Result.FinalStats.FindChecked(Pair.Key), Pair.Value);
	}
	TestTrue(
		TEXT("HP aptitude multiplier"), FMath::IsNearlyEqual(Result.AptitudeMultipliers.FindChecked(TEXT("HP")), 1.06));
	TestTrue(TEXT("HP effort multiplier"), FMath::IsNearlyEqual(Result.EffortMultipliers.FindChecked(TEXT("HP")), 1.1));
	TestTrue(
		TEXT("HP nature multiplier"), FMath::IsNearlyEqual(Result.NatureMultipliers.FindChecked(TEXT("HP")), 1.09));
	Character.Effort.Add(TEXT("SPD"), 200);
	TestFalse(
		TEXT("Effort above the total cap is rejected"),
			FSCProgressionSettlement(*Account).Settle(TEXT("CH_0001")).Result.IsSuccess());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCSingleEquipmentSettlementTest,
	"SC.Domain.Settlement.RealSingleEquipmentAnchor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCSingleEquipmentSettlementTest::RunTest(const FString& Parameters)
{
	TUniquePtr<FSCProgressionAccount> Account = MakeProgressionTestAccount();
	if (!TestTrue(TEXT("Account initializes"), Account.IsValid()))
	{
		return false;
	}
	FSCCharacterProgressionState& Character = AddNeutralTestCharacter(*Account);
	Character.Level = 100;
	Account->StoreEquipmentFixture(TEXT("EQ_CH1_MASS"));
	TestTrue(TEXT("Real fixture equips"), Account->Equip(TEXT("CH_0001"), TEXT("EQ_CH1_MASS")).IsSuccess());
	const FSCSettlementResult Result = FSCProgressionSettlement(*Account).Settle(TEXT("CH_0001"));
	TestTrue(TEXT("Equipment settlement succeeds"), Result.Result.IsSuccess());
	const TPair<FString, int64> Expected[] = {
		{TEXT("HP"), 1432},
		 {TEXT("PATK"), 522},
		  {TEXT("MATK"), 400},
		   {TEXT("PDEF"), 330},
			{TEXT("MDEF"), 275},
			 {TEXT("SPD"), 150},
			};
	for (const TPair<FString, int64>& Pair : Expected)
	{
		TestEqual(
			Pair.Key + TEXT(" matches source equipment anchor"), Result.FinalStats.FindChecked(Pair.Key), Pair.Value);
	}
	TestEqual(
		TEXT("Fixture reaches Lv17 from total experience"), Result.EquipmentLevels.FindChecked(TEXT("EQ_CH1_MASS")), 17);
	TestTrue(
		TEXT("HP percent primary is 43.2"),
			FMath::IsNearlyEqual(Result.EquipmentContribution.BasicPercent.FindChecked(TEXT("HP")), 43.2));
	TestTrue(
		TEXT("Attack percent sub-stat is 4.32"),
			FMath::IsNearlyEqual(Result.EquipmentContribution.BasicPercent.FindChecked(TEXT("PATK")), 4.32));
	TestTrue(
		TEXT("Critical rate sub-stat is 3.24"),
			FMath::IsNearlyEqual(Result.EquipmentContribution.AdvancedFlat.FindChecked(TEXT("CritRate")), 3.24));
	TestTrue(
		TEXT("Critical damage sub-stat is 5.832"),
			FMath::IsNearlyEqual(Result.EquipmentContribution.AdvancedFlat.FindChecked(TEXT("CritDamage")), 5.832));
	TestTrue(
		TEXT("Final critical rate is 8.24"),
			FMath::IsNearlyEqual(Result.AdvancedStats.FindChecked(TEXT("CritRate")), 8.24));
	TestFalse(TEXT("One set piece activates no threshold"), Result.SuitThresholds.Contains(TEXT("SUIT_INNER_01")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCFullEquipmentSettlementTest,
	"SC.Domain.Settlement.RealFullLoadoutAndSuitAnchor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCFullEquipmentSettlementTest::RunTest(const FString& Parameters)
{
	TUniquePtr<FSCProgressionAccount> Account = MakeProgressionTestAccount();
	if (!TestTrue(TEXT("Account initializes"), Account.IsValid()))
	{
		return false;
	}
	FSCCharacterProgressionState& Character = AddNeutralTestCharacter(*Account);
	Character.Level = 100;
	for (const FString& Slot : {FString(
			 TEXT("MASS")),
			 FString(
				 TEXT("TIME")),
				 FString(
					 TEXT("SPACE")),
					 FString(
						 TEXT("QI")),
						 FString(
							 TEXT("SPIRIT")),
							 FString(TEXT("THOUGHT")), FString(TEXT("ACTION")), FString(TEXT("MOMENTUM"))})
	{
		const FString UniqueId = TEXT("EQ_CH1_") + Slot;
		TestTrue(TEXT("Real fixture stores: ") + UniqueId, Account->StoreEquipmentFixture(UniqueId).IsSuccess());
		TestTrue(TEXT("Real fixture equips: ") + UniqueId, Account->Equip(TEXT("CH_0001"), UniqueId).IsSuccess());
	}
	const FSCSettlementResult Result = FSCProgressionSettlement(*Account).Settle(TEXT("CH_0001"));
	TestTrue(TEXT("Full loadout settlement succeeds"), Result.Result.IsSuccess());
	const TPair<FString, int64> Expected[] = {
		{TEXT("HP"), 2549},
		 {TEXT("PATK"), 1419},
		  {TEXT("MATK"), 752},
		   {TEXT("PDEF"), 1000},
			{TEXT("MDEF"), 728},
			 {TEXT("SPD"), 316},
			};
	for (const TPair<FString, int64>& Pair : Expected)
	{
		TestEqual(
			Pair.Key +
			TEXT(" matches source full-loadout anchor"), Result.FinalStats.FindChecked(Pair.Key), Pair.Value);
	}
	TestEqual(TEXT("Inner suit has three pieces"), Result.SuitPieceCounts.FindChecked(TEXT("SUIT_INNER_01")), 3);
	TestEqual(TEXT("Outer suit has five pieces"), Result.SuitPieceCounts.FindChecked(TEXT("SUIT_CRIT_01")), 5);
	TestTrue(
		TEXT("Inner two-piece threshold activates"),
			Result.SuitThresholds.FindChecked(TEXT("SUIT_INNER_01")).Contains(2));
	TestTrue(
		TEXT("Inner three-piece threshold activates"),
			Result.SuitThresholds.FindChecked(TEXT("SUIT_INNER_01")).Contains(3));
	TestTrue(
		TEXT("Outer two-piece growth threshold activates"),
			Result.SuitThresholds.FindChecked(TEXT("SUIT_CRIT_01")).Contains(2));
	TestTrue(
		TEXT("Outer four-piece threshold is recorded"),
			Result.SuitThresholds.FindChecked(TEXT("SUIT_CRIT_01")).Contains(4));
	TestTrue(
		TEXT("Suit HP flat contributes 100"),
			FMath::IsNearlyEqual(Result.ExternalModifiers.BasicFlat.FindChecked(TEXT("HP")), 938.95));
	TestTrue(
		TEXT("Suit HP percent contributes 10 beyond equipment"),
			FMath::IsNearlyEqual(Result.ExternalModifiers.BasicPercent.FindChecked(TEXT("HP")), 60.976));
	TestTrue(
		TEXT("Final critical rate matches source"),
			FMath::IsNearlyEqual(Result.AdvancedStats.FindChecked(TEXT("CritRate")), 60.952));
	TestTrue(
		TEXT("Final critical damage matches source"),
			FMath::IsNearlyEqual(Result.AdvancedStats.FindChecked(TEXT("CritDamage")), 80.456));
	const FSCSettlementResult Repeated = FSCProgressionSettlement(*Account).Settle(TEXT("CH_0001"));
	for (const FString& Stat : SCProgression::BasicStats())
	{
		TestEqual(
			TEXT("Repeated settlement is deterministic: ") + Stat,
				Repeated.FinalStats.FindChecked(Stat),
				Result.FinalStats.FindChecked(Stat));
	}
	return true;
}

#endif
