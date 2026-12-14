#include "World/ExplorationPlayer/SCExplorationPlayer.h"

#include "World/Platforms/SCPlatformMovement.h"
#include "World/Backdrop/SCBackdropCamera.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

ASCExplorationPlayerState::ASCExplorationPlayerState()
{
	ASC = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("ExplorationASC"));
	ASC->SetIsReplicated(true);
	ASC->SetReplicationMode(EGameplayEffectReplicationMode::Mixed);
	Attributes = CreateDefaultSubobject<USCExplorationAttributes>(TEXT("MovementAttributes"));
}

void ASCExplorationPlayerState::AttachAvatar(ACharacter* Avatar)
{
	ASC->InitAbilityActorInfo(this, Avatar);
	if (HasAuthority() && !ASC->FindAbilitySpecFromClass(USCOrdinaryJump::StaticClass()))
	{
		ASC->GiveAbility(FGameplayAbilitySpec(USCOrdinaryJump::StaticClass(), 1));
	}
}

void ASCExplorationPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ASCExplorationPlayerState, Unlocks);
}

bool ASCExplorationPlayerState::IsMoveUnlocked(ESCOrdinaryMove Move) const
{
	const uint8 Index = static_cast<uint8>(Move);
	return Index < 4 && (Unlocks & (1u << Index)) != 0;
}

void ASCExplorationPlayerState::SetMoveUnlocked(ESCOrdinaryMove Move, bool bEnabled)
{
	const uint8 Index = static_cast<uint8>(Move);
	if (HasAuthority() && Index < 4)
	{
		const uint8 Bit = 1u << Index;
		Unlocks = bEnabled ? Unlocks | Bit : Unlocks & ~Bit;
	}
}

USCOrdinaryJump::USCOrdinaryJump()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;
}

bool USCOrdinaryJump::CanActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* Info,
	const FGameplayTagContainer* Source,
	const FGameplayTagContainer* Target,
	FGameplayTagContainer* Relevant) const
{
	const auto* State = Info ? Cast<ASCExplorationPlayerState>(Info->OwnerActor.Get()) : nullptr;
	const auto* Pawn = Info ? Cast<ACharacter>(Info->AvatarActor.Get()) : nullptr;
	return State && State->IsMoveUnlocked(ESCOrdinaryMove::Jump) && Pawn && Pawn->CanJump() &&
		   Super::CanActivateAbility(Handle, Info, Source, Target, Relevant);
}

void USCOrdinaryJump::ActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* Info,
	const FGameplayAbilityActivationInfo Activation,
	const FGameplayEventData* Event)
{
	const bool bCommitted = CommitAbility(Handle, Info, Activation);
	if (bCommitted)
	{
		CastChecked<ACharacter>(Info->AvatarActor.Get())->Jump();
	}
	EndAbility(Handle, Info, Activation, true, !bCommitted);
}

