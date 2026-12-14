#pragma once

#include "GameFramework/CharacterMovementComponent.h"
#include "SCPlatformMovement.generated.h"

UCLASS()
class USCPlatformMovement : public UCharacterMovementComponent
{
	GENERATED_BODY()
public:
	bool CanDrop() const;
	bool TryDrop();
	virtual void StartNewPhysics(float DeltaTime, int32 Iterations) override;
	virtual void OnTeleported() override;
private:
	float DropRemaining = 0.f;
	TWeakObjectPtr<AActor> DropSurface;
};
