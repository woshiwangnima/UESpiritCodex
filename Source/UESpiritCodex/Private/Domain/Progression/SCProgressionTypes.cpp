#include "Domain/Progression/SCProgressionTypes.h"

namespace SCProgression
{
	const TArray<FString>& BasicStats()
	{
		static const TArray<FString> Stats = {
			TEXT("HP"), TEXT("PATK"), TEXT("MATK"), TEXT("PDEF"), TEXT("MDEF"), TEXT("SPD") };
		return Stats;
	}

	const TArray<FString>& EquipmentSlots()
	{
		static const TArray<FString> Slots = {TEXT("Mass"),
			TEXT("Time"), TEXT("Space"), TEXT("Qi"), TEXT("Spirit"), TEXT("Thought"), TEXT("Action"), TEXT("Momentum") };
		return Slots;
	}

	int64 RoundHalfAwayFromZero(double Value)
	{
		return Value >= 0.0 ? static_cast<int64>(FMath::FloorToDouble(Value + 0.5))
							: -static_cast<int64>(FMath::FloorToDouble(-Value + 0.5));
	}

	void StatKeyToTarget(const FString& Key, FString& OutStat, FString& OutAction)
	{
		static const TMap<FString, FString> FlatStats = {
			{TEXT("HpFlat"), TEXT("HP") },
			 {TEXT("AtkFlat"), TEXT("PATK") },
			  {TEXT("ApFlat"), TEXT("MATK") },
			   {TEXT("DefFlat"), TEXT("PDEF") },
				{TEXT("MrFlat"), TEXT("MDEF") },
				 {TEXT("SpeedFlat"), TEXT("SPD") },
				};
		static const TMap<FString, FString> PercentStats = {
			{TEXT("HpPercent"), TEXT("HP") },
			 {TEXT("AtkPercent"), TEXT("PATK") },
			  {TEXT("ApPercent"), TEXT("MATK") },
			   {TEXT("DefPercent"), TEXT("PDEF") },
				{TEXT("MrPercent"), TEXT("MDEF") },
				 {TEXT("SpeedPercent"), TEXT("SPD") },
				};
		OutAction = TEXT("flat");
		if (const FString* Stat = FlatStats.Find(Key))
		{
			OutStat = *Stat;
			return;
		}
		if (const FString* Stat = PercentStats.Find(Key))
		{
			OutStat = *Stat;
			OutAction = TEXT("pct");
			return;
		}
		if (Key.EndsWith(TEXT("Percent")))
		{
			const FString Candidate = Key.LeftChop(7);
			if (BasicStats().Contains(Candidate))
			{
				OutStat = Candidate;
				OutAction = TEXT("pct");
				return;
			}
		}
		OutStat = Key;
	}
} // namespace SCProgression
