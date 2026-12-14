#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SCWorldClockView.generated.h"

class USCWorldClockViewModel;
class UTextBlock;

namespace UE::FieldNotification
{
	struct FFieldId;
}

/** Minimal native clock view driven exclusively by ViewModel field notifications. */
UCLASS(Blueprintable, meta = (DisableNativeTick))
class USCWorldClockView : public UUserWidget
{
	GENERATED_BODY()

  public:
	/** Supplies an external VM, or passes null to restore a widget-owned default VM. */
	UFUNCTION(BlueprintCallable, Category = "World Clock")
	void SetWorldClockViewModel(USCWorldClockViewModel* InViewModel);

	UFUNCTION(BlueprintPure, Category = "World Clock")

	USCWorldClockViewModel* GetWorldClockViewModel() const
	{
		return WorldClockViewModel;
	}

  protected:
	virtual void NativeOnInitialized() override;
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

  private:
	void SubscribeToViewModel();
	void UnsubscribeFromViewModel();
	void UpdateTimeText();
	void HandleTimeTextChanged(UObject* InSender, UE::FieldNotification::FFieldId InFieldId);

	UPROPERTY(Transient)

	TObjectPtr<USCWorldClockViewModel> WorldClockViewModel;

	UPROPERTY(Transient, meta = (BindWidgetOptional))

	TObjectPtr<UTextBlock> TimeText;

	TWeakObjectPtr<USCWorldClockViewModel> SubscribedViewModel;
	FDelegateHandle TimeTextChangedHandle;
};
