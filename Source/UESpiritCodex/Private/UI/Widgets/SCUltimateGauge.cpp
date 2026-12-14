#include "SCUltimateGauge.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

USCUltimateGauge::USCUltimateGauge(const FObjectInitializer& Init) : Super(Init)
{
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Asset(TEXT("/Game/SpiritCodex/UI/Materials/M_UI_UltimateGauge.M_UI_UltimateGauge"));
	GaugeMaterial = Asset.Object;
	SetVisibility(ESlateVisibility::HitTestInvisible);
	SetDesiredSizeOverride(FVector2D(60,60));
}

void USCUltimateGauge::SetResource(float Current, float Capacity, bool bSpecialResource, bool bCanCast)
{
	SetResourceWithCost(Current, Capacity, Capacity, bSpecialResource, bCanCast);
}

void USCUltimateGauge::SetResourceWithCost(float Current, float Capacity, float CastCost, bool bSpecialResource, bool bCanCast)
{
	const bool bValid = FMath::IsFinite(Current) && FMath::IsFinite(Capacity) && Capacity > 0.f;
	const float Stored = bValid ? FMath::Clamp(Current, 0.f, Capacity) : 0.f;
	Fill = bValid ? Stored / Capacity : 0.f;
	bSpecial = bSpecialResource;
	bReady = bValid && FMath::IsFinite(CastCost) && CastCost > 0.f && Stored >= CastCost && bCanCast;
	Apply();
}

void USCUltimateGauge::SynchronizeProperties()
{
	Super::SynchronizeProperties();
	Apply();
}

void USCUltimateGauge::Apply()
{
	if (!GaugeMaterial) return;
	if (!GetBrush().GetResourceObject()) SetBrushFromMaterial(GaugeMaterial);
	if (auto* MID = GetDynamicMaterial())
	{
		MID->SetScalarParameterValue(TEXT("Fill"), Fill);
		MID->SetScalarParameterValue(TEXT("Special"), bSpecial ? 1.f : 0.f);
		MID->SetScalarParameterValue(TEXT("Ready"), bReady ? 1.f : 0.f);
	}
}
