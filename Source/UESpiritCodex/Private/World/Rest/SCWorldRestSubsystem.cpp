#include "World/Rest/SCWorldRestSubsystem.h"

void USCWorldRestSubsystem::Deinitialize()
{
	RestService.ClearSaveAdapter();
	Super::Deinitialize();
}

bool USCWorldRestSubsystem::ConfigureAnchorRest(
	TSharedRef<ISCAnchorRestSaveAdapter> SaveAdapter,
	double RealSecondsPerGameMinute)
{
	return RestService.Configure(SaveAdapter, RealSecondsPerGameMinute);
}

bool USCWorldRestSubsystem::InitializeSession(
	const FSCWorldClock& InitialClock,
	const FSCMonsterCooldownSet& InitialCooldowns)
{
	if (RestService.IsRestInProgress())
	{
		return false;
	}

	WorldClock = InitialClock;
	MonsterCooldowns = InitialCooldowns;
	return true;
}

FSCAnchorRestResult USCWorldRestSubsystem::RequestAnchorRest(
	const FSCAnchorRestRequest& Request,
	const FSCAnchorRestInteractionContext& Context)
{
	return RestService.TryRest(WorldClock, MonsterCooldowns, Request, Context);
}
