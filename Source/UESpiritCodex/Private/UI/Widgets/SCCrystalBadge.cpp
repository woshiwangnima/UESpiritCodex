#include "SCCrystalBadge.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

USCCrystalBadge::USCCrystalBadge(const FObjectInitializer& Init) : Super(Init)
{
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Asset(TEXT("/Game/SpiritCodex/UI/Materials/M_UI_CrystalBadge.M_UI_CrystalBadge"));
	CrystalMaterial = Asset.Object;
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void USCCrystalBadge::SetAwakening(int32 Rank)
{
	const bool bReset = bWeapon;
	bWeapon = false;
	Count = 6;
	AnimateTo(Rank, bReset);
}

void USCCrystalBadge::SetRefinement(int32 Rank, int32 Maximum)
{
	const bool bReset = !bWeapon || Count != FMath::Clamp(Maximum, 1, 7);
	bWeapon = true;
	Count = FMath::Clamp(Maximum, 1, 7);
	AnimateTo(Rank, bReset);
}

void USCCrystalBadge::AnimateTo(int32 Rank, bool bReset)
{
	Level = FMath::Clamp(Rank, 0, Count);
	const double Now = FPlatformTime::Seconds();
	const double Distance = FMath::Abs(Level - Motion.Value(Now));
	Motion.Target(Level, Now, bReset || !GetCachedWidget().IsValid() ? 0. : .22 + .09*Distance);
	ApplyBadge();
	if (Motion.Moving(Now) && !Animation.IsValid())
		Animation = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &USCCrystalBadge::Animate));
}

bool USCCrystalBadge::Animate(float)
{
	const double Now = FPlatformTime::Seconds();
	if (auto* Instance = GetDynamicMaterial()) Instance->SetScalarParameterValue(TEXT("Rank"), Motion.Value(Now));
	if (Motion.Moving(Now)) return true;
	Animation.Reset();
	return false;
}

void USCCrystalBadge::ReleaseSlateResources(bool bReleaseChildren)
{
	FTSTicker::GetCoreTicker().RemoveTicker(Animation);
	Animation.Reset();
	Motion.Target(Level, FPlatformTime::Seconds(), 0.);
	Super::ReleaseSlateResources(bReleaseChildren);
}

void USCCrystalBadge::SynchronizeProperties()
{
	Super::SynchronizeProperties();
	if (!Motion.bInitialized) Motion.Target(Level, FPlatformTime::Seconds(), 0.);
	ApplyBadge();
}

void USCCrystalBadge::ApplyBadge()
{
	if (!CrystalMaterial) return;
	if (!GetBrush().GetResourceObject()) SetBrushFromMaterial(CrystalMaterial);
	if (UMaterialInstanceDynamic* Instance = GetDynamicMaterial())
	{
		Instance->SetScalarParameterValue(TEXT("Rank"), Motion.Value(FPlatformTime::Seconds()));
		Instance->SetScalarParameterValue(TEXT("Count"), Count);
		Instance->SetScalarParameterValue(TEXT("Weapon"), bWeapon ? 1.f : 0.f);
	}
	SetDesiredSizeOverride(bWeapon ? FVector2D(36,36) : FVector2D(28,28));
}
