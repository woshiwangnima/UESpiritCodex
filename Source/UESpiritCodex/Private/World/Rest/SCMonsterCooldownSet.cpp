#include "World/Rest/SCMonsterCooldownSet.h"

#include "Algo/Reverse.h"
#include "Algo/Sort.h"

namespace
{
	constexpr double SimulationDeltaSeconds =
		1.0 / static_cast<double>(FSCMonsterCooldownSet::SimulationTicksPerSecond);
	// 2^63, used instead of casting MAX_int64 to double (which rounds up to this same boundary).
	constexpr double Int64ExclusiveUpperBound = 9223372036854775808.0;
} // namespace

FString FSCAnchorRestMonsterCooldown::GetKey() const
{
	return RoomId + TEXT("/") + MonsterId;
}

bool FSCMonsterCooldownSet::TrySecondsToTicks(double Seconds, int64& OutTicks)
{
	OutTicks = 0;
	if (!FMath::IsFinite(Seconds))
	{
		return false;
	}
	if (Seconds <= 0.0)
	{
		return true;
	}

	const double RawTicks = Seconds / SimulationDeltaSeconds;
	if (!FMath::IsFinite(RawTicks) || RawTicks >= Int64ExclusiveUpperBound)
	{
		return false;
	}

	// Godot uses roundf(seconds / SIM_DT); all accepted values are non-negative, so floor(x + .5) is equivalent.
	const double RoundedTicks = FMath::FloorToDouble(RawTicks + 0.5);
	if (RoundedTicks >= Int64ExclusiveUpperBound)
	{
		return false;
	}

	OutTicks = static_cast<int64>(RoundedTicks);
	return true;
}

bool FSCMonsterCooldownSet::SetCooldownSeconds(const FString& RoomId, const FString& MonsterId, double RemainingSeconds)
{
	if (RemainingSeconds < 0.0)
	{
		return false;
	}

	int64 Ticks = 0;
	return TrySecondsToTicks(RemainingSeconds, Ticks) && SetCooldownTicks(RoomId, MonsterId, Ticks);
}

bool FSCMonsterCooldownSet::SetCooldownTicks(const FString& RoomId, const FString& MonsterId, int64 RemainingTicks)
{
	if (RoomId.IsEmpty() || MonsterId.IsEmpty() || RemainingTicks < 0)
	{
		return false;
	}

	const int32 ExistingIndex = FindEntryIndex(RoomId, MonsterId);
	if (RemainingTicks == 0)
	{
		if (ExistingIndex != INDEX_NONE)
		{
			Entries.RemoveAt(ExistingIndex);
		}
		return true;
	}

	if (ExistingIndex == INDEX_NONE)
	{
		Entries.Add({RoomId, MonsterId, RemainingTicks});
		SortEntries();
	}
	else
	{
		Entries[ExistingIndex].RemainingTicks = RemainingTicks;
	}
	return true;
}

void FSCMonsterCooldownSet::ClearCooldown(const FString& RoomId, const FString& MonsterId)
{
	const int32 ExistingIndex = FindEntryIndex(RoomId, MonsterId);
	if (ExistingIndex != INDEX_NONE)
	{
		Entries.RemoveAt(ExistingIndex);
	}
}

bool FSCMonsterCooldownSet::IsCoolingDown(const FString& RoomId, const FString& MonsterId) const
{
	return GetRemainingTicks(RoomId, MonsterId) > 0;
}

int64 FSCMonsterCooldownSet::GetRemainingTicks(const FString& RoomId, const FString& MonsterId) const
{
	const int32 EntryIndex = FindEntryIndex(RoomId, MonsterId);
	return EntryIndex == INDEX_NONE ? 0 : Entries[EntryIndex].RemainingTicks;
}

double FSCMonsterCooldownSet::GetRemainingSeconds(const FString& RoomId, const FString& MonsterId) const
{
	return static_cast<double>(GetRemainingTicks(RoomId, MonsterId)) * SimulationDeltaSeconds;
}

bool FSCMonsterCooldownSet::ElapseRest(
	int64 GameMinutes, double RealSecondsPerGameMinute, TArray<FString>* OutExpiredKeys)
{
	if (OutExpiredKeys != nullptr)
	{
		OutExpiredKeys->Reset();
	}
	if (GameMinutes < 0 || !FMath::IsFinite(RealSecondsPerGameMinute) || RealSecondsPerGameMinute <= 0.0)
	{
		return false;
	}

	int64 ElapsedTicks = 0;
	if (!TrySecondsToTicks(static_cast<double>(GameMinutes) * RealSecondsPerGameMinute, ElapsedTicks))
	{
		return false;
	}
	if (ElapsedTicks == 0)
	{
		return true;
	}

	for (int32 Index = Entries.Num() - 1; Index >= 0; --Index)
	{
		FSCAnchorRestMonsterCooldown& Entry = Entries[Index];
		if (Entry.RemainingTicks <= ElapsedTicks)
		{
			if (OutExpiredKeys != nullptr)
			{
				OutExpiredKeys->Add(Entry.GetKey());
			}
			Entries.RemoveAt(Index);
		}
		else
		{
			Entry.RemainingTicks -= ElapsedTicks;
		}
	}

	// Iterating backwards preserves Entries order but produces reverse expiry order; restore stable key order for parity.
	if (OutExpiredKeys != nullptr)
	{
		Algo::Reverse(*OutExpiredKeys);
	}
	return true;
}

int32 FSCMonsterCooldownSet::FindEntryIndex(const FString& RoomId, const FString& MonsterId) const
{
	for (int32 Index = 0; Index < Entries.Num(); ++Index)
	{
		if (Entries[Index].RoomId == RoomId && Entries[Index].MonsterId == MonsterId)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

void FSCMonsterCooldownSet::SortEntries()
{
	Algo::Sort(Entries, [](const FSCAnchorRestMonsterCooldown& Left, const FSCAnchorRestMonsterCooldown& Right) {
		if (Left.RoomId != Right.RoomId)
		{
			return Left.RoomId < Right.RoomId;
		}
		return Left.MonsterId < Right.MonsterId;
	});
}
