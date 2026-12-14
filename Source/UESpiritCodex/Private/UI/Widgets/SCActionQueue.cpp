#include "SCActionQueue.h"
#include "Algo/Compare.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Styling/CoreStyle.h"

namespace
{
constexpr float Step = 68.f;
constexpr float GhostTime = .30f;
FLinearColor Accent(bool Enemy) { return Enemy ? FColor(240,108,93) : FColor(102,219,162); }
bool Same(const FSCActionCardData& A, const FSCActionCardData& B)
{
	return A.UnitId == B.UnitId && A.AV == B.AV && A.bEnemy == B.bEnemy && A.Name.EqualTo(B.Name);
}
}

TSharedRef<SWidget> USCActionCard::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		auto* Box = WidgetTree->ConstructWidget<USizeBox>();
		WidgetTree->RootWidget = Box;
		Box->SetHeightOverride(62); Box->SetMinDesiredWidth(220);
		Face = WidgetTree->ConstructWidget<UBorder>(); Box->SetContent(Face);
		Face->SetPadding(FMargin(0,0,10,0));
		auto* Line = WidgetTree->ConstructWidget<UHorizontalBox>(); Face->SetContent(Line);
		Stripe = WidgetTree->ConstructWidget<UBorder>(); Stripe->SetPadding(FMargin(2,0));
		Line->AddChildToHorizontalBox(Stripe);
		auto AddText = [&](int32 Size, bool Expand)
		{
			auto* T = WidgetTree->ConstructWidget<UTextBlock>();
			T->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", Size));
			auto* SlotWidget = Line->AddChildToHorizontalBox(T);
			SlotWidget->SetPadding(FMargin(8,0,2,0)); SlotWidget->SetVerticalAlignment(VAlign_Center);
			if (Expand) SlotWidget->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			return T;
		};
		Badge = AddText(10,false); Label = AddText(14,true); Value = AddText(11,false);
	}
	PaintState(0);
	return Super::RebuildWidget();
}

void USCActionCard::Present(const FSCActionCardData& Next, int32 Index, int32 Shift, bool bEnter, bool bFlash, bool bReduced)
{
	Data = Next; Position = Index; bQuiet = bReduced; bDeparting = false;
	ShiftStart = bQuiet ? 0 : Shift*Step + GetRenderTransform().Translation.Y;
	bEntering = bEnter && !bQuiet; Age = 0; Flash = bFlash && !bQuiet ? .22f : 0;
	PaintState(0);
}

void USCActionCard::PaintState(float Delta)
{
	if (!Face || bDeparting) return;
	Age += Delta; Pulse = FMath::Fmod(Pulse+Delta,1.6f); Flash = FMath::Max(0.f, Flash-Delta);
	const float T = FMath::Clamp(Age/.24f,0.f,1.f), Enter = bEntering ? FMath::Clamp(Age/.20f,0.f,1.f) : 1.f;
	SetRenderTranslation(FVector2D((1-Enter)*24, ShiftStart*FMath::Pow(1-T,3)));
	SetRenderScale(FVector2D(1+.08f*FMath::Sin(PI*Enter))); SetRenderOpacity(Enter);
	const FLinearColor Side = Accent(Data.bEnemy);
	const float Glow = Position == 0 ? (bQuiet ? .55f : .55f+.20f*FMath::Cos(2*PI*Pulse/1.6f)) : 0.f;
	Face->SetBrushColor(FMath::Lerp(FLinearColor(.018f,.029f,.042f,.83f),Side,Flash/.22f*.40f+Glow*.13f));
	Stripe->SetBrushColor(Position == 0 ? FMath::Lerp(Side,FLinearColor(FColor(255,214,137)),Glow) : Side);
	if (Delta == 0)
	{
		Label->SetText(Data.Name); Badge->SetColorAndOpacity(Side);
		Badge->SetText(Position == 0 ? NSLOCTEXT("SCOrder","Now","NOW") : FText::AsNumber(Position+1));
		Value->SetText(FText::Format(NSLOCTEXT("SCOrder","AV","AV {0}"),FText::AsNumber(Data.AV)));
	}
}

void USCActionCard::NativeTick(const FGeometry& Geometry, float Delta)
{
	Super::NativeTick(Geometry,Delta);
	if (!bQuiet && (Age < .25f || Position == 0)) PaintState(Delta);
}

void USCActionCard::Depart(float T)
{
	bDeparting = true; SetRenderTranslation(FVector2D(0,-16*T*T)); SetRenderOpacity(1-T);
}

TSharedRef<SWidget> USCActionQueue::RebuildWidget()
{
	if (!WidgetTree->RootWidget)
	{
		auto* Frame = WidgetTree->ConstructWidget<USizeBox>(); WidgetTree->RootWidget = Frame;
		Frame->SetMaxDesiredHeight(Step*5); Frame->SetWidthOverride(220);
		auto* Scroll = WidgetTree->ConstructWidget<UScrollBox>(); Frame->SetContent(Scroll);
		Rows = WidgetTree->ConstructWidget<UVerticalBox>(); Scroll->AddChild(Rows);
	}
	if (!Pending.IsEmpty() && Shown.IsEmpty()) Commit(false);
	return Super::RebuildWidget();
}

void USCActionQueue::SetOrder(const TArray<FSCActionCardData>& Entries, int32 TurnSequence, bool bReducedMotion)
{
	const bool Changed = bQuiet != bReducedMotion || PendingSequence != TurnSequence || Pending.Num() != Entries.Num() || !Algo::Compare(Pending, Entries, Same);
	if (!Changed) return;
	Pending = Entries; PendingSequence = TurnSequence; bQuiet = bReducedMotion;
	if (!Rows) return;
	const bool Advance = !Shown.IsEmpty() && !Entries.IsEmpty() && (TurnSequence != ShownSequence || Shown[0].UnitId != Entries[0].UnitId);
	if (Advance && !bQuiet) { if (DepartAge < 0) DepartAge = 0; return; }
	Commit(Advance);
}

void USCActionQueue::NativeTick(const FGeometry& Geometry, float Delta)
{
	Super::NativeTick(Geometry, Delta);
	if (DepartAge < 0 || Cards.IsEmpty()) return;
	DepartAge += Delta;
	const float Hold = Shown[0].bEnemy ? .85f : 0.f;
	const float T = FMath::Clamp((DepartAge-Hold)/GhostTime,0.f,1.f);
	Cards[0]->Depart(T);
	if (T >= 1) Commit(true);
}

void USCActionQueue::Commit(bool Advance)
{
	TArray<TObjectPtr<USCActionCard>> Next;
	TSet<int32> Used;
	if (Advance) Used.Add(0);
	Rows->ClearChildren();
	for (int32 I=0; I<Pending.Num(); ++I)
	{
		int32 Old = INDEX_NONE;
		for (int32 J=0; J<Shown.Num(); ++J)
			if (!Used.Contains(J) && Shown[J].UnitId == Pending[I].UnitId) { Old=J; break; }
		USCActionCard* Card = Old == INDEX_NONE ? CreateWidget<USCActionCard>(this) : Cards[Old].Get();
		const bool New = Old == INDEX_NONE;
		if (!New) Used.Add(Old);
		Rows->AddChildToVerticalBox(Card)->SetPadding(FMargin(0,0,0,6));
		Card->Present(Pending[I],I,New?0:Old-I,New,!New && (Shown[Old].AV != Pending[I].AV || Old != I),bQuiet);
		Next.Add(Card);
	}
	Cards = MoveTemp(Next); Shown = Pending; ShownSequence = PendingSequence; DepartAge = -1;
}
