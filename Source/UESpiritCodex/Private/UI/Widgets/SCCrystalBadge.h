#pragma once

#include "Components/Image.h"
#include "SCDisplayTween.h"
#include "Containers/Ticker.h"
#include "SCCrystalBadge.generated.h"

/** UMG image driven by a per-widget UI material instance. */
UCLASS()
class USCCrystalBadge : public UImage
{
	GENERATED_BODY()
public:
	USCCrystalBadge(const FObjectInitializer& Init);
	UFUNCTION(BlueprintCallable, Category="Progression") void SetAwakening(int32 Rank);
	UFUNCTION(BlueprintCallable, Category="Progression") void SetRefinement(int32 Rank, int32 Maximum = 5);
	virtual void SynchronizeProperties() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
private:
	FSCDisplayTween Motion;
	FTSTicker::FDelegateHandle Animation;
	void AnimateTo(int32 Rank, bool bReset);
	bool Animate(float);
	UPROPERTY() TObjectPtr<UMaterialInterface> CrystalMaterial;
	UPROPERTY() int32 Level = 0;
	UPROPERTY() int32 Count = 6;
	UPROPERTY() bool bWeapon = false;
	void ApplyBadge();
};
