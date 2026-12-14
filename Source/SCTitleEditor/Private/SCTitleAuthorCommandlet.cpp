#include "SCTitleAuthorCommandlet.h"
#include "Modules/ModuleManager.h"
#include "WidgetBlueprintFactory.h"
#include "WidgetBlueprint.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/Image.h"
#include "Components/VerticalBox.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/TextBlock.h"
#include "Materials/MaterialInterface.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "UObject/SavePackage.h"
#include "Misc/PackageName.h"
#include "Components/ScrollBox.h"
#include "Components/Border.h"
#include "Components/SizeBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "WorldHudAuthor.inl"
#include "Components/ComboBoxString.h"
IMPLEMENT_MODULE(FDefaultModuleImpl, SCTitleEditor)

static int32 AuthorGameplayPage(const FString& Page)
{
	const FString Name = TEXT("WBP_") + Page;
	const FString Path = TEXT("/Game/SpiritCodex/UI/Gameplay/") + Name;
	if (FPackageName::DoesPackageExist(Path))
	{
		return 1;
	}
	const bool bGm = Page == TEXT("GMPanel");
	auto* Parent = LoadClass<UUserWidget>(nullptr, bGm ? TEXT("/Script/UESpiritCodex.SCGmPanel") : TEXT("/Script/UESpiritCodex.SCGameplayView"));
	auto* ButtonType = LoadClass<UButton>(nullptr, TEXT("/Script/UESpiritCodex.SCGameplayButton"));
	auto* ClockType = LoadClass<UUserWidget>(nullptr, TEXT("/Script/UESpiritCodex.SCWorldClockView"));
	if (!Parent || !ButtonType || !ClockType)
	{
		return 2;
	}
	auto* Package = CreatePackage(*Path);
	auto* Factory = NewObject<UWidgetBlueprintFactory>();
	Factory->ParentClass = Parent;
	auto* BP = Cast<UWidgetBlueprint>(Factory->FactoryCreateNew(
		UWidgetBlueprint::StaticClass(), Package, *Name, RF_Public | RF_Standalone, nullptr, GWarn));
	if (!BP)
	{
		return 3;
	}
	auto* T = BP->WidgetTree.Get();
	auto* Root = T->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Screen"));
	T->RootWidget = Root;
	Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	auto* Frame = T->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Panel"));
	auto* Slot = Root->AddChildToOverlay(Frame);
	Slot->SetPadding(FMargin(20));
	Slot->SetHorizontalAlignment(HAlign_Left);
	Slot->SetVerticalAlignment(VAlign_Top);
	Frame->SetPadding(FMargin(14));
	Frame->SetBrushColor(FLinearColor(.025f, .045f, .06f, .92f));
	auto* Size = T->ConstructWidget<USizeBox>();
	Frame->AddChild(Size);
	Size->SetWidthOverride(320);
	Size->SetMaxDesiredHeight(460);
	auto* Scroll = T->ConstructWidget<UScrollBox>();
	Size->AddChild(Scroll);
	auto* Column = T->ConstructWidget<UVerticalBox>();
	Scroll->AddChild(Column);
	for (const TCHAR* Key : {TEXT("Heading"), TEXT("Status")})
	if (!bGm)
	{
		auto* Text = T->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Key);
		Text->SetAutoWrapText(true);
		Text->SetText(FText::FromString(Page));
		Column->AddChild(Text);
	}
	if (Page == TEXT("WorldHUD"))
	{
		Column->AddChild(T->ConstructWidget<UUserWidget>(ClockType, TEXT("Clock")));
	}
	if (!bGm) Column->AddChild(T->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Body")));
	auto Button = [&](const TCHAR* Key, const TCHAR* Caption) {
		auto* B = T->ConstructWidget<UButton>(bGm ? UButton::StaticClass() : ButtonType, Key);
		Column->AddChild(B);
		auto* Label = T->ConstructWidget<UTextBlock>();
		Label->SetText(FText::FromString(Caption));
		CastChecked<UButtonSlot>(B->AddChild(Label))->SetPadding(FMargin(8, 10));
	};
	if (bGm)
	{
		Slot->SetHorizontalAlignment(HAlign_Right);
		Slot->SetVerticalAlignment(VAlign_Center);
		auto* Heading = T->ConstructWidget<UTextBlock>();
		Heading->SetText(NSLOCTEXT("SCGM", "Heading", "Adventure GM"));
		Column->AddChild(Heading);
		Column->AddChild(T->ConstructWidget<UComboBoxString>(UComboBoxString::StaticClass(), TEXT("Commands")));
		Button(TEXT("Execute"), TEXT("Execute"));
		auto* Output = T->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Result"));
		Output->SetAutoWrapText(true);
		Column->AddChild(Output);
		Button(TEXT("Close"), TEXT("Close"));
	}
	else if (Page == TEXT("WorldHUD"))
	{
		Button(TEXT("Interact"), TEXT("Interact"));
		Button(TEXT("Party"), TEXT("Party"));
		Button(TEXT("Inventory"), TEXT("Inventory"));
	}
	else
	{
		Button(TEXT("Back"), Page == TEXT("Battle")? TEXT("Cancel"): TEXT("Back"));
	}
	if (Page == TEXT("WorldHUD"))
	{
		BuildWorldLayout(T, Root, Frame, Column, ButtonType);
	}
	FKismetEditorUtilities::CompileBlueprint(BP);
	if (BP->Status == BS_Error)
	{
		return 4;
	}
	FSavePackageArgs Args;
	Args.TopLevelFlags = RF_Public | RF_Standalone;
	return UPackage::SavePackage(
			   Package,
			   BP,
			   *FPackageName::LongPackageNameToFilename(Path, FPackageName::GetAssetPackageExtension()),
			   Args)
			   ? 0
			   : 5;
}
int32 USCTitleAuthorCommandlet::Main(const FString& Params)
{
	if (FParse::Param(*Params, TEXT("GMOnly"))) return AuthorGameplayPage(TEXT("GMPanel"));
	if (FParse::Param(*Params, TEXT("WorldHUDOnly")))
	{
		return AuthorGameplayPage(TEXT("WorldHUD"));
	}
	if (FParse::Param(*Params, TEXT("Gameplay")))
	{
		for (const TCHAR* Page : {TEXT("WorldHUD"), TEXT("Battle"), TEXT("Party"), TEXT("InventoryWarp")})
		{
			if (int32 Error = AuthorGameplayPage(Page))
			{
				return Error;
			}
		}
		return 0;
	}
	const FString Path = TEXT("/Game/SpiritCodex/UI/Title/WBP_Title");
	if (FPackageName::DoesPackageExist(Path))
	{
		return 1;
	}
	auto* Parent = LoadClass<UUserWidget>(nullptr, TEXT("/Script/UESpiritCodex.SCTitleScreen"));
	auto* MI =
		LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/SpiritCodex/UI/Style/MI_TitleBackdrop.MI_TitleBackdrop"));
	if (!Parent || !MI)
	{
		return 2;
	}
	auto* Package = CreatePackage(*Path);
	auto* Factory = NewObject<UWidgetBlueprintFactory>();
	Factory->ParentClass = Parent;
	auto* BP = Cast<UWidgetBlueprint>(Factory->FactoryCreateNew(
		UWidgetBlueprint::StaticClass(), Package, TEXT("WBP_Title"), RF_Public | RF_Standalone, nullptr, GWarn));
	if (!BP)
	{
		return 3;
	}
	auto* T = BP->WidgetTree.Get();
	auto* Root = T->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("TitleLayout"));
	T->RootWidget = Root;
	auto* Image = T->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Backdrop"));
	Image->SetBrushFromMaterial(MI);
	Image->SetVisibility(ESlateVisibility::HitTestInvisible);
	auto* Background = Root->AddChildToOverlay(Image);
	Background->SetHorizontalAlignment(HAlign_Fill);
	Background->SetVerticalAlignment(VAlign_Fill);
	auto* Menu = T->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Menu"));
	auto* Slot = Root->AddChildToOverlay(Menu);
	Slot->SetHorizontalAlignment(HAlign_Center);
	Slot->SetVerticalAlignment(VAlign_Center);
	auto* Heading = T->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Heading"));
	Heading->SetText(FText::FromString(TEXT("Spirit Codex")));
	Menu->AddChild(Heading);
	for (bool New : {true, false})
	{
		auto* Button =
			T->ConstructWidget<UButton>(UButton::StaticClass(), New ? TEXT("NewButton"): TEXT("ContinueButton"));
		Menu->AddChild(Button);
		auto* Label =
			T->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), New ? TEXT("NewLabel"): TEXT("ContinueLabel"));
		Label->SetText(FText::FromString(New ? TEXT("New game"): TEXT("Continue")));
		Button->AddChild(Label);
	}
	FKismetEditorUtilities::CompileBlueprint(BP);
	if (BP->Status == BS_Error)
	{
		return 4;
	}
	FSavePackageArgs Args;
	Args.TopLevelFlags = RF_Public | RF_Standalone;
	return UPackage::SavePackage(
			   Package,
			   BP,
			   *FPackageName::LongPackageNameToFilename(Path, FPackageName::GetAssetPackageExtension()),
			   Args)
			   ? 0
			   : 5;
}
