#pragma once

#include "CoreMinimal.h"

struct FSCAnchorRestMonsterCooldown
{
	FString RoomId;
	FString MonsterId;
	int64 RemainingTicks = 0;

	FString GetKey() const;
};

// Remaining-time form of Godot's room/instance -> expiry-tick registry. Rest never advances AI simulation time.
class FSCMonsterCooldownSet
{
  public:
	static constexpr int32 SimulationTicksPerSecond = 60;

	bool SetCooldownSeconds(const FString& RoomId, const FString& MonsterId, double RemainingSeconds);
	bool SetCooldownTicks(const FString& RoomId, const FString& MonsterId, int64 RemainingTicks);
	void ClearCooldown(const FString& RoomId, const FString& MonsterId);

	bool IsCoolingDown(const FString& RoomId, const FString& MonsterId) const;
	int64 GetRemainingTicks(const FString& RoomId, const FString& MonsterId) const;
	double GetRemainingSeconds(const FString& RoomId, const FString& MonsterId) const;
	const TArray<FSCAnchorRestMonsterCooldown>& GetEntries() const
	{
		return Entries;
	}

	// Equivalent to MonsterCooldownRegistry.elapse_seconds: round to 1/60-second ticks, clamp at zero, omit expired rows.
	bool ElapseRest(int64 GameMinutes, double RealSecondsPerGameMinute, TArray<FString>* OutExpiredKeys = nullptr);

	static bool TrySecondsToTicks(double Seconds, int64& OutTicks);

  private:
	int32 FindEntryIndex(const FString& RoomId, const FString& MonsterId) const;
	void SortEntries();

	TArray<FSCAnchorRestMonsterCooldown> Entries;
};
