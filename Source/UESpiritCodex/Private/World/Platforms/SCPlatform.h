#pragma once
#include "Components/ActorComponent.h"
#include "GameFramework/Actor.h"
#include "UObject/Interface.h"
#include "SCPlatform.generated.h"

class UBoxComponent;
class UStaticMeshComponent;

UINTERFACE(MinimalAPI)
class USCPlatformSurface : public UInterface
{
	GENERATED_BODY()
};

class ISCPlatformSurface
{
	GENERATED_BODY()
public:
	virtual UBoxComponent* GetSurfaceBox() const = 0;
};

UCLASS()
class USCPlatformBehavior : public UActorComponent
{
	GENERATED_BODY()
public:
	USCPlatformBehavior();
	void Touch();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
	UPROPERTY(EditAnywhere, Category="Platform")
	bool bOneWay = false;
	UPROPERTY(EditAnywhere, Category="Platform")
	double CollapseDelay = 0;
	UPROPERTY(EditAnywhere, Category="Platform")
	double BeltSpeed = 0;
private:
	double Age = -1;
};

UCLASS()
class ASCPlatform : public AActor, public ISCPlatformSurface
{
	GENERATED_BODY()
public:
	ASCPlatform();
	virtual UBoxComponent* GetSurfaceBox() const override;
	UPROPERTY(EditInstanceOnly, Category="Platform")
	FName RoomId;
	UPROPERTY(EditInstanceOnly, Category="Platform")
	FName PlatformId;
	UPROPERTY(VisibleAnywhere, Category="Platform")
	TObjectPtr<UBoxComponent> Geometry;
	UPROPERTY(VisibleAnywhere, Category="Platform")
	TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere, Category="Platform")
	TObjectPtr<UStaticMeshComponent> Rim;
	UPROPERTY(VisibleAnywhere, Category="Platform")
	TObjectPtr<USCPlatformBehavior> Behavior;
};
