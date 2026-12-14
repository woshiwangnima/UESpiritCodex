#pragma once

#include "Enums/ExplorationPlayer/SCOrdinaryMove.h"

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "AttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Abilities/GameplayAbility.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerState.h"
#include "World/ExplorationPlayer/SCJumpBuffer.h"
#include "SCExplorationPlayer.generated.h"

UCLASS()
class USCExplorationAttributes : public UAttributeSet
{
	GENERATED_BODY()
  public:
	UPROPERTY(BlueprintReadOnly, Category = "Movement")
	FGameplayAttributeData WalkSpeed{108.f};
	UPROPERTY(BlueprintReadOnly, Category = "Movement")
	FGameplayAttributeData RunSpeed{216.f};
};

UCLASS()
class ASCExplorationPlayerState : public APlayerState, public IAbilitySystemInterface
{
	GENERATED_BODY()
  public:
	ASCExplorationPlayerState();
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override
	{
		return ASC;
	}
	void AttachAvatar(ACharacter* Avatar);
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Exploration")
	void SetMoveUnlocked(ESCOrdinaryMove Move, bool bEnabled);
	UFUNCTION(BlueprintPure, Category = "Exploration")
	bool IsMoveUnlocked(ESCOrdinaryMove Move) const;
	UPROPERTY(VisibleAnywhere, Category = "Exploration")
	TObjectPtr<USCExplorationAttributes> Attributes;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;

  private:
	UPROPERTY()
	TObjectPtr<UAbilitySystemComponent> ASC;
	UPROPERTY(Replicated) uint8 Unlocks = 15;
};

UCLASS()
class USCOrdinaryJump : public UGameplayAbility
{
	GENERATED_BODY()
  public:
	USCOrdinaryJump();
	virtual bool CanActivateAbility(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* Info,
		const FGameplayTagContainer* Source,
		const FGameplayTagContainer* Target,
		FGameplayTagContainer* Relevant) const override;
	virtual void ActivateAbility(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* Info,
		const FGameplayAbilityActivationInfo Activation,
		const FGameplayEventData* Event) override;
};

UCLASS()
class ASCExplorationCharacter : public ACharacter, public IAbilitySystemInterface
{
	GENERATED_BODY()
  public:
	ASCExplorationCharacter(const FObjectInitializer& ObjectInitializer);
	UFUNCTION(Server, Reliable)
	void ServerRequestDrop();
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void OnRep_PlayerState() override;
	virtual void UnPossessed() override;
	virtual void Tick(float DeltaSeconds) override;

  private:
	FSCJumpBuffer JumpBuffer;
	UPROPERTY()
	TObjectPtr<class UStaticMeshComponent> Body;
};

UCLASS()
class ASCExplorationTestMode : public AGameModeBase
{
	GENERATED_BODY()
  public:
	ASCExplorationTestMode();
};
