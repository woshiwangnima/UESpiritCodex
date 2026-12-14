#include "Domain/Warp/SCWarp.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCWarpRulesTest,
	"SpiritCodex.Warp.SourceRules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSCWarpRulesTest::RunTest(const FString&)
{
	using namespace SCWarp;
	FSCResourceLedger Ledger;
	FPlan Plan;
	const FGuid Tx(1, 2, 3, 4);
	const FString Pool = TEXT("limited"), User = TEXT("test");
	Ledger.Balances.Add(TEXT("gacha_currency"), 159);
	TestFalse(TEXT("159 cannot buy one ticket"), Exchange(Ledger, Pool, 1, Tx, User, Plan));
	Ledger.Balances.Add(TEXT("gacha_currency"), 160);
	if (!TestTrue(TEXT("160 buys one ticket"), Exchange(Ledger, Pool, 1, Tx, User, Plan)))
	{
		return false;
	}
	for (const auto& D : Plan.Request.Deltas)
	{
		Ledger.Balances.FindOrAdd(D.ResourceId) += D.Delta;
	}
	TestEqual(TEXT("currency spent"), Ledger.Balances.FindRef(TEXT("gacha_currency")), int64(0));
	Ledger.Balances.Add(TEXT("warp.limited.five_counter"), 89);
	Ledger.Balances.Add(TEXT("warp.limited.four_counter"), 9);
	Ledger.Balances.Add(TEXT("warp.limited.five_guaranteed"), 1);
	Ledger.Balances.Add(TEXT("specific_lifeblood.CH_0004"), 2);
	const FRandomStream Random(12);
	auto Owned = [](const FString&) { return FOwnership{true, 2}; };
	TestFalse(TEXT("unfunded batch fails"), Pull(Ledger, Pool, 10, Random, Owned, Tx, User, Plan));
	if (!TestTrue(TEXT("funded hard pity"), Pull(Ledger, Pool, 1, Random, Owned, Tx, User, Plan)))
	{
		return false;
	}
	if (!TestEqual(TEXT("one result"), Plan.Drops.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("five takes precedence"), Plan.Drops[0].Item, FString(TEXT("CH_0004")));
	TestEqual(
		TEXT("awakening materials cover remaining levels"), Plan.Drops[0].Granted, FString(TEXT("resonance_lifeblood")));
	for (const auto& D : Plan.Request.Deltas)
	{
		Ledger.Balances.FindOrAdd(D.ResourceId) += D.Delta;
	}
	for (const TCHAR* Key : {TEXT("gacha_limited_ticket"),
			 TEXT("warp.limited.five_counter"), TEXT("warp.limited.four_counter"), TEXT("warp.limited.five_guaranteed")})
	{
		TestEqual(Key, Ledger.Balances.FindRef(Key), int64(0));
	}
	TestTrue(TEXT("durable RNG successor"), Ledger.Balances.FindRef(TEXT("warp.rng")) > 0);
	TestEqual(TEXT("injected stream unchanged"), Random.GetCurrentSeed(), Random.GetInitialSeed());
	return true;
}
#endif
