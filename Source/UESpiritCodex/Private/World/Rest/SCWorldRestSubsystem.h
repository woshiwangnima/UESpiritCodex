#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "World/Rest/SCAnchorRestService.h"
#include "SCWorldRestSubsystem.generated.h"

// Native session-host integration point. The game instance owns clock/cooldowns across maps; actors and widgets only submit commands.
UCLASS()
class USCWorldRestSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

  public:
	virtual void Deinitialize() override;

	bool ConfigureAnchorRest(TSharedRef<ISCAnchorRestSaveAdapter> SaveAdapter, double RealSecondsPerGameMinute = 1.0);

	// Called only by new-game/load composition after the complete session snapshot has been validated.
	bool InitializeSession(const FSCWorldClock& InitialClock, const FSCMonsterCooldownSet& InitialCooldowns);

	FSCAnchorRestResult RequestAnchorRest(
		const FSCAnchorRestRequest& Request, const FSCAnchorRestInteractionContext& Context);

	const FSCWorldClock& GetWorldClock() const
	{
		return WorldClock;
	}
	const FSCMonsterCooldownSet& GetMonsterCooldowns() const
	{
		return MonsterCooldowns;
	}
	bool IsRestInProgress() const
	{
		return RestService.IsRestInProgress();
	}
	FSCAnchorRestCommitted& OnAnchorRestCommitted()
	{
		return RestService.OnCommitted();
	}

  private:
	FSCWorldClock WorldClock;
	FSCMonsterCooldownSet MonsterCooldowns;
	FSCAnchorRestService RestService;
};
