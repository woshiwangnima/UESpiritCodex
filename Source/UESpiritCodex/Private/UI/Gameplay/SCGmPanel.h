#pragma once

#include "Blueprint/UserWidget.h"
#include "SCGmPanel.generated.h"

UCLASS()
class USCGmPanel : public UUserWidget
{
	GENERATED_BODY()
public:
	TDelegate<FString(const FString&)> OnCommand;
protected:
	virtual void NativeOnInitialized() override;
private:
	UPROPERTY(meta=(BindWidget)) TObjectPtr<class UComboBoxString> Commands;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<class UButton> Execute;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<class UButton> Close;
	UPROPERTY(meta=(BindWidget)) TObjectPtr<class UTextBlock> Result;
	UFUNCTION() void Submit();
	UFUNCTION() void Dismiss();
};
