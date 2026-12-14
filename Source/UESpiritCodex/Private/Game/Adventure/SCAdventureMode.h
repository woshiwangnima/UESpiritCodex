#pragma once
#include "World/ExplorationPlayer/SCExplorationPlayer.h"
#include "World/Prologue/SCPrologueRoute.h"
#include "UI/Gameplay/SCGameplayViewModel.h"
#include "Domain/BattleSession/SCBattleSession.h"
#include "Game/Adventure/SCAdventureCoordinator.h"
#include "SCAdventureMode.generated.h"

UCLASS()
class ASCAdventureMode : public ASCExplorationTestMode
{
	GENERATED_BODY()
  public:
	ASCAdventureMode();
#if UE_BUILD_DEBUG
	FString RunLocalGm(const FString& Command);
#endif
	virtual void Tick(float Dt) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

  private:
	void RequestReserve();
	void ToggleGmPanel();
	FString HandleGmPanelCommand(const FString& Command);
	UPROPERTY(Transient) TObjectPtr<class USCGmPanel> GmPanel;
	bool bGmPreviewHud = false;

	void Present();
	UPROPERTY(Transient)
	TObjectPtr<class USCTitleScreen> TitleView;
	UPROPERTY(Transient)
	TObjectPtr<class USCGameplayView> GameplayView;
	void Handle(FSCGameplayCommand Command);
	void SyncAbilities();
	UPROPERTY()
	TObjectPtr<ASCPrologueRoute> Route;
	UPROPERTY()
	TObjectPtr<USCGameplayViewModel> Model;
	SCPrologue::FProgress Progress;
	TOptional<FSCBattleSession> Battle;
	ESCGameplayPage Page = ESCGameplayPage::Title;
	FVector Lookout, RecruitPoint;
	TUniquePtr<FSCAdventureCoordinator> Coordinator;
	bool bNearRecruit = false, bCanContinue = false;
	FString ProfileMessage;
	int64 PreviewWeapon = 0, PreviewLead = 0;
	bool bWon = false;
	float LookoutGraceSeconds = 0.0f;
};
