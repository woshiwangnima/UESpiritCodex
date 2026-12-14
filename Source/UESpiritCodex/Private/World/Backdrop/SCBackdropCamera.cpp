#include "World/Backdrop/SCBackdropCamera.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"

void USCBackdropCamera::GetCameraView(float DeltaTime, FMinimalViewInfo& DesiredView)
{
	Super::GetCameraView(DeltaTime, DesiredView);
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn || !Pawn->IsLocallyControlled() || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (!Backdrop)
	{
		const FString Map = UGameplayStatics::GetCurrentLevelName(this);
		static const TSet<FString> Maps = {TEXT("L_Prologue"), TEXT("L_prologue_walk"), TEXT("L_quiet_lane"),
			TEXT("L_run_lane"), TEXT("L_crouch_lane"), TEXT("L_start_room")};
		if (!Maps.Contains(Map))
		{
			return;
		}
		Backdrop = NewObject<UStaticMeshComponent>(GetOwner());
		Backdrop->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Backdrop->SetCanEverAffectNavigation(false);
		Backdrop->SetGenerateOverlapEvents(false);
		Backdrop->SetOnlyOwnerSee(true);
		Backdrop->SetCastShadow(false);
		Backdrop->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
		Backdrop->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr,
			TEXT("/Game/SpiritCodex/World/Backdrop/M_LaneDepth.M_LaneDepth")));
		Backdrop->RegisterComponent();
	}
	// The existing scenery is at Y=-160; foreground terrain extends to Y=-32.
	Backdrop->SetWorldTransform(FTransform(FRotator(0, 0, 90),
		FVector(DesiredView.Location.X, -120, DesiredView.Location.Z), FVector(50, 50, 1)));
}
