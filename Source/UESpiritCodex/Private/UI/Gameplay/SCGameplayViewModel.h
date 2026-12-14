#pragma once
#include "UI/Widgets/SCActionQueue.h"

#include "Enums/Gameplay/SCGameplayViewModelEnums.h"

#include "CoreMinimal.h"
#include "MVVMViewModelBase.h"
#include "UI/Widgets/SCBattleVitals.h"
#include "SCGameplayViewModel.generated.h"

struct FSCGameplayCommand
{
	ESCGameplayIntent Intent;
	FName Id = NAME_None;
	FName Target = NAME_None;
};

// Label and Detail are localized projections; Id is never used as display text.
struct FSCGameplayRow
{
	FName Id;
	FText Label;
	FText Detail;
	bool bEnabled = true;
};
struct FSCGameplaySkill
{
	FSCGameplayRow Action;
	bool bRequiresTarget = true;
	TArray<FSCGameplayRow> Targets;
};
struct FSCCharacterProgressionState;

struct FSCExplorationMember
{
	FName CharacterId;
	int64 InstanceId = 0;
	bool bActive = false;
	TOptional<int32> Level;
	TOptional<float> HP, MaxHP, Gauge, MaxGauge;
	void ProjectProgression(const FSCCharacterProgressionState& Character);
};

struct FSCExplorationDisplay
{
	TSet<FName> UnlockedFeatures;
	TArray<FSCExplorationMember> Members;
	FName SelectedReserveSkill;
	bool bReserveReady = false;
	float Health = 0, ReservePoints = 0;
	int32 MaxHealth = 0, MaxReservePoints = 0;
};

struct FSCGameplaySnapshot
{
	TOptional<FSCBattleVitals> AllyVitals;
	TArray<FSCActionCardData> ActionOrder;
	int32 ActionSequence = 0;
	ESCGameplayPage Page = ESCGameplayPage::Title;
	FText Heading, Status, Interaction;
	bool bCanContinue = false;
	bool bCanOpenParty = false;
	bool bCanOpenInventory = false;
	bool bWalkTutorial = false;
	FSCExplorationDisplay Exploration;
	TArray<FSCGameplayRow> Party, Inventory;
	TArray<FSCGameplaySkill> Skills;
};
struct FSCGameplayControl
{
	FSCGameplayCommand Command;
	FText Label;
	bool bEnabled;
};
DECLARE_DELEGATE_OneParam(FSCGameplayRequested, FSCGameplayCommand);
DECLARE_MULTICAST_DELEGATE(FSCGameplayDisplayChanged);

UCLASS()
class USCGameplayViewModel : public UMVVMViewModelBase
{
	GENERATED_BODY()
  public:
	void Present(FSCGameplaySnapshot InSnapshot);
	const FSCGameplaySnapshot& GetSnapshot() const
	{
		return Snapshot;
	}
	uint64 GetRevision() const
	{
		return Revision;
	}
	TArray<FSCGameplayControl> GetControls() const;
	bool Activate(uint64 DisplayRevision, FSCGameplayCommand Command);
	FSCGameplayRequested OnRequested;
	FSCGameplayDisplayChanged OnChanged;

  private:
	FSCGameplaySnapshot Snapshot;
	FName AimedSkill;
	uint64 Revision = 0;
};
