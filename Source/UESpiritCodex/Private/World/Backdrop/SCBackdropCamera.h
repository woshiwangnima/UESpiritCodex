#pragma once

#include "Camera/CameraComponent.h"
#include "SCBackdropCamera.generated.h"

class UStaticMeshComponent;

UCLASS()
class USCBackdropCamera : public UCameraComponent
{
	GENERATED_BODY()

public:
	virtual void GetCameraView(float DeltaTime, FMinimalViewInfo& DesiredView) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Backdrop;
};
