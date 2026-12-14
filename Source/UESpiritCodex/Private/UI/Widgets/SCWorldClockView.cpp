#include "SCWorldClockView.h"

#include "Components/TextBlock.h"
#include "INotifyFieldValueChanged.h"
#include "SCInstrumentPainter.h"
#include "UI/ViewModels/SCWorldClockViewModel.h"
#include "Widgets/SLeafWidget.h"

namespace
{
	class SSCWorldClockDial : public SLeafWidget
	{
	  public:
		SLATE_BEGIN_ARGS(SSCWorldClockDial)
		{
		}
		SLATE_ARGUMENT(TWeakObjectPtr<USCWorldClockView>, Owner) SLATE_END_ARGS() void Construct(const FArguments& Args)
		{
			Owner = Args._Owner;
			SetVisibility(EVisibility::HitTestInvisible);
		}
		virtual FVector2D ComputeDesiredSize(float) const override
		{
			return FVector2D(126, 126);
		}
		virtual int32 OnPaint(
			const FPaintArgs&,
			const FGeometry& G,
			const FSlateRect&,
			FSlateWindowElementList& Out,
			int32 Layer,
			const FWidgetStyle& Style,
			bool) const override
		{
			const FVector2D Size = G.GetLocalSize();
			const float Diameter = FMath::Min(Size.X, Size.Y);
			if (Diameter <= 8)
			{
				return Layer;
			}
			FSCInstrumentPainter P{G, Out, Layer, Size * 0.5, Diameter / 126.f, Style.GetColorAndOpacityTint()};
			const auto* VM = Owner.IsValid() ? Owner->GetWorldClockViewModel() : nullptr;
			const int64 Total = VM ? VM->GetCommittedMinutes() : 0;
			const int32 Cycle = (Total % 40320 + 40320) % 40320;
			const int32 Minute = Cycle % 1440, Day = Cycle / 1440, Season = Day / 7;
			const FLinearColor Seasons[] = {
				FColor(120, 208, 138), FColor(242, 193, 78), FColor(224, 138, 79), FColor(130, 184, 232)};
			const FLinearColor Glow[] = {
				FColor(200, 247, 206), FColor(255, 230, 163), FColor(255, 192, 138), FColor(210, 235, 255)};
			const FLinearColor Phases[] = {
				FColor(143, 184, 232), FColor(240, 200, 90), FColor(224, 137, 86), FColor(97, 119, 201)};
			const int32 Starts[] = {300, 420, 1020, 1140, 1740};
			const FLinearColor Edge(FColor(80, 99, 119)), Muted(FColor(159, 175, 191)), Back(FColor(18, 25, 38));
			P.Disc({}, 61.5, Back.CopyWithNewOpacity(.94f), 72);
			int32 Phase = 3;
			if (VM)
			{
				P.Disc({}, 54, Seasons[Season].CopyWithNewOpacity(.05f), 72);
				constexpr double Gap = .018 / UE_TWO_PI;
				for (int32 I = 0; I < 4; ++I)
				{
					const double Begin = I * .25 + Gap, End = (I + 1) * .25 - Gap;
					const bool Active = I == Season;
					if (Active)
					{
						P.Arc(55.5, Begin, End, Seasons[I].CopyWithNewOpacity(.18f), 10.5, 24);
					}
					P.Arc(54, Begin, End, Seasons[I].CopyWithNewOpacity(Active ? 1.f : .4f), Active ? 7.f : 5.04f, 24);
					if (Active && Day % 7)
					{
						P.Arc(48.5, Begin, FMath::Lerp(Begin, End, (Day % 7) / 7.), Glow[I], 2, 20);
					}
					const bool InPhase = (Minute - Starts[I] + 1440) % 1440 < Starts[I + 1] - Starts[I];
					if (InPhase)
					{
						Phase = I;
					}
					P.Arc(
						47.5,
						Starts[I] / 1440. + .012 / UE_TWO_PI,
						Starts[I + 1] / 1440. - .012 / UE_TWO_PI,
						Phases[I].CopyWithNewOpacity(InPhase ? .95f : .42f),
						InPhase ? 3.2f : 2.3f,
						28);
				}
			}
			else
			{
				P.Arc(54, 0, 1, Edge, 5.6, 72);
			}
			for (int32 I = 0; I < 24; ++I)
			{
				const FVector2D D = P.Direction(I / 24.);
				P.Path({D * (I % 6 ? 39.5 : 38.3), D * 42.5}, Muted, I % 6 ? 1.f : 1.2f);
			}
			if (VM)
			{
				const FVector2D D = P.Direction(Minute / 1440.);
				P.Path({D * 18.45, D * 35.67}, Phases[Phase], 2);
				P.Disc(D * 35.67, 2.2, Phases[Phase], 12);
				P.Disc({}, 2.6, FLinearColor::White, 16);
				P.Disc({}, 1.2, Back, 12);
			}
			static const FText Names[] = {NSLOCTEXT("SCClock","Dawn","黎明"),
				NSLOCTEXT("SCClock","Day","白天"), NSLOCTEXT("SCClock","Dusk","黄昏"), NSLOCTEXT("SCClock","Night","夜晚")};
			static const FText SeasonsText[] = {NSLOCTEXT("SCClock","Spring","春"),
				NSLOCTEXT("SCClock","Summer","夏"), NSLOCTEXT("SCClock","Autumn","秋"), NSLOCTEXT("SCClock","Winter","冬")};
			P.Caption(
				VM ? VM->GetTimeText() : FText::FromString(TEXT("--:--")), {}, .5f, 22, FLinearColor::White, true);
			P.Caption(
				VM ? Names[Phase]
				   : NSLOCTEXT("SCClock","Unknown","未知"), {0, 17}, .5f, 12, VM ? Phases[Phase] : Muted, true);
			P.Caption(
				VM
				? FText::Format(
					  NSLOCTEXT("SCClock","DayInSeason","{0} {1}/7"), SeasonsText[Season], FText::AsNumber(1 + Day % 7))
				: FText::FromString(TEXT("--")), {0, 31}, .5f, 11, VM ? Glow[Season] : Muted, true);
			P.Arc(61.5, 0, 1, Edge, 1, 72);
			return P.Layer;
		}

