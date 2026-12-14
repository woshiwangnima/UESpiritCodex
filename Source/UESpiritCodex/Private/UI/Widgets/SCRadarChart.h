#pragma once

#include "Blueprint/UserWidget.h"
#include "SCRadarChart.generated.h"

/** Read-only chart. Bounds must describe the same roster and level as the displayed values. */
UCLASS(Blueprintable, meta = (DisableNativeTick))
class USCRadarChart : public UUserWidget
{
	GENERATED_BODY()
  public:
	UFUNCTION(BlueprintCallable, Category = "Radar")
	void SetChart(
		const TArray<FText>& Labels,
		const TArray<float>& Values,
		float Maximum,
		const TArray<float>& Mins,
		const TArray<float>& Maxs);

  protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

  private:
	friend class SSCRadarFace;
	TArray<FText> Names;
	TArray<float> Stats, Ratios;
};
