#include "SCRadarChart.h"
#include "SCInstrumentPainter.h"
#include "Widgets/SLeafWidget.h"

class SSCRadarFace : public SLeafWidget
{
  public:
	SLATE_BEGIN_ARGS(SSCRadarFace)
	{
	}
	SLATE_ARGUMENT(TWeakObjectPtr<USCRadarChart>, Owner) SLATE_END_ARGS() void Construct(const FArguments& Args)
	{
		Owner = Args._Owner;
		SetVisibility(EVisibility::HitTestInvisible);
	}
	virtual FVector2D ComputeDesiredSize(float) const override
	{
		return FVector2D(240, 240);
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
		const USCRadarChart* Model = Owner.Get();
		const FVector2D Size = G.GetLocalSize();
		const float Radius = FMath::Min(Size.X, Size.Y) * .5f - 36.f;
		if (!Model || Model->Ratios.Num() < 3 || Radius <= 8)
		{
			return Layer;
		}
		FSCInstrumentPainter P{G, Out, Layer, Size * .5 + FVector2D(0, 2), 1, Style.GetColorAndOpacityTint()};
		TArray<FVector2D> Axes, Values;
		const FLinearColor Grid(.28f, .33f, .44f, .62f);
		for (int32 I = 0; I < Model->Ratios.Num(); ++I)
		{
			Axes.Add(P.Direction(double(I) / Model->Ratios.Num()) * Radius);
			Values.Add(Axes.Last() * Model->Ratios[I]);
		}
		for (int32 Ring = 1; Ring <= 4; ++Ring)
		{
			TArray<FVector2D> Rim;
			for (const FVector2D Axis : Axes)
			{
				Rim.Add(Axis * (Ring * .25));
			}
			const FVector2D First = Rim[0];
			Rim.Add(First);
			P.Path(Rim, Grid, 1);
		}
		for (const FVector2D Axis : Axes)
		{
			P.Path({FVector2D::ZeroVector, Axis}, Grid, 1);
		}
		P.Fan(FVector2D::ZeroVector, Values, FLinearColor(.30f, .58f, 1, .26f));
		const FVector2D First = Values[0];
		Values.Add(First);
		P.Path(Values, FLinearColor(.55f, .78f, 1, .95f), 2);
		for (int32 I = 0; I < Axes.Num(); ++I)
		{
			P.Disc(Values[I], 3, FLinearColor(.88f, .94f, 1), 16);
			const FVector2D D = Axes[I] / Radius;
			P.Caption(
				FText::Format(
					NSLOCTEXT("SCRadar","AxisValue","{0} {1}"),
						Model->Names[I],
						FText::AsNumber(FMath::RoundToInt(Model->Stats[I]))),
					D * (Radius + 14),
					D.X > .35    ? 0
					: D.X < -.35 ? 1
								 : .5f,
					12,
					FLinearColor(.72f, .78f, .88f));
		}
		return P.Layer;
	}

  private:
	TWeakObjectPtr<USCRadarChart> Owner;
};

TSharedRef<SWidget> USCRadarChart::RebuildWidget()
{
	return SNew(SSCRadarFace).Owner(this);
}

void USCRadarChart::SetChart(
	const TArray<FText>& Labels,
	const TArray<float>& Values,
	float Maximum,
	const TArray<float>& Mins,
	const TArray<float>& Maxs)
{
	Names = Labels;
	Stats = Values;
	const bool bBounded = !Values.IsEmpty() && Mins.Num() == Values.Num() && Maxs.Num() == Values.Num();
	if (!(Maximum > 0))
	{
		Maximum = 1;
		for (float Value : Values)
		{
			Maximum = FMath::Max(Maximum, Value * 1.12f);
		}
	}
	Ratios.Reset();
	for (int32 I = 0; I < FMath::Min(Labels.Num(), Values.Num()); ++I)
	{
		const float Ratio =
			bBounded ? (Maxs[I] <= Mins[I] ? .5f : (Values[I] - Mins[I]) / (Maxs[I] - Mins[I])) : Values[I] / Maximum;
		Ratios.Add(FMath::Clamp(Ratio, 0.f, 1.f));
	}
	if (TSharedPtr<SWidget> W = GetCachedWidget())
	{
		W->Invalidate(EInvalidateWidgetReason::Paint);
	}
}
