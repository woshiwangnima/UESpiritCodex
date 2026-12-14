#include "UI/Gameplay/SCGmPanel.h"
#include "Components/Button.h"
#include "Components/ComboBoxString.h"
#include "Components/TextBlock.h"

void USCGmPanel::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	for (const TCHAR* Id : {TEXT("player.position"), TEXT("gacha.balance"), TEXT("hud.preview.all"), TEXT("hud.preview.reset")})
		Commands->AddOption(Id);
#if UE_BUILD_DEBUG
	for (const TCHAR* Id : {TEXT("gacha.currency.small"),TEXT("gacha.currency.large"),TEXT("gacha.ticket.standard"),TEXT("gacha.ticket.limited"),TEXT("gacha.ticket.both")})
		Commands->AddOption(Id);
#endif
	Commands->SetSelectedIndex(0);
	Execute->OnClicked.AddDynamic(this, &USCGmPanel::Submit);
	Close->OnClicked.AddDynamic(this, &USCGmPanel::Dismiss);
}

void USCGmPanel::Submit()
{
	if (OnCommand.IsBound()) Result->SetText(FText::FromString(OnCommand.Execute(Commands->GetSelectedOption())));
}

void USCGmPanel::Dismiss()
{
	RemoveFromParent();
}
