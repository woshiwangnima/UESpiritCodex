#pragma once

#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "SCGameplayViewModel.h"
#include "SCGameplayView.generated.h"

class USCWorldClockView;
class USCWorldClockViewModel;
class UVerticalBox;
class UTextBlock;

UCLASS()
class USCGameplayButton : public UButton
{
	GENERATED_BODY()
  public:
	void Configure(USCGameplayViewModel* VM, const FSCGameplayControl& Control);

  private:
	UFUNCTION()
	void Dispatch();
	TWeakObjectPtr<USCGameplayViewModel> Source;
	FSCGameplayCommand Command{};
	uint64 Revision = 0;
};

UCLASS(meta = (DisableNativeTick))
class USCGameplayView : public UUserWidget
{
	GENERATED_BODY()
  public:
	void SetPresentation(USCGameplayViewModel* VM, USCWorldClockViewModel* ClockVM);

  protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

  private:
	UPROPERTY(Transient) TObjectPtr<class USCActionQueue> BattleQueue;
	TSharedPtr<struct FSCDisplayTween> HealthMotion;
	void Subscribe();
	void Refresh();
	bool bActive = false;
	UPROPERTY(Transient)
	TObjectPtr<USCGameplayViewModel> Model;
	UPROPERTY(Transient)
	TObjectPtr<USCWorldClockViewModel> ClockModel;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<USCWorldClockView> Clock;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Heading;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Status;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<USCGameplayButton> Interact;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<USCGameplayButton> Party;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<USCGameplayButton> Inventory;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<USCGameplayButton> Back;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UVerticalBox> Body;
};
