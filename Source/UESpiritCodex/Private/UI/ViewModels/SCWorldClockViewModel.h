#pragma once

#include "CoreMinimal.h"
#include "MVVMViewModelBase.h"
#include "SCWorldClockViewModel.generated.h"

/** Read-only presentation state for the last committed world-clock minute snapshot. */
UCLASS(BlueprintType)
class USCWorldClockViewModel : public UMVVMViewModelBase
{
	GENERATED_BODY()

  public:
	USCWorldClockViewModel();

	/** Replaces the committed total-minute snapshot. The display wraps every 24 hours. */
	UFUNCTION(BlueprintCallable, Category = "World Clock")
	void SetCommittedMinutes(int64 InCommittedMinutes);

	UFUNCTION(BlueprintPure, Category = "World Clock")

	int64 GetCommittedMinutes() const
	{
		return CommittedMinutes;
	}

	/** Culture-invariant HH:mm text with zero-padded hours and minutes. */
	UFUNCTION(BlueprintPure, Category = "World Clock")
	const FText& GetTimeText() const
	{
		return TimeText;
	}

  private:
	static FText FormatTimeText(int64 InCommittedMinutes);

	UPROPERTY(
		BlueprintReadOnly, FieldNotify, Getter, Setter, Category = "World Clock", meta = (AllowPrivateAccess = "true"))

	int64 CommittedMinutes = 8 * 60;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Getter, Category = "World Clock", meta = (AllowPrivateAccess = "true"))

	FText TimeText;
};
