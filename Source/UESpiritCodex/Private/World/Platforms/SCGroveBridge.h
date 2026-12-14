#pragma once
#include "World/Platforms/SCPlatform.h"
#include "SCGroveBridge.generated.h"

// Spawn at the room origin; BeginPlay applies the authored rectangle and starts room time.
UCLASS()
class ASCGroveBridge : public ASCPlatform
{
	GENERATED_BODY()
public:
	ASCGroveBridge();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
private:
	FVector Base;
	double RoomTime = 0;
};
