#include "World/Platforms/SCPlatformMovement.h"

#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "World/Platforms/SCPlatform.h"

bool USCPlatformMovement::CanDrop() const
{
	const FHitResult& Hit = CurrentFloor.HitResult;
	const ISCPlatformSurface* Surface = Cast<ISCPlatformSurface>(Hit.GetActor());
	const USCPlatformBehavior* Behavior = Surface ? Hit.GetActor()->FindComponentByClass<USCPlatformBehavior>() : nullptr;
	return IsMovingOnGround() && bWantsToCrouch && CurrentFloor.IsWalkableFloor() && CurrentFloor.GetDistanceToFloor() <= 4.f &&
		Behavior && Behavior->bOneWay && Surface->GetSurfaceBox() == Hit.GetComponent() && Hit.ImpactNormal.Z > .5f;
}

bool USCPlatformMovement::TryDrop()
{
	if (!CanDrop())
	{
		return false;
	}
	DropSurface = CurrentFloor.HitResult.GetActor();
	DropRemaining = .2f;
	SetMovementMode(MOVE_Falling);
	return true;
}

void USCPlatformMovement::OnTeleported()
{
	DropSurface.Reset();
	DropRemaining = 0.f;
	Super::OnTeleported();
}

void USCPlatformMovement::StartNewPhysics(float DeltaTime, int32 Iterations)
{
	if (!HasValidData())
	{
		return;
	}
	UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
	const FVector Center = Capsule->GetComponentLocation();
	const double Feet = Center.Z - Capsule->GetScaledCapsuleHalfHeight();
	TArray<AActor*, TInlineAllocator<8>> Added;
	for (TActorIterator<ASCPlatform> It(GetWorld()); It; ++It)
	{
		if (!It->Behavior->bOneWay)
		{
			continue;
		}
		const auto* Box = It->GetSurfaceBox();
		const bool bDropping = DropRemaining > 0.f && DropSurface.Get() == *It;
		if ((bDropping || Feet < Box->Bounds.GetBox().Max.Z - 2. || Velocity.Z > 0.) && !Capsule->GetMoveIgnoreActors().Contains(*It))
		{
			Capsule->IgnoreActorWhenMoving(*It, true);
			Added.Add(*It);
		}
	}
	// Use movement's supporting component, not capsule proximity or the route's player.
	if (Iterations == 0 && IsMovingOnGround() && CurrentFloor.IsWalkableFloor() && CurrentFloor.GetDistanceToFloor() <= 4.f)
	{
		auto* Platform = Cast<ASCPlatform>(CurrentFloor.HitResult.GetActor());
		if (Platform && CharacterOwner->GetMovementBase() == Platform->Geometry &&
			CurrentFloor.HitResult.GetComponent() == Platform->Geometry && !Platform->IsHidden())
		{
			Platform->Behavior->Touch();
			if (Platform->Behavior->BeltSpeed != 0)
			{
				FHitResult Hit;
				SafeMoveUpdatedComponent(FVector(Platform->Behavior->BeltSpeed * DeltaTime, 0, 0), UpdatedComponent->GetComponentQuat(), true, Hit);
				bForceNextFloorCheck = true;
			}
		}
	}
	// Ignore entries belong to this movement sweep only, including recursive physics transitions.
	Super::StartNewPhysics(DeltaTime, Iterations);
	for (AActor* Actor : Added)
	{
		Capsule->IgnoreActorWhenMoving(Actor, false);
	}
	if (Iterations == 0)
	{
		DropRemaining = FMath::Max(0.f, DropRemaining - DeltaTime);
	}
}
