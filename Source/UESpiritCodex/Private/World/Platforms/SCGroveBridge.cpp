#include "World/Platforms/SCGroveBridge.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	struct FGroveBridge
	{
		const TCHAR* Id;
		double X, Y, Width, Height, Distance, Period, Phase;
	};
#include "SCGroveBridge.inl"
}

ASCGroveBridge::ASCGroveBridge()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	RoomId = TEXT("anchor_grove");
	PlatformId = Bridge.Id;
	Geometry->SetMobility(EComponentMobility::Movable);
	Geometry->InitBoxExtent(FVector(Bridge.Width / 2., 32., Bridge.Height / 2.));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	Body->SetStaticMesh(Cube.Object);
	Body->SetRelativeScale3D(Geometry->GetUnscaledBoxExtent() / 50.);
}

void ASCGroveBridge::BeginPlay()
{
	Super::BeginPlay();
	Base = GetActorLocation() + FVector(Bridge.X + Bridge.Width / 2., 0., -(Bridge.Y + Bridge.Height / 2.));
	SetActorLocation(Base);
}

void ASCGroveBridge::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	RoomTime += FMath::Max(0.f, DeltaSeconds);
	const double Angle = 2. * UE_DOUBLE_PI * (RoomTime / Bridge.Period + Bridge.Phase);
	SetActorLocation(Base + FVector(.5 * Bridge.Distance * (1. - FMath::Cos(Angle)), 0., 0.));
}
