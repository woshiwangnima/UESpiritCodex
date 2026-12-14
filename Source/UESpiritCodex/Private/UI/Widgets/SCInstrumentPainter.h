#pragma once

#include "CoreMinimal.h"
#include "Rendering/DrawElements.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"

// Coordinates are local Slate units. The caller chooses the design scale and origin.
struct FSCInstrumentPainter
{
	const FGeometry& Geometry;
	FSlateWindowElementList& Out;
	int32 Layer;
	FVector2D Origin;
	float Scale;
	FLinearColor Tint;

	static FVector2D Direction(double Turn)
	{
		const double Angle = UE_TWO_PI * Turn - UE_HALF_PI;
		return FVector2D(FMath::Cos(Angle), FMath::Sin(Angle));
	}

	void Path(const TArray<FVector2D>& Points, FLinearColor Color, float Width)
	{
		TArray<FVector2D> Local;
		Local.Reserve(Points.Num());
		for (const FVector2D& P : Points)
		{
			Local.Add(Origin + P * Scale);
		}
		FSlateDrawElement::MakeLines(
			Out, ++Layer, Geometry.ToPaintGeometry(), Local, ESlateDrawEffect::None, Color * Tint, true, Width * Scale);
	}

	void Arc(float Radius, double Begin, double End, FLinearColor Color, float Width, int32 Segments)
	{
		TArray<FVector2D> Points;
		Points.Reserve(Segments + 1);
		for (int32 I = 0; I <= Segments; ++I)
		{
			Points.Add(Direction(FMath::Lerp(Begin, End, double(I) / Segments)) * Radius);
		}
		Path(Points, Color, Width);
	}

	// Both instruments use star-shaped polygons about the specified center.
	void Fan(FVector2D Center, const TArray<FVector2D>& Rim, FLinearColor Color)
	{
		if (Rim.Num() < 3 || uint64(Rim.Num()) >= TNumericLimits<SlateIndex>::Max())
		{
			return;
		}
		TArray<FSlateVertex> Vertices;
		TArray<SlateIndex> Indices;
		const FColor Packed = (Color * Tint).ToFColorSRGB();
		auto Vertex = [&](FVector2D P) {
			Vertices.Add(
				FSlateVertex::Make<ESlateVertexRounding::Disabled>(
					Geometry.GetAccumulatedRenderTransform(),
					FVector2f(Origin + P * Scale),
					FVector2f(0.5f, 0.5f),
					Packed));
		};
		Vertex(Center);
		for (int32 I = 0; I < Rim.Num(); ++I)
		{
			Vertex(Rim[I]);
			Indices.Append({0, SlateIndex(I + 1), SlateIndex(1 + (I + 1) % Rim.Num())});
		}
		const auto Handle =
			FSlateApplication::Get().GetRenderer()->GetResourceHandle(*FCoreStyle::Get().GetBrush("WhiteBrush"));
		FSlateDrawElement::MakeCustomVerts(Out, ++Layer, Handle, Vertices, Indices, nullptr, 0, 0);
	}

	void Disc(FVector2D Center, float Radius, FLinearColor Color, int32 Segments)
	{
		TArray<FVector2D> Rim;
		for (int32 I = 0; I < Segments; ++I)
		{
			Rim.Add(Center + Direction(double(I) / Segments) * Radius);
		}
		Fan(Center, Rim, Color);
	}

	void Caption(
		const FText& Text,
		FVector2D Center,
		float HorizontalAlignment,
		int32 Pixels,
		FLinearColor Color,
		bool bOutline = false)
	{
		FSlateFontInfo Font =
			FCoreStyle::GetDefaultFontStyle("Regular", FMath::Max(1, FMath::RoundToInt(Pixels * Scale * 0.75)));
		Font.OutlineSettings.OutlineSize = bOutline ? 1 : 0;
		const FVector2D Size = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Text, Font);
		const FVector2D Offset = Origin + Center * Scale - Size * FVector2D(HorizontalAlignment, 0.5);
		FSlateDrawElement::MakeText(
			Out,
			++Layer,
			Geometry.ToPaintGeometry(FVector2f(Size), FSlateLayoutTransform(FVector2f(Offset))),
			Text,
			Font,
			ESlateDrawEffect::None,
			Color * Tint);
	}
};