	  private:
		TWeakObjectPtr<USCWorldClockView> Owner;
	};
} // namespace

void USCWorldClockView::SetWorldClockViewModel(USCWorldClockViewModel* InViewModel)
{
	if (WorldClockViewModel == InViewModel && InViewModel)
	{
		return;
	}
	UnsubscribeFromViewModel();
	WorldClockViewModel = InViewModel ? InViewModel : NewObject<USCWorldClockViewModel>(this);
	if (GetCachedWidget().IsValid())
	{
		SubscribeToViewModel();
	}
}

void USCWorldClockView::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (!WorldClockViewModel)
	{
		WorldClockViewModel = NewObject<USCWorldClockViewModel>(this);
	}
}

TSharedRef<SWidget> USCWorldClockView::RebuildWidget()
{
	return SNew(SSCWorldClockDial).Owner(this);
}

void USCWorldClockView::NativeConstruct()
{
	Super::NativeConstruct();
	SubscribeToViewModel();
}

void USCWorldClockView::NativeDestruct()
{
	UnsubscribeFromViewModel();
	Super::NativeDestruct();
}

void USCWorldClockView::SubscribeToViewModel()
{
	UnsubscribeFromViewModel();
	if (!WorldClockViewModel)
	{
		return;
	}
	SubscribedViewModel = WorldClockViewModel;
	TimeTextChangedHandle = WorldClockViewModel->AddFieldValueChangedDelegate(
		USCWorldClockViewModel::FFieldNotificationClassDescriptor::CommittedMinutes,
		INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(
			this, &USCWorldClockView::HandleTimeTextChanged));
	UpdateTimeText();
}

void USCWorldClockView::UnsubscribeFromViewModel()
{
	if (SubscribedViewModel.IsValid() && TimeTextChangedHandle.IsValid())
	{
		SubscribedViewModel->RemoveFieldValueChangedDelegate(
			USCWorldClockViewModel::FFieldNotificationClassDescriptor::CommittedMinutes, TimeTextChangedHandle);
	}
	SubscribedViewModel.Reset();
	TimeTextChangedHandle.Reset();
}

void USCWorldClockView::UpdateTimeText()
{
	if (TSharedPtr<SWidget> Widget = GetCachedWidget())
	{
		Widget->Invalidate(EInvalidateWidgetReason::Paint);
	}
}

void USCWorldClockView::HandleTimeTextChanged(UObject*, UE::FieldNotification::FFieldId)
{
	UpdateTimeText();
}
