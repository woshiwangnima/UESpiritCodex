#pragma once
#include "CommonActivatableWidget.h"
#include "SCTitleScreen.generated.h"

class UButton;
class UTextBlock;
class USCGameplayViewModel;
UCLASS(Abstract)
class USCTitleScreen : public UCommonActivatableWidget
{
	GENERATED_BODY()
  public:
	void SetModel(USCGameplayViewModel* InModel)
	{
		Model = InModel;
	}

  protected:
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override;

  private:
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> NewButton;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> ContinueButton;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> NewLabel;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ContinueLabel;
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Heading;
	UPROPERTY(Transient)
	TObjectPtr<USCGameplayViewModel> Model;
	uint64 DisplayRevision = 0;
	UPROPERTY(Transient)
	TObjectPtr<UButton> LanguageButton;
	UFUNCTION()
	void ToggleLanguage();
	void Refresh();
	UFUNCTION()
	void NewGame();
	UFUNCTION()
	void ContinueGame();
};
