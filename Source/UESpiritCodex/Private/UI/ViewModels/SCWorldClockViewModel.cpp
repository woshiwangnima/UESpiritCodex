#include "SCWorldClockViewModel.h"

USCWorldClockViewModel::USCWorldClockViewModel()
{
	TimeText = FormatTimeText(CommittedMinutes);
}

void USCWorldClockViewModel::SetCommittedMinutes(int64 InCommittedMinutes)
{
	if (UE_MVVM_SET_PROPERTY_VALUE(CommittedMinutes, InCommittedMinutes))
	{
		UE_MVVM_SET_PROPERTY_VALUE(TimeText, FormatTimeText(CommittedMinutes));
	}
}

FText USCWorldClockViewModel::FormatTimeText(int64 InCommittedMinutes)
{
	constexpr int64 MinutesPerDay = 24 * 60;
	const int64 WrappedMinutes = InCommittedMinutes % MinutesPerDay;
	const int64 MinuteOfDay = WrappedMinutes < 0 ? WrappedMinutes + MinutesPerDay : WrappedMinutes;
	const int32 Hour = static_cast<int32>(MinuteOfDay / 60);
	const int32 Minute = static_cast<int32>(MinuteOfDay % 60);

	return FText::AsCultureInvariant(FString::Printf(TEXT("%02d:%02d"), Hour, Minute));
}
