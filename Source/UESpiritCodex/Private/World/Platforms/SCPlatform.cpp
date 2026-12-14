#include "World/Platforms/SCPlatform.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"

ASCPlatform::ASCPlatform()
{
	Geometry = CreateDefaultSubobject<UBoxComponent>(TEXT("Geometry"));
	SetRootComponent(Geometry);
	Geometry->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Geometry->SetCollisionResponseToAllChannels(ECR_Ignore);
	Geometry->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	Geometry->SetGenerateOverlapEvents(false);
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Rim = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Rim"));
	for (UStaticMeshComponent* Mesh : {Body.Get(), Rim.Get()})
	{
		Mesh->SetupAttachment(Geometry);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	Behavior = CreateDefaultSubobject<USCPlatformBehavior>(TEXT("Behavior"));
}

UBoxComponent* ASCPlatform::GetSurfaceBox() const
{
	return Geometry;
}

USCPlatformBehavior::USCPlatformBehavior()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void USCPlatformBehavior::Touch()
{
	if (CollapseDelay > 0 && Age < 0)
	{
		Age = 0;
		SetComponentTickEnabled(true);
	}
}

void USCPlatformBehavior::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
	Super::TickComponent(DeltaTime, TickType, TickFunction);
	auto* Platform = CastChecked<ASCPlatform>(GetOwner());
	if (Age < 0)
	{
		return;
	}
	Age += DeltaTime;
	if (Age < CollapseDelay)
	{
		// Blink the trim only; the warning must not disturb the supporting box.
		Platform->Rim->SetVisibility((FMath::FloorToInt(Age * 12) % 2) != 0);
		return;
	}
	if (!Platform->IsHidden())
	{
		Platform->Geometry->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		Platform->SetActorHiddenInGame(true);
	}
	if (Age < CollapseDelay + 2.)
	{
		return;
	}
	const FBox Clearance = Platform->Geometry->Bounds.GetBox().ExpandBy(32.);
	for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
	{
		if (Clearance.IsInsideOrOn(It->GetActorLocation()))
		{
			return;
		}
	}
	Platform->Geometry->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	Platform->Rim->SetVisibility(true);
	Platform->SetActorHiddenInGame(false);
	Age = -1;
	SetComponentTickEnabled(false);
}
