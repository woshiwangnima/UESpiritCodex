#include "SCBattleVitals.h"
#include "SCDisplayTween.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"

namespace
{
FLinearColor ShieldColor(const FString& Key)
{
	if (Key == TEXT("physical")) return FColor(184,201,224);
	if (Key == TEXT("magical")) return FColor(168,184,255);
	if (Key == TEXT("element:Earth")) return FColor(217,119,6);
	return FColor(158,235,255);
}

class SSCBattleVitals : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SSCBattleVitals) {}
		SLATE_ARGUMENT(FSCBattleVitals, Data)
		SLATE_ARGUMENT(TSharedPtr<FSCDisplayTween>, Motion)
	SLATE_END_ARGS()
	void Construct(const FArguments& Args)
	{
		Data = Args._Data;
		Motion = Args._Motion;
		const double Now = FPlatformTime::Seconds();
		const double Ratio = FMath::Clamp(Data.Health/FMath::Max(1.,Data.Maximum),0.,1.);
		Motion->Target(Ratio, Now, Ratio < Motion->Value(Now) ? .34 : .46);
		if (Motion->Moving(Now))
			RegisterActiveTimer(0.f, FWidgetActiveTimerDelegate::CreateSP(this, &SSCBattleVitals::Animate));
		double Total = 0;
		for (const auto& Shield : Data.Shields) Total += FMath::Max(0., Shield.Value);
		Caption = FText::Format(NSLOCTEXT("SCBattleUI","UnitHP","{0}  {1}/{2}"), Data.Name, FText::AsNumber(FMath::RoundToInt64(Data.Health)), FText::AsNumber(FMath::RoundToInt64(Data.Maximum)));
		if (Total > 0) Caption = FText::Format(NSLOCTEXT("SCBattleUI","WithShield","{0}  +{1}"), Caption, FText::AsNumber(FMath::RoundToInt64(Total)));
		SetVisibility(EVisibility::HitTestInvisible);
	}
	FVector2D ComputeDesiredSize(float) const override { return FVector2D(220,40); }
	int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 L, const FWidgetStyle& Style, bool) const override
	{
		const float W = G.GetLocalSize().X;
		if (W <= 0) return L;
		auto Rect = [&](float X,float Y,float Width,float H,FLinearColor Color)
		{
			if (Width <= 0) return;
			FSlateDrawElement::MakeBox(Out, ++L, G.ToPaintGeometry(FVector2f(Width,H), FSlateLayoutTransform(FVector2f(X,Y))), FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None, Color * Style.GetColorAndOpacityTint());
		};
		const double Max = FMath::Max(1., Data.Maximum);
		const float Ratio = Motion->Value(FPlatformTime::Seconds());
		const FLinearColor Back(FColor(31,33,43));
		Rect(0,26,W,9,Back);
		Rect(0,26,W*Ratio,9,Ratio <= .3f ? FColor(242,158,71) : FColor(107,214,117));
		const double Step = Max > 6000 ? 500. * FMath::Max(1., FMath::CeilToDouble(Max/(500.*FMath::Max(1.f,W/3.f)))) : 100.;
		for (double V = Step; V < Max; V += Step)
		{
			const bool Major = FMath::Fmod(V,500.) == 0;
			const float X = W*V/Max;
			if (Major) { Rect(X-1,25,3,13,FLinearColor::Black); Rect(X,25,1,12,FColor(220,225,230)); }
			else Rect(X,32,1,3,FColor(75,82,89));
		}
		float Right = W;
		if (!Data.Shields.IsEmpty()) Rect(0,21,W,3,Back);
		for (int32 I = Data.Shields.Num()-1; I >= 0 && Right > 0; --I)
		{
			const auto& S = Data.Shields[I];
			const float Width = FMath::Clamp(double(W)*S.Value/Max,0.,double(Right));
			Right -= Width;
			Rect(Right,21,Width > 2 ? Width-1 : Width,3,ShieldColor(S.Key));
		}
		FSlateDrawElement::MakeText(Out, ++L, G.ToPaintGeometry(), Caption, FCoreStyle::GetDefaultFontStyle("Regular",10), ESlateDrawEffect::None, Style.GetColorAndOpacityTint());
		return L;
	}
private:
	EActiveTimerReturnType Animate(double, float)
	{
		Invalidate(EInvalidateWidgetReason::Paint);
		return Motion->Moving(FPlatformTime::Seconds()) ? EActiveTimerReturnType::Continue : EActiveTimerReturnType::Stop;
	}
	TSharedPtr<FSCDisplayTween> Motion;
	FSCBattleVitals Data;
	FText Caption;
};
}

TSharedRef<SWidget> SCMakeBattleVitals(const FSCBattleVitals& Data, TSharedPtr<FSCDisplayTween> HealthMotion)
{
	if (!HealthMotion) HealthMotion = MakeShared<FSCDisplayTween>();
	return SNew(SSCBattleVitals).Data(Data).Motion(HealthMotion);
}
