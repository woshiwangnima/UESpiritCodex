#include "SCTitleScreen.h"
#include "SCGameplayViewModel.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateImageBrush.h"
#include "Misc/Paths.h"
#include "SCInterfaceLanguage.h"

void USCTitleScreen::ToggleLanguage()
{
	SCInterfaceLanguage::Toggle();
	Refresh();
}
void USCTitleScreen::NativeOnActivated()
{
	Super::NativeOnActivated();
	if (!Model)
	{
		return;
	}
	SCInterfaceLanguage::Initialize();
	if (!LanguageButton)
	{
		auto* Menu = CastChecked<UVerticalBox>(NewButton->GetParent());
		LanguageButton = WidgetTree->ConstructWidget<UButton>();
		Menu->AddChild(LanguageButton);
		auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		LanguageButton->AddChild(Row);
		auto* Icon = WidgetTree->ConstructWidget<UImage>();
		Icon->SetBrush(FSlateVectorImageBrush(
			FPaths::ProjectContentDir() / TEXT("Slate/SpiritCodex/languages.svg"), FVector2D(28, 28)));
		Row->AddChild(Icon);
		auto* Caption = WidgetTree->ConstructWidget<UTextBlock>();
		Caption->SetText(FText::AsCultureInvariant(TEXT("  中文 / English")));
		Row->AddChild(Caption);
		LanguageButton->SetRenderTransformAngle(-3.f);
		for (auto* Button : {NewButton.Get(), ContinueButton.Get(), LanguageButton.Get()})
		{
			Button->SetBackgroundColor(FLinearColor(.06f, .27f, .23f));
		}
		if (Heading)
		{
			auto Font = Heading->GetFont();
			Font.Size = 46;
			Heading->SetFont(Font);
			Heading->SetColorAndOpacity(FLinearColor(1.f, .81f, .43f));
		}
	}
	LanguageButton->OnClicked.AddUniqueDynamic(this, &ThisClass::ToggleLanguage);
	Model->OnChanged.AddUObject(this, &ThisClass::Refresh);
	NewButton->OnClicked.AddUniqueDynamic(this, &ThisClass::NewGame);
	ContinueButton->OnClicked.AddUniqueDynamic(this, &ThisClass::ContinueGame);
	Refresh();
}
void USCTitleScreen::NativeOnDeactivated()
{
	if (LanguageButton)
	{
		LanguageButton->OnClicked.RemoveDynamic(this, &ThisClass::ToggleLanguage);
	}
	if (Model)
	{
		Model->OnChanged.RemoveAll(this);
	}
	NewButton->OnClicked.RemoveDynamic(this, &ThisClass::NewGame);
	ContinueButton->OnClicked.RemoveDynamic(this, &ThisClass::ContinueGame);
	Super::NativeOnDeactivated();
}
UWidget* USCTitleScreen::NativeGetDesiredFocusTarget() const
{
	return NewButton;
}
void USCTitleScreen::Refresh()
{
	DisplayRevision = Model->GetRevision();
	if (Heading)
	{
		Heading->SetText(Model->GetSnapshot().Heading);
	}
	NewButton->SetIsEnabled(false);
	ContinueButton->SetIsEnabled(false);
	for (const auto& Control : Model->GetControls())
	{
		if (Control.Command.Intent == ESCGameplayIntent::NewGame)
		{
			NewButton->SetIsEnabled(Control.bEnabled);
			NewLabel->SetText(Control.Label);
		}
		if (Control.Command.Intent == ESCGameplayIntent::Continue)
		{
			ContinueButton->SetIsEnabled(Control.bEnabled);
			ContinueLabel->SetText(Control.Label);
		}
	}
}
void USCTitleScreen::NewGame()
{
	if (IsActivated() && Model)
	{
		Model->Activate(DisplayRevision, {ESCGameplayIntent::NewGame});
	}
}
void USCTitleScreen::ContinueGame()
{
	if (IsActivated() && Model)
	{
		Model->Activate(DisplayRevision, {ESCGameplayIntent::Continue});
	}
}
