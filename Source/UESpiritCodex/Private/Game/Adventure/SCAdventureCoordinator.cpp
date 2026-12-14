#include "Game/Adventure/SCAdventureCoordinator.h"
#include "Data/Definitions/SCReserveDefinitions.generated.inl"
#include "Domain/Warp/SCWarp.h"

namespace
{
	int64 Acquire(FSCResourceLedger& Ledger, const FString& Template)
	{
		auto& Serial = Ledger.Balances.FindOrAdd(TEXT("instance.")+ Template);
		if (!Serial)
		{
			const int64 Next = Ledger.Balances.FindRef(TEXT("profile.serial")) + 1;
			Serial = Next;
			Ledger.Balances.Add(TEXT("profile.serial"), Next);
			return Next;
		}
		return Serial;
	}
} // namespace

namespace
{
	const TCHAR* RecruitId = TEXT("CH_0003");
	const TCHAR* VictoryId = TEXT("quiet_lookout.victory");
	bool Valid(const FSCPersistentSnapshot& C)
	{
		if (C.World.WorldId != TEXT("adventure") || !C.Adventure.IsSet())
		{
			return false;
		}
		const auto& S = C.Adventure.GetValue();
		if (S.Taps < 0 || S.Taps > 9 || S.Location.ContainsNaN() ||
			S.Roster.Num() != int32(S.Roster.Contains(RecruitId)) ||
			S.bLookoutCleared != S.RewardReceipts.Contains(VictoryId) ||
			S.RewardReceipts.Num() != int32(S.bLookoutCleared) + int32(S.RewardReceipts.Contains(TEXT("run_reward_chest"))))
		{
			return false;
		}
		if (S.bLookoutCleared && S.Roster.IsEmpty())
		{
			return false;
		}
		if (C.Resources.Balances.FindRef(
				TEXT("gold")) != (S.bLookoutCleared ? 60 : 0) ||
				C.Resources.Balances.FindRef(TEXT("experience")) != (S.bLookoutCleared ? 120 : 0))
		{
			return false;
		}
		SCPrologue::FProgress Derived;
		bool Checkpoint = S.Checkpoint.IsEmpty();
		TSet<FString> Allowed;
		if (S.Taps == 9)
		{
			Allowed.Add(TEXT("walk"));
		}
		for (const auto& E : SCPrologue::Catalog())
		{
			if (S.Collected.Contains(E.Id))
			{
				Derived.Collect(E);
			}
			if (FCString::Strcmp(E.Group, TEXT("checkpoints")) == 0)
			{
				Checkpoint |= S.Checkpoint == E.Id;
				if (*E.Grant)
				{
					Allowed.Add(E.Grant);
				}
			}
		}
		for (const FString& A : S.Abilities)
		{
			if (!Allowed.Contains(A))
			{
				return false;
			}
		}
		return Checkpoint && (S.Taps == 9) == S.Abilities.Contains(
												  TEXT("walk")) && S.Credits == Derived.Credits + (S.RewardReceipts.Contains(TEXT("run_reward_chest")) ? 100 : 0) &&
												  S.HealthCells == Derived.HealthCells &&
												  S.SpareCells == Derived.SpareCells &&
												  S.Collected.Num() == Derived.Collected.Num();
	}
} // namespace
bool FSCAdventureCoordinator::Publish(FSCPersistentSnapshot C)
{
	if (!Valid(C))
	{
		return false;
	}
	auto R = Store->PublishSnapshot(Slot, C, TEXT("Adventure"), Head, FGuid::NewGuid());
	if (!R.bIsSuccess)
	{
		UE_LOG(LogTemp, Warning, TEXT("Adventure commit rejected: %s"), *R.Message);
		return false;
	}
	Head = R.CommitId;
	Snapshot = MoveTemp(C);
	return true;
}
bool FSCAdventureCoordinator::NewProfile(FVector At)
{
	FSCPersistentSnapshot C;
	C.World.WorldId = TEXT("adventure");
	C.Adventure.Emplace().Location = At;
	if (!Publish(MoveTemp(C)))
	{
		return false;
	}
	Reserve = {};
	return true;
}
bool FSCAdventureCoordinator::Continue()
{
	auto R = Store->ReadCommitted(Slot);
	if (!R.bIsSuccess || !R.Snapshot.IsSet() || !Valid(R.Snapshot.GetValue()))
	{
		return false;
	}
	Snapshot = MoveTemp(R.Snapshot.GetValue());
	Head = R.CommitId;
	Reserve = {};
	return true;
}
SCPrologue::FProgress FSCAdventureCoordinator::ProjectProgress() const
{
	const auto& S = State();
	SCPrologue::FProgress P;
	P.Taps = S.Taps;
	P.Credits = S.Credits;
	P.HealthCells = S.HealthCells;
	P.SpareCells = S.SpareCells;
	P.Checkpoint = FName(*S.Checkpoint);
	for (const FString& Id : S.Abilities)
	{
		P.Abilities.Add(FName(*Id));
	}
	for (const FString& Id : S.Collected)
	{
		P.Collected.Add(FName(*Id));
	}
	return P;
}
bool FSCAdventureCoordinator::OpenRunChest(FVector At)
{
	const FString Key = TEXT("run_reward_chest");
	if (!Head.IsValid() || State().Taps != 9 || State().RewardReceipts.Contains(Key) || At.ContainsNaN())
	{
		return false;
	}
	for (const auto& E : SCPrologue::Catalog())
	{
		if (Key != E.Id) continue;
		const auto Center = SCPrologue::Point(*SCPrologue::FindRoom(E.Room), E.X + E.W / 2, E.Y + E.H / 2);
		if (FVector::DistSquared(At, Center) > FMath::Square(52.0)) return false;
		auto C = Snapshot;
		C.Adventure->RewardReceipts.Add(Key);
		C.Adventure->Location = At;
		C.Adventure->Credits += 100;
		C.Resources.Balances.FindOrAdd(TEXT("gacha_currency")) += 10;
		C.Resources.Balances.FindOrAdd(TEXT("MAT_ASC_1")) += 1;
		return Publish(MoveTemp(C));
	}
	return false;
}
bool FSCAdventureCoordinator::SaveProgress(const SCPrologue::FProgress& P, FVector At)
{
	if (!Head.IsValid())
	{
		return false;
	}
	auto C = Snapshot;
	auto& S = C.Adventure.GetValue();
	S.Taps = P.Taps;
	S.HealthCells = P.HealthCells;
	S.SpareCells = P.SpareCells;
	S.Credits = P.Credits;
	S.Checkpoint = P.Checkpoint.IsNone() ? FString() : P.Checkpoint.ToString();
	S.Location = At;
	S.Abilities.Reset();
	S.Collected.Reset();
	for (FName Id : P.Abilities)
	{
		S.Abilities.Add(Id.ToString());
	}
	for (FName Id : P.Collected)
	{
		S.Collected.Add(Id.ToString());
	}
	return Publish(MoveTemp(C));
}
int32 FSCAdventureCoordinator::ReservePoints() const
{
	// Slots predating reserve spending have no debits. Cells only increase capacity.
	return int32(FMath::Max<int64>(0, 2 + State().SpareCells - Balance(TEXT("reserve.spent"))));
}
FName FSCAdventureCoordinator::ReserveSkill() const
{
	const int64 Lead = Balance(TEXT("party.lead"));
	if (Lead <= 0 || Instance(RecruitId) != Lead || !State().Roster.Contains(RecruitId))
	{
		return NAME_None;
	}
	for (const auto& Row : SCReserveDefinitions::Rows)
	{
		if (FName(Row.CharacterId) == RecruitId && Row.Effect && Row.Effect->Radial)
		{
			return Row.SkillId;
		}
	}
	return NAME_None;
}
bool FSCAdventureCoordinator::CastReserve(FName Skill, FVector At)
{
	if (!Head.IsValid() || Skill.IsNone() || Skill != ReserveSkill() || At.ContainsNaN())
	{
		return false;
	}
	auto Next = Reserve;
	int32 Before = ReservePoints(), After = Before;
	SCExplorationReserve::FContext Context{FName(*LexToString(Instance(RecruitId))), RecruitId, Skill, 1, true, true};
	if (Next.TryActivate(Context, After) != SCExplorationReserve::EActivation::Charging)
	{
		return false;
	}
	auto C = Snapshot;
	C.Resources.Balances.FindOrAdd(TEXT("reserve.spent")) += Before - After;
	C.Adventure->Location = At;
	if (!Publish(MoveTemp(C)))
	{
		return false;
	}
	Reserve = Next;
	UE_LOG(
		LogTemp,
		Display,
		TEXT("Reserve cast %s #%lld: %d -> %d; charge %.2f cooldown %.2f"),
			*Skill.ToString(),
			Instance(RecruitId),
			Before,
			After,
			Reserve.ChargeSecondsLeft,
			Reserve.CooldownSeconds);
	return true;
}
bool FSCAdventureCoordinator::AdvanceReserve(float Dt, FVector Center, FVector Target, bool bHostile)
{
	Reserve.AdvanceCooldown(Dt);
	if (Reserve.ChargeSecondsLeft <= 0)
	{
		return false;
	}
	SCExplorationReserve::FHitSet Hits;
	return Reserve.AdvanceRadial(
		Dt,
		FVector2D(Center.X, Center.Z),
		{{TEXT("quiet_lookout"), FVector2D(Target.X, Target.Z), bHostile}}, Hits) ==
		SCExplorationReserve::ERadial::Encounter;
}
bool FSCAdventureCoordinator::Recruit(FVector At)
{
	if (!Head.IsValid() || State().Taps != 9 || State().Roster.Contains(RecruitId))
	{
		return false;
	}
	auto C = Snapshot;
	const int64 Serial = Acquire(C.Resources, RecruitId);
	if (!Balance(TEXT("party.lead")))
	{
		C.Resources.Balances.Add(TEXT("party.lead"), Serial);
	}
	C.Adventure->Roster.Add(RecruitId);
	C.Adventure->Location = At;
	return Publish(MoveTemp(C));
}
bool FSCAdventureCoordinator::PullStandard(FString& Result, int32 Seed)
{
	SCWarp::FPlan Plan;
	if (!Head.IsValid() || !SCWarp::Pull(
							   Snapshot.Resources,
							   TEXT("standard"),
								   1,
								   FRandomStream(Seed),
								   [this](const FString& Id) {
									   return SCWarp::FOwnership{
										   Instance(Id) > 0 || State().Roster.Contains(Id),
										   Id.StartsWith(TEXT("WP_")) ? 5 : 6};
								   },
								   FGuid::NewGuid(),
								   TEXT("player"), Plan))
	{
		return false;
	}
	auto C = Snapshot;
	for (const auto& D : Plan.Request.Deltas)
	{
		C.Resources.Balances.FindOrAdd(D.ResourceId) += D.Delta;
	}
	const auto& Drop = Plan.Drops[0];
	if (Drop.Granted.StartsWith(TEXT("claim.")))
	{
		if (C.Resources.Balances.FindRef(Drop.Granted) != 1 || Instance(Drop.Item))
		{
			return false;
		}
		C.Resources.Balances.Remove(Drop.Granted);
		const int64 Serial = Acquire(C.Resources, Drop.Item);
		if (Drop.Item.StartsWith(TEXT("CH_")) && !Balance(TEXT("party.lead")))
		{
			C.Resources.Balances.Add(TEXT("party.lead"), Serial);
		}
	}
	if (!Publish(MoveTemp(C)))
	{
		return false;
	}
	Result = FString::Printf(
		TEXT("Received %s x%d"), *(Drop.Granted.StartsWith(TEXT("claim.")) ? Drop.Item : Drop.Granted), Drop.Amount);
	return true;
}
bool FSCAdventureCoordinator::SelectLead(int64 Serial)
{
	if (Serial <= 0)
	{
		return false;
	}
	for (const auto& Pair : Snapshot.Resources.Balances)
	{
		if (Pair.Key.StartsWith(TEXT("instance.CH_")) && Pair.Value == Serial)
		{
			auto C = Snapshot;
			C.Resources.Balances.Add(TEXT("party.lead"), Serial);
			return Publish(MoveTemp(C));
		}
	}
	return false;
}
bool FSCAdventureCoordinator::BindWeapon(int64 Weapon, int64 Lead)
{
	if (Weapon <= 0 || Weapon != Instance(TEXT("WP_0002")) || Lead <= 0 || Lead != Balance(TEXT("party.lead")))
	{
		return false;
	}
	auto C = Snapshot;
	C.Resources.Balances.Add(TEXT("weapon.owner"), Lead);
	return Publish(MoveTemp(C));
}
bool FSCAdventureCoordinator::AwardLookout(FVector At)
{
	if (!Head.IsValid() || !State().Roster.Contains(RecruitId) || State().RewardReceipts.Contains(VictoryId))
	{
		return false;
	}
	auto C = Snapshot;
	C.Adventure->Location = At;
	C.Adventure->bLookoutCleared = true;
	C.Adventure->RewardReceipts.Add(VictoryId);
	C.Resources.Balances.Add(TEXT("experience"), 120);
	C.Resources.Balances.Add(TEXT("gold"), 60);
	return Publish(MoveTemp(C));
}
