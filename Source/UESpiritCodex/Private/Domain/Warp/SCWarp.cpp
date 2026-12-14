#include "Domain/Warp/SCWarp.h"

namespace SCWarp
{
	namespace
	{
		struct FRate
		{
			double Base;
			int32 Soft;
			double Step;
			int32 Hard;
			double Featured;
		};
		struct FPool
		{
			FString Id, Ticket, Banner;
			int32 Price;
			TArray<FString> FeaturedFive, StandardFive, FeaturedFour, StandardFour;
			FString Material;
			int32 Low, High;
		};
#include "SCWarpCatalog.inl"

		const FPool* Find(const FString& Id)
		{
			for (const FPool& Pool : Pools)
			{
				if (Pool.Id == Id)
				{
					return &Pool;
				}
			}
			return nullptr;
		}

		double Chance(int64 Counter, const FRate& Rate)
		{
			if (Counter >= Rate.Hard)
			{
				return 1.;
			}
			return FMath::Min(1., Rate.Base + FMath::Max<int64>(0, Counter - Rate.Soft + 1) * Rate.Step);
		}

		// Sparse write set: only changed balances survive the plan. Check the same
		// int64 bounds before giving the caller anything it could present or submit.
		struct FStage
		{
			const FSCResourceLedger& Ledger;
			TMap<FString, int64> Values;
			int64 Get(const FString& Key) const
			{
				if (const int64* V = Values.Find(Key))
				{
					return *V;
				}
				return Ledger.Balances.FindRef(Key);
			}
			bool Add(const FString& Key, int64 N)
			{
				int64 New;
				if (!SCPersistence::TryAddInt64(Get(Key), N, New) || New < 0)
				{
					return false;
				}
				Values.Add(Key, New);
				return true;
			}
			void Finish(FPlan& Plan) const
			{
				for (const auto& Entry : Values)
				{
					const int64 Delta = Entry.Value - Ledger.Balances.FindRef(Entry.Key);
					if (Delta)
					{
						Plan.Request.Deltas.Add(FSCResourceDelta{Entry.Key, Delta});
					}
				}
			}
		};
	} // namespace

	bool Exchange(
		const FSCResourceLedger& Ledger,
		const FString& Id,
		int32 Tickets,
		const FGuid& Transaction,
		const FString& Operator,
		FPlan& Out)
	{
		Out = {};
		const FPool* Pool = Find(Id);
		if (!Pool || Tickets <= 0 || !Transaction.IsValid() || !SCPersistence::IsValidStableId(Operator))
		{
			return false;
		}
		FStage Stage{Ledger, {}};
		if (!Stage.Add(Currency, -int64(Tickets) * Pool->Price) || !Stage.Add(Pool->Ticket, Tickets))
		{
			return false;
		}
		Out.Request = {Transaction, TEXT("warp.exchange"), Operator, Id, {}};
		Stage.Finish(Out);
		return true;
	}

	bool Pull(
		const FSCResourceLedger& Ledger,
		const FString& Id,
		int32 Count,
		FRandomStream Random,
		TFunctionRef<FOwnership(const FString&)> Ownership,
		const FGuid& Transaction,
		const FString& Operator,
		FPlan& Out)
	{
		Out = {};
		const FPool* Pool = Find(Id);
		if (!Pool || Count < 1 || Count > 10 || !Transaction.IsValid() || !SCPersistence::IsValidStableId(Operator))
		{
			return false;
		}
		FStage Stage{Ledger, {}};
		if (!Stage.Add(Pool->Ticket, -Count))
		{
			return false;
		}
		const FString Prefix = TEXT("warp.") + Id + TEXT(".");
		const FString FiveKey = Prefix + TEXT("five_counter"), FourKey = Prefix + TEXT("four_counter");
		if (!Stage.Add(Prefix + TEXT("total"), Count))
		{
			return false;
		}
		// Encode seed + 1: zero balance means no previous stream, including when
		// the injected stream or its successor actually has a zero-valued seed.
		const int64 Cursor = Stage.Get(TEXT("warp.rng"));
		if (Cursor < 0 || Cursor > int64(MAX_uint32) + 1)
		{
			return false;
		}
		if (Cursor)
		{
			Random.Initialize(static_cast<int32>(Cursor - 1));
		}
		FPlan Plan;
		Plan.Request = {Transaction, TEXT("warp.pull"), Operator, Pool->Banner, {}};
		for (int32 I = 0; I < Count; ++I)
		{
			if (!Stage.Add(FiveKey, 1) || !Stage.Add(FourKey, 1))
			{
				return false;
			}
			const bool bFive = Random.FRand() < Chance(Stage.Get(FiveKey), Five);
			FDrop Drop{};
			if (bFive || Random.FRand() < Chance(Stage.Get(FourKey), Four))
			{
				Stage.Values.Add(FourKey, 0);
				if (bFive)
				{
					Stage.Values.Add(FiveKey, 0);
				}
				const FString Guarantee = Prefix + (bFive ? TEXT("five_guaranteed") : TEXT("four_guaranteed"));
				const auto& Up = bFive ? Pool->FeaturedFive : Pool->FeaturedFour;
				const auto& Standard = bFive ? Pool->StandardFive : Pool->StandardFour;
				const bool bWin = Stage.Get(Guarantee) != 0 || Random.FRand() < (bFive ? Five : Four).Featured;
				Drop.bFeatured = !Up.IsEmpty() && (bWin || Standard.IsEmpty());
				Stage.Values.Add(Guarantee, Drop.bFeatured ? 0 : 1);
				const auto& List = Drop.bFeatured ? Up : Standard;
				Drop.Item = List[(bFive && Drop.bFeatured) ? 0 : Random.RandHelper(List.Num())];
				Drop.Stars = bFive ? 5 : 4;
				Drop.Amount = 1;
				const FString Claim = TEXT("claim.") + Drop.Item;
				const FOwnership Facts = Ownership(Drop.Item);
				Drop.bDuplicate = Facts.bOwned || Stage.Get(Claim) > 0;
				Drop.Granted = Claim;
				if (Drop.bDuplicate)
				{
					const bool bWeapon = Drop.Item.StartsWith(TEXT("WP_"));
					Drop.Granted = (bWeapon ? TEXT("MAT_REFINE_") : TEXT("specific_lifeblood.")) + Drop.Item;
					if (Stage.Get(Drop.Granted) >= Facts.Remaining)
					{
						Drop.Granted = bWeapon ? TEXT("MAT_REFINE_UNIVERSAL") : TEXT("resonance_lifeblood");
					}
				}
			}
			else
			{
				Random.RandHelper(1); // Single source material entry still consumes its selection draw.
				Drop.Item = Drop.Granted = Pool->Material;
				Drop.Stars = 3;
				Drop.Amount = Random.RandRange(Pool->Low, Pool->High);
			}
			if (!Stage.Add(Drop.Granted, Drop.Amount))
			{
				return false;
			}
			Plan.Drops.Add(MoveTemp(Drop));
		}
		Stage.Values.Add(TEXT("warp.rng"), int64(static_cast<uint32>(Random.GetCurrentSeed())) + 1);
		Stage.Finish(Plan);
		Out = MoveTemp(Plan);
		return true;
	}
} // namespace SCWarp
