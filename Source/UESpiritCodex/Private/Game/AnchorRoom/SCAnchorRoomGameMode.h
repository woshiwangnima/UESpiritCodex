#pragma once

#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "SCAnchorRoomGameMode.generated.h"

class FSCWorldPersistence;
class USCWorldClockView;
class USCWorldRestSubsystem;
enum class ESCAnchorRestTarget : uint8;

UCLASS(NotBlueprintable)
class ASCAnchorRoomMarker : public AActor
{
	GENERATED_BODY()
  public:
	ASCAnchorRoomMarker();
};

UCLASS(NotBlueprintable)
class ASCAnchorRoomController : public APlayerController
{
	GENERATED_BODY()
  public:
	UFUNCTION(Exec)
	void AnchorProximity();
	UFUNCTION(Exec)
	void AnchorActivate();
	UFUNCTION(Exec)
	void AnchorDawn();
	UFUNCTION(Exec)
	void AnchorDusk();
	UFUNCTION(Exec)
	void AnchorReload();

  protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

  private:
	void OpenSlot(bool bAllowCreate);
	void Rest(ESCAnchorRestTarget Target);
	bool IsNear() const;
	void RefreshClock();
	TSharedPtr<FSCWorldPersistence> Persistence;
	UPROPERTY(Transient)
	TObjectPtr<USCWorldRestSubsystem> Session;
	UPROPERTY(Transient)
	TObjectPtr<ASCAnchorRoomMarker> Anchor;
	UPROPERTY(Transient)
	TObjectPtr<USCWorldClockView> Clock;
};

UCLASS(NotBlueprintable)
class ASCAnchorRoomGameMode : public AGameModeBase
{
	GENERATED_BODY()
  public:
	ASCAnchorRoomGameMode();
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
};
