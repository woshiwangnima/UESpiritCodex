#if WITH_DEV_AUTOMATION_TESTS
#include "Game/Adventure/SCAdventureCoordinator.h"
#include "Domain/BattleSession/SCBattleSession.h"
#include "Misc/AutomationTest.h"
#include "Domain/Warp/SCWarp.h"
#include "Misc/Paths.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCAdventureJourney,
	"SpiritCodex.Adventure.PersistenceJourney",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSCAdventureJourney::RunTest(const FString&)
{
	const FString Root = FPaths::AutomationTransientDir() / FGuid::NewGuid().ToString();
	auto Files = MakeShared<FSCFaultInjectingFileBackend>(MakeShared<FSCNativeFileBackend>());
	auto Open = [&]() { return FSCAdventureCoordinator(MakeShared<FSCSaveSlotStore>(Root, Files), TEXT("journey")); };
	FVector Spawn(1, 0, 2), Lookout(88, 0, 33);
	{
		auto A = Open();
		if (!TestTrue(TEXT("create"), A.NewProfile(Spawn)))
		{
			return false;
		}
		auto P = A.ProjectProgress();
		for (int I = 0; I < 9; ++I)
		{
			P.Tap(true, true, false, I * 100);
		}
		if (!TestTrue(TEXT("tutorial"), A.SaveProgress(P, Spawn)) || !TestTrue(TEXT("recruit"), A.Recruit(Spawn)))
		{
			return false;
		}
		const FVector Chest(-2926, 0, -560);
		TestFalse(TEXT("out of range"), A.OpenRunChest(Spawn));
		Files->FailNext(ESCPersistenceIoOperation::Write, TEXT("adventure.scb"));
		TestFalse(TEXT("chest publication failed"), A.OpenRunChest(Chest));
		TestEqual(TEXT("failed chest leaves credits"), A.State().Credits, 0);
		TestTrue(TEXT("chest retry"), A.OpenRunChest(Chest));
		TestFalse(TEXT("chest repeat"), A.OpenRunChest(Chest));
		TestFalse(TEXT("wrong skill"), A.CastReserve(TEXT("bogus"), Spawn));
		Files->FailNext(ESCPersistenceIoOperation::Write, TEXT("adventure.scb"));
		TestFalse(TEXT("failed spend"), A.CastReserve(A.ReserveSkill(), Spawn));
		TestEqual(TEXT("balance before"), A.ReservePoints(), 2);
		TestTrue(TEXT("cast"), A.CastReserve(A.ReserveSkill(), Spawn));
		TestFalse(TEXT("repeat"), A.CastReserve(A.ReserveSkill(), Spawn));
		TestEqual(TEXT("single debit"), A.ReservePoints(), 1);
		TestTrue(TEXT("impact starts encounter"), A.AdvanceReserve(.5f, Spawn, Lookout, true));
		TestFalse(TEXT("no duplicate impact"), A.AdvanceReserve(.5f, Spawn, Lookout, true));
		FSCBattleSession Duel(7);
		for (int I = 0; I < 200 && Duel.Outcome() == ESCDuelState::Running; ++I)
		{
			const bool Ally = Duel.CurrentActor() == TEXT("CH_0003");
			if (!TestTrue(
					TEXT("battle command"),
						Duel.Submit(
							Duel.CurrentActor(),
							Ally
							? TEXT("SK_YL_BA")
							: TEXT("SK_SLIME_BOUNCE"), Ally ? TEXT("slime_small"): TEXT("CH_0003")).IsEmpty()))
			{
				return false;
			}
		}
		if (!TestTrue(TEXT("victory"), Duel.Outcome() == ESCDuelState::Victory))
		{
			return false;
		}
		Files->FailNext(ESCPersistenceIoOperation::Write, TEXT("adventure.scb"));
		TestFalse(TEXT("failed candidate"), A.AwardLookout(Lookout));
		auto Previous = Open();
		if (!TestTrue(TEXT("previous head readable"), Previous.Continue()))
		{
			return false;
		}
		TestFalse(TEXT("no premature clearance"), Previous.State().bLookoutCleared);
		TestEqual(TEXT("no partial gold"), Previous.Balance(TEXT("gold")), int64(0));
		if (!TestTrue(TEXT("retry publication"), A.AwardLookout(Lookout)))
		{
			return false;
		}
	}
	auto Reload = Open();
	if (!TestTrue(TEXT("fresh coordinator reads disk"), Reload.Continue()))
	{
		return false;
	}
	TestFalse(TEXT("loaded chest already open"), Reload.OpenRunChest(FVector(-2926, 0, -560)));
	TestEqual(TEXT("chest credits once"), Reload.State().Credits, 100);
	TestEqual(TEXT("chest currency once"), Reload.Balance(TEXT("gacha_currency")), int64(10));
	TestEqual(TEXT("chest material once"), Reload.Balance(TEXT("MAT_ASC_1")), int64(1));
	TestTrue(TEXT("location"), Reload.State().Location == Lookout);
	TestEqual(TEXT("tutorial restored"), Reload.State().Taps, 9);
	TestTrue(TEXT("recruit restored"), Reload.State().Roster.Contains(TEXT("CH_0003")));
	TestTrue(TEXT("clearance"), Reload.State().bLookoutCleared);
	TestFalse(TEXT("duplicate refused"), Reload.AwardLookout(Lookout));
	TestEqual(TEXT("gold once"), Reload.Balance(TEXT("gold")), int64(60));
	TestEqual(TEXT("experience once"), Reload.Balance(TEXT("experience")), int64(120));
	FString Error;
	Files->DeleteDirectory(Root, Error);
	return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCProfilePullJourney,
	"SpiritCodex.Adventure.ProfilePullJourney",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSCProfilePullJourney::RunTest(const FString&)
{
	const FString Root = FPaths::AutomationTransientDir() / FGuid::NewGuid().ToString();
	auto Files = MakeShared<FSCFaultInjectingFileBackend>(MakeShared<FSCNativeFileBackend>());
	auto Open = [&]() { return FSCAdventureCoordinator(MakeShared<FSCSaveSlotStore>(Root, Files), TEXT("profile")); };
	FSCResourceLedger Probe;
	Probe.Balances.Add(TEXT("gacha_standard_ticket"), 20);
	int32 Seed = 0;
	for (; Seed < 1000; ++Seed)
	{
		SCWarp::FPlan P;
		SCWarp::Pull(
			Probe,
			TEXT("standard"),
				10,
				FRandomStream(Seed),
				[](const FString&) { return SCWarp::FOwnership{false, 5}; },
				FGuid::NewGuid(),
				TEXT("player"), P);
		if (P.Drops.ContainsByPredicate([](const auto& D) { return D.Item == TEXT("WP_0002"); }) &&
			P.Drops.ContainsByPredicate([](const auto& D) { return D.Item.StartsWith(TEXT("CH_")); }))
		{
			break;
		}
	}
	int64 Weapon = 0, Lead = 0;
	{
		auto A = Open();
		if (!A.NewProfile(FVector::ZeroVector))
		{
			return false;
		}
		FString Result;
		if (!TestEqual(
				TEXT("new profile tickets"),
					A.Balance(TEXT("gacha_standard_ticket")), int64(0)) ||
					!TestFalse(TEXT("unfunded pull refused"), A.PullStandard(Result, Seed)))
		{
			return false;
		}
		FSCSaveSlotStore Fixture(Root, Files);
		auto Saved = Fixture.ReadCommitted(TEXT("profile"));
		if (!Saved.bIsSuccess || !Saved.Snapshot.IsSet())
		{
			return false;
		}
		Saved.Snapshot->Resources.Balances.Add(TEXT("gacha_standard_ticket"), 20);
		if (!Fixture.PublishSnapshot(
				TEXT("profile"),
					Saved.Snapshot.GetValue(),
					TEXT("fixture"), Saved.CommitId, FGuid::NewGuid()).bIsSuccess ||
					!A.Continue())
		{
			return false;
		}
		Files->FailNext(ESCPersistenceIoOperation::Write, TEXT("adventure.scb"));
		TestFalse(TEXT("failed pull"), A.PullStandard(Result, Seed));
		TestEqual(TEXT("ticket retained"), A.Balance(TEXT("gacha_standard_ticket")), int64(20));
		for (int I = 0; I < 10; ++I)
		{
			if (!TestTrue(TEXT("pull"), A.PullStandard(Result, Seed)))
			{
				return false;
			}
		}
		Weapon = A.Instance(TEXT("WP_0002"));
		Lead = A.Balance(TEXT("party.lead"));
		if (!TestTrue(TEXT("distinct instances"), Weapon > 0 && Lead > 0 && Weapon != Lead))
		{
			return false;
		}
		TestTrue(TEXT("select member"), A.SelectLead(Lead));
		TestTrue(TEXT("equip"), A.BindWeapon(Weapon, Lead));
	}
	auto B = Open();
	if (!TestTrue(TEXT("reload"), B.Continue()))
	{
		return false;
	}
	TestEqual(TEXT("weapon instance"), B.Instance(TEXT("WP_0002")), Weapon);
	TestEqual(TEXT("owner"), B.Balance(TEXT("weapon.owner")), Lead);
	TestEqual(TEXT("tickets"), B.Balance(TEXT("gacha_standard_ticket")), int64(10));
	TestEqual(TEXT("weapon claim spent"), B.Balance(TEXT("claim.WP_0002")), int64(0));
	FString Error;
	Files->DeleteDirectory(Root, Error);
	return true;
}
#endif
