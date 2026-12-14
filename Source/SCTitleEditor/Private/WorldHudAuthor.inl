#include "Components/VerticalBoxSlot.h"
// Designer tree for the World page only. The existing Panel remains the interaction overlay.
static void BuildWorldLayout(UWidgetTree* T, UOverlay* Root, UBorder*, UVerticalBox*, UClass* ButtonType)
{
	auto Place = [&](UWidget* W, EHorizontalAlignment H, EVerticalAlignment V, FMargin Pad) {
		auto* S = Root->AddChildToOverlay(W);
		S->SetHorizontalAlignment(H);
		S->SetVerticalAlignment(V);
		S->SetPadding(Pad);
	};
	auto Label = [&](FName Name, const TCHAR* Value, int32 Pt, FLinearColor Color) {
		auto* L = T->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		L->SetText(FText::AsCultureInvariant(Value));
		auto F = L->GetFont();
		F.Size = Pt;
		L->SetFont(F);
		L->SetColorAndOpacity(Color);
		L->SetJustification(ETextJustify::Center);
		return L;
	};
	const FLinearColor Gold(.96f, .80f, .42f), Mint(.62f, .92f, 1.f), Red(.93f, .36f, .40f);
	auto* Clock = T->FindWidget(TEXT("Clock"));
	Clock->RemoveFromParent();
	Place(Clock, HAlign_Left, VAlign_Top, FMargin(16));
	auto* Bar = T->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("HudFunctionBar"));
	Place(Bar, HAlign_Right, VAlign_Top, FMargin(0, 16, 16, 0));
	const TCHAR* Keys[] = {TEXT("Gacha"), TEXT("Inventory"), TEXT("Party"), TEXT("Character"), TEXT("Zodiac")};
	const TCHAR* Icons[] = {TEXT("\u2726"), TEXT("\u25a3"), TEXT("\u2666"), TEXT("\u2659"), TEXT("\u2606")};
	const TCHAR* Hints[] = {TEXT("G"), TEXT("B"), TEXT("T"), TEXT("C"), TEXT("Z")};
	for (int32 I = 0; I < 5; ++I)
	{
		auto* Box = T->ConstructWidget<USizeBox>(USizeBox::StaticClass(), FName(FString(Keys[I]) + TEXT("Tile")));
		Box->SetWidthOverride(88);
		Box->SetHeightOverride(84);
		Bar->AddChildToHorizontalBox(Box)->SetPadding(FMargin(I ? 10 : 0, 0, 0, 0));
		auto* B = Cast<UButton>(T->FindWidget(Keys[I]));
		if (B)
		{
			B->RemoveFromParent();
			B->ClearChildren();
		}
		else
		{
			B = T->ConstructWidget<UButton>(ButtonType, Keys[I]);
		}
		Box->AddChild(B);
		const FText Names[] = {NSLOCTEXT("SCHud","Gacha","抽卡"),
			NSLOCTEXT("SCGameplay","Inventory","Inventory"),
				NSLOCTEXT("SCGameplay","Party","Party"),
					NSLOCTEXT("SCHud","Character","角色"), NSLOCTEXT("SCHud","Zodiac","人物")};
		auto* V = T->ConstructWidget<UVerticalBox>();
		B->AddChild(V);
		V->AddChild(Label(NAME_None, Icons[I], 20, Gold));
		auto* Caption = Label(FName(FString(Keys[I]) + TEXT("Caption")), TEXT(""), 13, FLinearColor::White);
		Caption->SetText(Names[I]);
		V->AddChild(Caption);
		V->AddChild(Label(NAME_None, Hints[I], 11, Gold));
	}
	auto* Team = T->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("HudTeamPanel"));
	Place(Team, HAlign_Right, VAlign_Center, FMargin(0, 0, 16, 0));
	for (int32 I = 0; I < 4; ++I)
	{
		auto* Card =
			T->ConstructWidget<USizeBox>(USizeBox::StaticClass(), FName(FString::Printf(TEXT("MemberCard%d"), I)));
		Card->SetWidthOverride(279);
		Card->SetHeightOverride(84);
		Team->AddChildToVerticalBox(Card)->SetPadding(FMargin(0, I ? 8 : 0, 0, 0));
		auto* Panel = T->ConstructWidget<UBorder>();
		Panel->SetBrushColor(FLinearColor(.05f, .06f, .09f, .84f));
		Card->AddChild(Panel);
		auto* L = Label(FName(FString::Printf(TEXT("PartyRow%d"), I)), TEXT("\u25c7"), 16, Gold);
		Panel->SetVerticalAlignment(VAlign_Center);
		Panel->AddChild(L);
	}
	auto* Row = T->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("HudBottomBar"));
	Place(Row, HAlign_Center, VAlign_Bottom, FMargin(16, 0, 16, 20));
	auto Add = [&](UWidget* W, float Gap) {
		auto* S = Row->AddChildToHorizontalBox(W);
		S->SetVerticalAlignment(VAlign_Center);
		S->SetPadding(FMargin(Gap, 0, 0, 0));
	};
	auto Stack = [&](const TCHAR* Name, FLinearColor C) {
		auto* V = T->ConstructWidget<UVerticalBox>();
		V->AddChild(Label(FName(FString(Name) + TEXT("Current")), TEXT("\u2014"), 26, C));
		V->AddChild(Label(FName(FString(Name) + TEXT("Max")), TEXT("/ \u2014"), 12, C));
		return V;
	};
	Add(Stack(TEXT("Reserve"), Mint), 0);
	Add(Label(TEXT("ReservePips"), TEXT("\u25c7"), 18, Mint), 10);
	auto* Mid = T->ConstructWidget<UVerticalBox>();
	Add(Mid, 16);
	auto* Size = T->ConstructWidget<USizeBox>();
	Size->SetWidthOverride(88);
	Size->SetHeightOverride(88);
	Mid->AddChild(Size);
	auto* Skill = T->ConstructWidget<UButton>(ButtonType, TEXT("ReserveSkill"));
	Size->AddChild(Skill);
	Skill->SetIsEnabled(false);
	auto* Face = T->ConstructWidget<UOverlay>();
	Skill->AddChild(Face);
	auto* Portrait = T->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("SelectedPortrait"));
	Portrait->SetColorAndOpacity(FLinearColor(.14f, .24f, .26f));
	Face->AddChildToOverlay(Portrait);
	auto* Initial = Face->AddChildToOverlay(Label(TEXT("SelectedInitial"), TEXT(""), 26, Gold));
	Initial->SetHorizontalAlignment(HAlign_Center);
	Initial->SetVerticalAlignment(VAlign_Center);
	auto* Key = Face->AddChildToOverlay(Label(NAME_None, TEXT("E"), 11, Gold));
	Key->SetHorizontalAlignment(HAlign_Right);
	Key->SetVerticalAlignment(VAlign_Bottom);
	Mid->AddChild(Label(TEXT("SelectedName"), TEXT(""), 13, FLinearColor::White));
	Add(Label(TEXT("HealthPips"), TEXT("\u25cb"), 18, Red), 16);
	Add(Stack(TEXT("Health"), Red), 10);
}