ASCExplorationCharacter::ASCExplorationCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<USCPlatformMovement>(CharacterMovementComponentName))
{
	PrimaryActorTick.bCanEverTick = true;
	bUseControllerRotationYaw = false;
	GetCapsuleComponent()->InitCapsuleSize(16.f, 24.f);
	auto* Movement = GetCharacterMovement();
	Movement->SetPlaneConstraintNormal(FVector::RightVector);
	Movement->SetPlaneConstraintEnabled(true);
	Movement->GetNavAgentPropertiesRef().bCanCrouch = true;
	Movement->SetCrouchedHalfHeight(16.f);
	Movement->MaxStepHeight = 6.f;
	Movement->GravityScale = 2200.f / 980.f;
	Movement->JumpZVelocity = 780.f;
	Movement->MaxWalkSpeed = 108.f;
	Movement->MaxWalkSpeedCrouched = 48.6f;
	Movement->MaxAcceleration = 840.f;
	Movement->BrakingDecelerationWalking = 1600.f;
	Movement->GroundFriction = 0.f;
	Movement->AirControl = 1.f;
	Movement->AirControlBoostMultiplier = 1.f;
	Movement->BrakingDecelerationFalling = 0.f;

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GreyboxBody"));
	Body->SetupAttachment(GetCapsuleComponent());
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetRelativeScale3D(FVector(.32f, .22f, .48f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> BodyAsset(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	Body->SetStaticMesh(BodyAsset.Object);
	auto* Camera = CreateDefaultSubobject<USCBackdropCamera>(TEXT("SideCamera"));
	Camera->SetupAttachment(GetCapsuleComponent());
	Camera->SetRelativeLocation(FVector(0.f, 650.f, 42.f));
	Camera->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	Camera->ProjectionMode = ECameraProjectionMode::Orthographic;
	Camera->OrthoWidth = 960.f;
}

UAbilitySystemComponent* ASCExplorationCharacter::GetAbilitySystemComponent() const
{
	const auto* State = GetPlayerState<ASCExplorationPlayerState>();
	return State ? State->GetAbilitySystemComponent() : nullptr;
}

void ASCExplorationCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	if (auto* State = GetPlayerState<ASCExplorationPlayerState>())
	{
		State->AttachAvatar(this);
	}
}

void ASCExplorationCharacter::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();
	if (auto* State = GetPlayerState<ASCExplorationPlayerState>())
	{
		State->AttachAvatar(this);
	}
}

void ASCExplorationCharacter::UnPossessed()
{
	if (auto* ASC = GetAbilitySystemComponent(); ASC && ASC->GetAvatarActor() == this)
	{
		ASC->ClearActorInfo();
	}
	JumpBuffer.Remaining = 0.f;
	Super::UnPossessed();
}

void ASCExplorationCharacter::ServerRequestDrop_Implementation()
{
	const auto* State = GetPlayerState<ASCExplorationPlayerState>();
	if (State && State->IsMoveUnlocked(ESCOrdinaryMove::Jump) && State->IsMoveUnlocked(ESCOrdinaryMove::Crouch))
	{
		CastChecked<USCPlatformMovement>(GetCharacterMovement())->TryDrop();
	}
}

void ASCExplorationCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Body->SetRelativeScale3D(FVector(.32f, .22f, bIsCrouched ? .32f : .48f));
	auto* PC = Cast<APlayerController>(Controller);
	auto* State = GetPlayerState<ASCExplorationPlayerState>();
	if (!PC || !PC->IsLocalController() || !State)
	{
		return;
	}

	const auto Held = [PC](FKey A, FKey B) { return PC->IsInputKeyDown(A) || PC->IsInputKeyDown(B); };
	const float Stick = PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
	const float Axis = FMath::Clamp(
		float(Held(EKeys::D, EKeys::Right)) - float(Held(EKeys::A, EKeys::Left)) +
			(FMath::Abs(Stick) > .15f ? Stick : 0.f),
		-1.f,
		1.f);
	auto* Movement = GetCharacterMovement();
	const bool bGround = Movement->IsMovingOnGround();
	const bool bCrouch = State->IsMoveUnlocked(ESCOrdinaryMove::Crouch) &&
						 Held(EKeys::LeftControl, EKeys::Gamepad_FaceButton_Right) && bGround;
	if (bCrouch)
	{
		Crouch();
	}
	else
	{
		UnCrouch();
	}
	const bool bRun = State->IsMoveUnlocked(ESCOrdinaryMove::Run) &&
					  Held(EKeys::LeftShift, EKeys::Gamepad_LeftShoulder) && bGround && !bCrouch;
	const float Walk = State->Attributes->WalkSpeed.GetCurrentValue();
	Movement->MaxWalkSpeed = bRun ? State->Attributes->RunSpeed.GetCurrentValue() : Walk;
	Movement->MaxWalkSpeedCrouched = Walk * .45f;
	Movement->MaxAcceleration = !bGround ? 700.f : Axis * GetVelocity().X < 0.f ? 1450.f : 840.f;
	if (State->IsMoveUnlocked(ESCOrdinaryMove::Walk))
	{
		AddMovementInput(FVector::ForwardVector, Axis);
	}
	const bool bPressed =
		PC->WasInputKeyJustPressed(EKeys::SpaceBar) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom);
	if (bPressed && bCrouch && State->IsMoveUnlocked(ESCOrdinaryMove::Jump) &&
		CastChecked<USCPlatformMovement>(Movement)->CanDrop())
	{
		ServerRequestDrop();
		JumpBuffer.Remaining = 0.f;
		return;
	}
	if (JumpBuffer.Update(
			DeltaSeconds,
			bPressed,
			State->IsMoveUnlocked(ESCOrdinaryMove::Jump) && (bGround || Movement->IsFalling())) &&
		bGround && CanJump())
	{
		if (State->GetAbilitySystemComponent()->TryActivateAbilityByClass(USCOrdinaryJump::StaticClass()))
		{
			JumpBuffer.Remaining = 0.f;
		}
	}
}

ASCExplorationTestMode::ASCExplorationTestMode()
{
	DefaultPawnClass = ASCExplorationCharacter::StaticClass();
	PlayerStateClass = ASCExplorationPlayerState::StaticClass();
}
