#include "Domain/Progression/SCProgressionAccount.h"
#include "Tests/Progression/SCProgressionTestFixtures.h"

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCCharacterExperienceTest,
	"SC.Domain.Progression.ExperienceCapInjectionAndAscension",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCCharacterExperienceTest::RunTest(const FString& Parameters)
{
	TUniquePtr<FSCProgressionAccount> Account = MakeProgressionTestAccount();
	if (!TestTrue(TEXT("Account initializes"), Account.IsValid()))
	{
		return false;
	}
	AddNeutralTestCharacter(*Account);
	FSCExperienceApplyResult Small = Account->ApplyExperience(TEXT("CH_0001"), 100);
	TestTrue(TEXT("100 experience succeeds"), Small.Result.IsSuccess());
	TestEqual(TEXT("100 experience reaches Lv2"), Small.ToLevel, 2);
	TestEqual(TEXT("Exactly one level is gained"), Small.LevelsGained, 1);
	TestEqual(TEXT("No experience is left over"), Small.Leftover, 0LL);

	Account = MakeProgressionTestAccount();
	FSCCharacterProgressionState& Character = AddNeutralTestCharacter(*Account);
	const FSCExperienceApplyResult Applied = Account->ApplyExperience(TEXT("CH_0001"), 106250);
	TestTrue(TEXT("Large grant succeeds"), Applied.Result.IsSuccess());
	TestEqual(TEXT("Large grant stops at the first ascension cap"), Applied.ToLevel, 19);
	TestEqual(TEXT("The source anchor gains 18 levels"), Applied.LevelsGained, 18);
	TestEqual(TEXT("Only 14785 experience is absorbed"), Applied.ExperienceGained, 14785LL);
	TestEqual(TEXT("91465 experience remains outside the cap"), Applied.Leftover, 91465LL);
	TestEqual(TEXT("Ascension-adjusted Lv19 requirement is 1711"), Character.Experience, 1711LL);
	TestTrue(TEXT("Cap state is visible"), Applied.bAtAscensionCap && Account->IsAtCap(TEXT("CH_0001")));

	TestTrue(TEXT("Ascension credits are granted"), Account->GrantCredits(10000).IsSuccess());
	TestTrue(TEXT("Ascension materials are granted"), Account->GrantMaterial(TEXT("MAT_ASC_1"), 3).IsSuccess());
	const FSCAscensionResult Ascended = Account->Ascend(TEXT("CH_0001"));
	TestTrue(TEXT("Ready character ascends"), Ascended.Result.IsSuccess());
	TestEqual(TEXT("New phase is 1"), Ascended.NewPhase, 1);
	TestEqual(TEXT("Ascension moves to Lv20"), Character.Level, 20);
	TestEqual(TEXT("Experience resets after ascension"), Character.Experience, 0LL);
	TestEqual(TEXT("Next cap is Lv39"), Ascended.NewLevelCap, 39);
	TestEqual(TEXT("Exact credits are consumed"), Account->GetCredits(), 0LL);
	TestEqual(TEXT("Exact materials are consumed"), Account->GetMaterialCount(TEXT("MAT_ASC_1")), 0);
	const FSCAscensionResult Rejected = Account->Ascend(TEXT("CH_0001"));
	TestFalse(TEXT("A second immediate ascension is rejected"), Rejected.Result.IsSuccess());
	TestEqual(TEXT("Rejected ascension does not mutate phase"), Character.Ascension, 1);

	Character.Level = 19;
	Character.Ascension = 0;
	const int64 Required = Account->CharacterExperienceRequired(TEXT("CH_0001")).Value;
	Character.Experience = Required - 1;
	TestTrue(TEXT("Stored experience is granted"), Account->GrantStoredExperience(5000).IsSuccess());
	const FSCExperienceApplyResult Injected = Account->InjectStoredExperience(TEXT("CH_0001"), 5000);
	TestTrue(TEXT("Stored injection succeeds"), Injected.Result.IsSuccess());
	TestEqual(TEXT("Only the one missing experience is deducted"), Injected.ExperienceGained, 1LL);
	TestEqual(TEXT("4999 stored experience remains"), Account->GetStoredExperience(), 4999LL);
	TestEqual(TEXT("Injection leaves the cap filled"), Character.Experience, Required);
	const FSCExperienceApplyResult Negative = Account->ApplyExperience(TEXT("CH_0001"), -1);
	TestFalse(TEXT("Negative experience is rejected"), Negative.Result.IsSuccess());
	TestEqual(TEXT("Rejected negative input does not mutate experience"), Character.Experience, Required);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCBattleExperienceTest,
	"SC.Domain.Progression.BattleOverflowAndFinalAscension",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCBattleExperienceTest::RunTest(const FString& Parameters)
{
	TUniquePtr<FSCProgressionAccount> Account = MakeProgressionTestAccount();
	if (!TestTrue(TEXT("Account initializes"), Account.IsValid()))
	{
		return false;
	}
	Account->AddCharacter(TEXT("CH_0002"));
	FSCCharacterProgressionState* Tank = Account->FindCharacter(TEXT("CH_0002"));
	Tank->Level = 119;
	Tank->Ascension = 5;
	const int64 Required = Account->CharacterExperienceRequired(TEXT("CH_0002")).Value;
	Tank->Experience = Required - 1;
	const FSCBattleExperienceResult Battle = Account->SettleBattleExperience({TEXT("CH_0002") }, 101);
	TestTrue(TEXT("Battle settlement succeeds"), Battle.Result.IsSuccess());
	Tank = Account->FindCharacter(TEXT("CH_0002"));
	TestEqual(TEXT("Only one experience is absorbed at the cap"), Tank->Experience, Required);
	TestEqual(TEXT("100 overflow becomes 50 stored experience"), Battle.Stored, 50LL);
	TestEqual(TEXT("Account receives the same 50"), Account->GetStoredExperience(), 50LL);
	TestEqual(TEXT("No proxy distribution is possible at the cap"), Battle.ProxyDistributed, 0LL);
	TestEqual(TEXT("One character result is emitted"), Battle.Characters.Num(), 1);
	TestEqual(TEXT("Per-character overflow is 50"), Battle.Characters[0].Overflow, 50LL);

	Account->GrantCredits(240000);
	Account->GrantMaterial(TEXT("MAT_ASC_4"), 8);
	const FSCAscensionResult Final = Account->Ascend(TEXT("CH_0002"));
	TestTrue(TEXT("Final ascension succeeds"), Final.Result.IsSuccess());
	TestEqual(TEXT("Final phase is 6"), Final.NewPhase, 6);
	TestEqual(TEXT("Final ascension reaches Lv120"), Tank->Level, 120);
	TestEqual(TEXT("Stored experience is untouched by ascension"), Account->GetStoredExperience(), 50LL);
	TestEqual(TEXT("Final ascension consumes all exact credits"), Account->GetCredits(), 0LL);
	TestEqual(TEXT("Final ascension consumes all exact materials"), Account->GetMaterialCount(TEXT("MAT_ASC_4")), 0);

	const FSCBattleExperienceResult MaxBattle = Account->SettleBattleExperience({TEXT("CH_0002") }, 2);
	TestTrue(TEXT("Maximum-level battle settlement succeeds"), MaxBattle.Result.IsSuccess());
	Tank = Account->FindCharacter(TEXT("CH_0002"));
	TestEqual(TEXT("Two overflow experience rounds to one"), MaxBattle.Stored, 1LL);
	TestEqual(TEXT("Maximum-level character remains at Lv120"), Tank->Level, 120);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCEquipmentOwnershipTest,
	"SC.Domain.Progression.EquipmentOwnershipAndWearLevel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCEquipmentOwnershipTest::RunTest(const FString& Parameters)
{
	TUniquePtr<FSCProgressionAccount> Account = MakeProgressionTestAccount();
	if (!TestTrue(TEXT("Account initializes"), Account.IsValid()))
	{
		return false;
	}
	FSCCharacterProgressionState& First = AddNeutralTestCharacter(*Account);
	Account->AddCharacter(TEXT("CH_0002"));
	FSCCharacterProgressionState& Second = *Account->FindCharacter(TEXT("CH_0002"));
	TestTrue(
		TEXT("Real EQ_CH1_MASS fixture is stored"), Account->StoreEquipmentFixture(TEXT("EQ_CH1_MASS")).IsSuccess());
	TestFalse(
		TEXT("Lv1 cannot wear the five-star fixture"), Account->Equip(TEXT("CH_0001"), TEXT("EQ_CH1_MASS")).IsSuccess());
	TestFalse(TEXT("Rejected equip leaves the slot empty"), First.ActiveLoadout.Contains(TEXT("Mass")));
	First.Level = 100;
	TestTrue(TEXT("Lv100 can wear the fixture"), Account->Equip(TEXT("CH_0001"), TEXT("EQ_CH1_MASS")).IsSuccess());
	TestEqual(
		TEXT("Active loadout records the instance"), First.ActiveLoadout.FindRef(TEXT("Mass")), TEXT("EQ_CH1_MASS"));
	TestEqual(
		TEXT("Instance records its owner"), Account->FindEquipment(TEXT("EQ_CH1_MASS"))->EquippedBy, TEXT("CH_0001"));
	TestFalse(
		TEXT("Wrong slot is rejected"), Account->Equip(TEXT("CH_0001"), TEXT("EQ_CH1_MASS"), TEXT("Time")).IsSuccess());
	Second.Level = 100;
	TestTrue(
		TEXT("Equipment transfers to another character"),
			Account->Equip(TEXT("CH_0002"), TEXT("EQ_CH1_MASS")).IsSuccess());
	TestFalse(TEXT("Transfer releases the original slot"), First.ActiveLoadout.Contains(TEXT("Mass")));
	TestEqual(
		TEXT("Transfer updates the unique owner"),
			Account->FindEquipment(TEXT("EQ_CH1_MASS"))->EquippedBy, TEXT("CH_0002"));
	TestTrue(TEXT("Unequip succeeds"), Account->Unequip(TEXT("CH_0002"), TEXT("Mass")).IsSuccess());
	TestFalse(TEXT("Unequip clears the slot"), Second.ActiveLoadout.Contains(TEXT("Mass")));
	TestTrue(TEXT("Unequip clears ownership"), Account->FindEquipment(TEXT("EQ_CH1_MASS"))->EquippedBy.IsEmpty());
	TestFalse(TEXT("Repeated unequip is rejected"), Account->Unequip(TEXT("CH_0002"), TEXT("Mass")).IsSuccess());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCEquipmentEnhancementTest,
	"SC.Domain.Progression.EquipmentEnhancementRealFixturesAndRollback",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSCEquipmentEnhancementTest::RunTest(const FString& Parameters)
{
	TUniquePtr<FSCProgressionAccount> Account = MakeProgressionTestAccount();
	if (!TestTrue(TEXT("Account initializes"), Account.IsValid()))
	{
		return false;
	}
	Account->StoreEquipmentFixture(TEXT("EQ_CH1_MASS"));
	Account->FindEquipment(TEXT("EQ_CH1_MASS"))->TotalExperience = 0;
	FSCScriptedProgressionRandom RevealRandom({0}, {});
	const FSCEquipmentEnhancementResult Preview = Account->PreviewEnhancement(TEXT("EQ_CH1_MASS"), 500);
	TestTrue(TEXT("Enhancement preview succeeds"), Preview.Result.IsSuccess());
	TestEqual(TEXT("Preview actual experience"), Preview.ActualExperience, 500LL);
	TestEqual(TEXT("Preview five-star gold cost"), Preview.GoldCost, 2500LL);
	TestEqual(TEXT("Lv1 to Lv2 crosses one prime"), Preview.EnhancementCount, 1);
	TestEqual(
		TEXT("Preview does not mutate total experience"),
			Account->FindEquipment(TEXT("EQ_CH1_MASS"))->TotalExperience, 0LL);
	const FSCEquipmentEnhancementResult Rejected = Account->EnhanceEquipment(TEXT("EQ_CH1_MASS"), 500, RevealRandom);
	TestFalse(TEXT("Insufficient credits reject enhancement"), Rejected.Result.IsSuccess());
	TestEqual(
		TEXT("Rejected enhancement leaves experience unchanged"),
			Account->FindEquipment(TEXT("EQ_CH1_MASS"))->TotalExperience, 0LL);
	Account->GrantCredits(2500);
	FSCScriptedProgressionRandom RevealRandomAgain({0}, {});
	const FSCEquipmentEnhancementResult Enhanced =
		Account->EnhanceEquipment(TEXT("EQ_CH1_MASS"), 500, RevealRandomAgain);
	TestTrue(TEXT("Funded enhancement succeeds"), Enhanced.Result.IsSuccess());
	TestEqual(TEXT("Enhancement reaches Lv2"), Enhanced.NewLevel, 2);
	TestEqual(TEXT("Exact five-star cost is deducted"), Account->GetCredits(), 0LL);
	const FSCSubStatDefinition& Revealed =
		Account->FindEquipment(TEXT("EQ_CH1_MASS"))->SubStats.FindChecked(TEXT("SpeedFlat"));
	TestFalse(TEXT("Hidden speed sub-stat is revealed"), Revealed.bInitiallyHidden);
	TestEqual(TEXT("Revealed sub-stat receives one High tier"), Revealed.Tiers.Num(), 1);
	TestEqual(TEXT("Reveal tier is High"), Revealed.Tiers[0], TEXT("High"));

	Account->StoreEquipmentFixture(TEXT("EQ_LOW_001"));
	Account->GrantCredits(1000);
	FSCScriptedProgressionRandom VisibleRandom({0, 1, 0}, {0.0, 0.5, 0.999999});
	const FSCEquipmentEnhancementResult Low = Account->EnhanceEquipment(TEXT("EQ_LOW_001"), 1500, VisibleRandom);
	TestTrue(TEXT("One-star capped enhancement succeeds"), Low.Result.IsSuccess());
	TestEqual(TEXT("One-star cap accepts only 1000"), Low.ActualExperience, 1000LL);
	TestEqual(TEXT("One-star cap reports 500 overflow"), Low.OverflowExperience, 500LL);
	TestEqual(TEXT("One-star cap reaches Lv5"), Low.NewLevel, 5);
	TestEqual(TEXT("Lv1 to Lv5 crosses three prime levels"), Low.EnhancementCount, 3);
	const FSCEquipmentProgressionState& LowItem = *Account->FindEquipment(TEXT("EQ_LOW_001"));
	int32 TierCount = 0;
	for (const TPair<FString, FSCSubStatDefinition>& Pair : LowItem.SubStats)
	{
		TierCount += Pair.Value.Tiers.Num();
	}
	TestEqual(TEXT("Three deterministic tiers are appended"), TierCount, 5);
	TestEqual(TEXT("One-star gold cost is exact"), Account->GetCredits(), 0LL);
	const FSCEquipmentEnhancementResult AtCap = Account->PreviewEnhancement(TEXT("EQ_LOW_001"), 500);
	TestEqual(TEXT("Full equipment accepts no more experience"), AtCap.ActualExperience, 0LL);
	TestEqual(TEXT("Full equipment reports all requested experience as overflow"), AtCap.OverflowExperience, 500LL);
	return true;
}

#endif
