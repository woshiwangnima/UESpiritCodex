#pragma once
#include "Game/Adventure/SCAdventureMode.h"
#include "GameFramework/PlayerController.h"
#include "Services/Coop/SCCoopService.h"
#include "Domain/BattleSession/SCBattleSession.h"
#include "Game/Adventure/SCAdventureCoordinator.h"
#include "SCNetworkAdventure.generated.h"

UCLASS()
class ASCNetworkController : public APlayerController
{
	GENERATED_BODY()
  public:
	UFUNCTION(Exec)
	void CoopParty(bool Create);
	UFUNCTION(Server, Reliable)
	void ServerParty(bool Create);
	UFUNCTION(Exec)
	void CoopRequest();
	UFUNCTION(Exec)
	void CoopConfirm();
	UFUNCTION(Exec)
	void CoopControl(FString Unit);

  private:
	friend class ASCNetworkAdventure;
	UFUNCTION(Server, Reliable)
	void ServerRequest();
	UFUNCTION(Server, Reliable)
	void ServerConfirm(const FString& Request);
	UFUNCTION(Server, Reliable)
	void ServerControl(const FString& Encounter, const FString& Unit, const FString& Command);
	UFUNCTION(Client, Reliable)
	void ClientView(
		int32 WorldCount,
		const FString& Leader,
		const TArray<FString>& Roster,
		const FString& Self,
		const FString& Request,
		const FString& Encounter,
		const FString& Current);
	FString Pending, Active;
	int32 SmokeStage = 0;
};

UCLASS()
class ASCNetworkAdventure : public ASCAdventureMode
{
	GENERATED_BODY()
  public:
	ASCNetworkAdventure();
	virtual void PostLogin(APlayerController* PC) override;
	virtual void Logout(AController* PC) override;
	virtual void Tick(float Delta) override;

  private:
	friend class ASCNetworkController;
	void Publish();
	void Control(ASCNetworkController* PC, const FString& Encounter, const FString& Unit, const FString& Command);
	FSCCoopService Service{TEXT("adventure"), TEXT("host")};
	TUniquePtr<FSCAdventureCoordinator> HostSlot;
	TArray<FSCCombatUnit> Units;
	FSCActionValueTimeline Timeline;
	FRandomStream CombatRolls{71};
	FString CurrentUnit;
	void AdvanceBattle(const FString& Encounter);
	void Hit(FSCCombatUnit& Actor, FSCCombatUnit& Target);
	TMap<ASCNetworkController*, FString> Members;
};
