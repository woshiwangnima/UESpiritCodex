#include "World/Platforms/SCPlatform.h"
#include "World/Platforms/SCGroveBridge.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/AutomationTest.h"
#include "World/Platforms/SCPlatformMovement.h"
#include "World/ExplorationPlayer/SCExplorationPlayer.h"
#include "World/Prologue/SCPrologueRoute.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCPlatformRoomTest, "SC.Platforms.RealRooms", EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FSCPlatformRoomTest::RunTest(const FString& Parameters)
{
	UWorld* World = nullptr;
	for (const FWorldContext& Context : GEngine->GetWorldContexts())
	{
		if (Context.WorldType == EWorldType::Game)
		{
			World = Context.World();
		}
	}
	if (!TestNotNull(TEXT("Launch with L_Prologue -game"), World))
	{
		return false;
	}
	TActorIterator<ASCPrologueRoute> Route(World);
	if (!TestTrue(TEXT("Active route"), bool(Route)))
	{
		return false;
	}
	bool bExercised = false;
	int32 ModifiersChecked = 0;
	int32 Count = 0;
	for (const SCPrologue::FEntry& Entry : SCPrologue::Catalog())
	{
		if (FCString::Strcmp(Entry.Group, TEXT("platforms")) != 0)
		{
			continue;
		}
		++Count;
		UBoxComponent* Box = Cast<UBoxComponent>(Route->Instance(Entry));
		ASCPlatform* Actor = Box ? Cast<ASCPlatform>(Box->GetOwner()) : nullptr;
		if (!TestNotNull(FString(Entry.Room) + TEXT("/") + Entry.Id, Actor))
		{
			continue;
		}
		if (Actor->RoomId == TEXT("crouch_lane") && (Actor->PlatformId == TEXT("platforms_2") || Actor->PlatformId == TEXT("platforms_5")))
		{
			const FVector Top = Box->GetComponentLocation() + FVector::UpVector * Box->GetScaledBoxExtent().Z;
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			auto SpawnRider = [&](double X)
			{
				auto* Rider = World->SpawnActor<ASCExplorationCharacter>(Top + FVector(X, 0, 34), FRotator::ZeroRotator, Params);
				if (Rider)
				{
					auto* M = Rider->GetCharacterMovement();
					M->bRunPhysicsWithNoController = true;
					M->SetMovementMode(MOVE_Falling);
					for (int32 I = 0; I < 20; ++I) M->TickComponent(1.f/60, LEVELTICK_All, nullptr);
					TestTrue(TEXT("Actual modifier supports rider"), Rider->GetMovementBase() == Box);
				}
				return Rider;
			};
			auto* Rider = SpawnRider(-16);
			if (!TestNotNull(TEXT("Modifier rider"), Rider)) return false;
			auto* M = Rider->GetCharacterMovement();
			if (Actor->PlatformId == TEXT("platforms_5"))
			{
				for (int32 Hz : {30, 60})
				{
					const double Start = Rider->GetActorLocation().X;
					for (int32 I = 0; I < Hz/2; ++I) M->TickComponent(1.f/Hz, LEVELTICK_All, nullptr);
					const double Travel = Rider->GetActorLocation().X - Start;
					AddInfo(FString::Printf(TEXT("crouch_lane belt %d Hz 0.5s dx=%.3f"), Hz, Travel));
					TestTrue(TEXT("Signed belt displacement"), FMath::IsNearlyEqual(Travel, -50., .1));
				}
				M->SetMovementMode(MOVE_Falling);
				M->Velocity.Z = 400;
				const double Start = Rider->GetActorLocation().X;
				for (int32 I = 0; I < 6; ++I) M->TickComponent(1.f/60, LEVELTICK_All, nullptr);
				TestTrue(TEXT("No belt drift after leaving"), FMath::IsNearlyEqual(Start, Rider->GetActorLocation().X, .01));
			}
			else
			{
				auto* Other = SpawnRider(16);
				if (!TestNotNull(TEXT("Second rider"), Other)) return false;
				TestTrue(TEXT("Actual landing armed clock"), Actor->Behavior->IsComponentTickEnabled());
				for (int32 I = 1; I <= 21; ++I)
				{
					Actor->Behavior->TickComponent(1.f/60, LEVELTICK_All, nullptr);
					M->TickComponent(1.f/60, LEVELTICK_All, nullptr);
					Other->GetCharacterMovement()->TickComponent(1.f/60, LEVELTICK_All, nullptr);
					if (I == 1) TestFalse(TEXT("Visible warning changes trim"), Actor->Rim->IsVisible());
					if (I < 21) TestFalse(TEXT("Two riders do not accelerate collapse"), Actor->IsHidden());
				}
				TestTrue(TEXT("Disabled at 21/60s"), Actor->IsHidden() && Box->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Ignore);
				for (int32 I = 0; I < 30; ++I) M->TickComponent(1.f/60, LEVELTICK_All, nullptr);
				TestTrue(TEXT("Actual character fell through"), Rider->GetActorLocation().Z < Top.Z);
				Rider->SetActorLocation(Top + FVector(300, 0, 80));
				Other->SetActorLocation(Top);
				Actor->Behavior->TickComponent(2.f, LEVELTICK_All, nullptr);
				TestTrue(TEXT("Other character within clearance delays recovery"), Actor->IsHidden());
				Other->Destroy();
				Actor->Behavior->TickComponent(1.f/60, LEVELTICK_All, nullptr);
				TestTrue(TEXT("Clearance restores collision and trim"), !Actor->IsHidden() && Actor->Rim->IsVisible() && Box->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block);
				auto* Returned = SpawnRider(0);
				if (Returned) Returned->Destroy();
			}
			Rider->Destroy();
			++ModifiersChecked;
		}
		if (Actor->PlatformId != TEXT("platforms_1") || Actor->RoomId != TEXT("start_room"))
		{
			continue;
		}
		bExercised = true;
		const FVector Top = Box->GetComponentLocation() + FVector::UpVector * Box->GetScaledBoxExtent().Z;
		auto Spawn = [&](FVector Position)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			return World->SpawnActor<ASCExplorationCharacter>(Position, FRotator::ZeroRotator, Params);
		};
		auto* First = Spawn(Top + FVector(-24, 0, 60));
		auto* Second = Spawn(Top + FVector(24, 0, 60));
		if (!First || !Second)
		{
			AddError(TEXT("Could not spawn exploration characters"));
			return false;
		}
		auto* Move = CastChecked<USCPlatformMovement>(First->GetCharacterMovement());
		auto* Other = Second->GetCharacterMovement();
		auto Step = [](UCharacterMovementComponent* M) { M->TickComponent(1.f / 60.f, LEVELTICK_All, nullptr); };
		auto Landed = [Box](UCharacterMovementComponent* M) { return M->IsMovingOnGround() && M->CurrentFloor.HitResult.GetComponent() == Box; };
		Other->bRunPhysicsWithNoController = true;
		Other->SetMovementMode(MOVE_Falling);
		for (int32 I = 0; I < 45; ++I)
		{
			Step(Other);
		}
		TestTrue(TEXT("Second character supported before passage"), Landed(Other));
		Move->bRunPhysicsWithNoController = true;
		First->SetActorLocation(Top + FVector(-24, 0, -55));
		Move->SetMovementMode(MOVE_Falling);
		Move->Velocity.Z = 780.f;
		bool bCleared = false;
		bool bStayed = true;
		for (int32 I = 0; I < 90; ++I)
		{
			Step(Move);
			Step(Other);
			bCleared |= First->GetActorLocation().Z - 24 > Top.Z;
			bStayed &= Landed(Other);
		}
		TestTrue(TEXT("Feet cleared ledge from below"), bCleared);
		TestTrue(TEXT("Descending pawn landed on real box"), Landed(Move));
		TestFalse(TEXT("No crouch: no drop"), Move->TryDrop());
		First->Crouch();
		Step(Move);
		TestTrue(TEXT("Crouched drop accepted"), Move->TryDrop());
		TestFalse(TEXT("Cannot drop again in air"), Move->TryDrop());
		for (int32 I = 0; I < 15; ++I)
		{
			Step(Move);
			Step(Other);
			bStayed &= Landed(Other);
		}
		TestTrue(TEXT("Dropped through top"), First->GetActorLocation().Z < Top.Z);
		TestTrue(TEXT("Other pawn retained same support throughout"), bStayed);
		TestFalse(TEXT("No stale ignore entry"), First->GetCapsuleComponent()->GetMoveIgnoreActors().Contains(Actor));
		First->SetActorLocation(Top + FVector(-24, 0, 80));
		Move->SetMovementMode(MOVE_Falling);
		for (int32 I = 0; I < 45; ++I)
		{
			Step(Move);
		}
		TestTrue(TEXT("Same pawn lands again"), Landed(Move));
		First->Destroy();
		Second->Destroy();
	}
	TestTrue(TEXT("Exercised start_room/platforms_1"), bExercised);
	// The grove has no migrated room package. Exercise its imported bridge separately from the 39 authored surfaces.
	auto* Bridge = World->SpawnActor<ASCGroveBridge>(FVector(0, 0, 5000), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("Grove bridge"), Bridge)) return false;
	const FVector Base = Bridge->GetActorLocation();
	auto* Passenger = World->SpawnActor<ASCExplorationCharacter>(Base + FVector(0, 0, 55), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("Grove passenger"), Passenger)) return false;
	auto* Movement = Passenger->GetCharacterMovement();
	Movement->bRunPhysicsWithNoController = true;
	Movement->SetMovementMode(MOVE_Falling);
	for (int32 I = 0; I < 30; ++I) Movement->TickComponent(1.f/60, LEVELTICK_All, nullptr);
	const double StartX = Passenger->GetActorLocation().X;
	for (int32 I = 1; I <= 360; ++I)
	{
		Bridge->Tick(1.f/60);
		Movement->TickComponent(1.f/60, LEVELTICK_All, nullptr);
		if (I % 90 == 0)
		{
			const double Expected = I == 360 ? 0. : (I == 180 ? 140. : 70.);
			const double RiderX = Passenger->GetActorLocation().X - StartX;
			TestTrue(TEXT("Bridge source path"), FMath::IsNearlyEqual(Bridge->GetActorLocation().X - Base.X, Expected, .01));
			TestTrue(TEXT("Passenger follows movement base"), Passenger->GetMovementBase() == Bridge->Geometry && FMath::IsNearlyEqual(RiderX, Expected, .1));
			AddInfo(FString::Printf(TEXT("Grove bridge frame %d rider dx=%.3f"), I, RiderX));
		}
	}
	Passenger->Destroy();
	Bridge->Destroy();
	TestEqual(TEXT("Exercised real modifier actors"), ModifiersChecked, 2);
	TestEqual(TEXT("Catalog surface count"), Count, 39);
	return true;
}
#endif
