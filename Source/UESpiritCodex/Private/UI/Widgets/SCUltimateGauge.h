#pragma once

#include "Components/Image.h"
#include "SCUltimateGauge.generated.h"

/** Read-only indicator. The caller owns the resource and the permission to cast. */
UCLASS()
class USCUltimateGauge : public UImage
{
	GENERATED_BODY()
public:
	USCUltimateGauge(const FObjectInitializer& Init);
	UFUNCTION(BlueprintCallable, Category="Ultimate")
	void SetResource(float Current, float Capacity, bool bSpecialResource, bool bCanCast);
	/** Fill uses Capacity; the activation glow uses CastCost and the caller's permission. */
	UFUNCTION(BlueprintCallable, Category="Ultimate")
	void SetResourceWithCost(float Current, float Capacity, float CastCost, bool bSpecialResource, bool bCanCast);
	virtual void SynchronizeProperties() override;
private:
	UPROPERTY() TObjectPtr<UMaterialInterface> GaugeMaterial;
	float Fill = 0;
	bool bSpecial = false;
	bool bReady = false;
	void Apply();
};
