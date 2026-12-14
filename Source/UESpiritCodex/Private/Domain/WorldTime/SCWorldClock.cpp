#include "SCWorldClock.h"

namespace
{
	constexpr int64 MinutesPerDay = 24 * 60;
	constexpr int32 DawnMinute = 5 * 60;
	constexpr int32 DuskMinute = 17 * 60;
} // namespace

int64 FSCWorldClock::GetTotalMinutes() const
{
	return TotalMinutes;
}

bool FSCWorldClock::AdvanceMinutes(int64 Delta)
{
	if (Delta < 0 || Delta > TNumericLimits<int64>::Max() - TotalMinutes)
	{
		return false;
	}

	TotalMinutes += Delta;
	return true;
}

int32 FSCWorldClock::MinutesUntilRest(int32 TargetHour) const
{
	int32 TargetMinute = 0;
	switch (TargetHour)
	{
	case 5:
		TargetMinute = DawnMinute;
		break;
	case 17:
		TargetMinute = DuskMinute;
		break;
	default:
		return -1;
	}

	const int32 CurrentMinute = static_cast<int32>(TotalMinutes % MinutesPerDay);
	int32 Delta = TargetMinute - CurrentMinute;
	if (Delta <= 0)
	{
		Delta += static_cast<int32>(MinutesPerDay);
	}

	return Delta;
}
