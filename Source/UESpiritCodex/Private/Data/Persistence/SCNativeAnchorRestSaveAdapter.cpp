#include "SCNativeAnchorRestSaveAdapter.h"

FSCNativeAnchorRestSaveAdapter::FSCNativeAnchorRestSaveAdapter(TSharedRef<FSCWorldPersistence> InPersistence)
	: Persistence(MoveTemp(InPersistence))
{
}

FSCAnchorRestSaveResult FSCNativeAnchorRestSaveAdapter::CommitAnchorRestCandidate(
	const FSCAnchorRestCandidate& Candidate)
{
	TOptional<FSCPersistentSnapshot> Snapshot = Persistence->CreateCandidate();
	if (!Snapshot.IsSet())
	{
		return FSCAnchorRestSaveResult::Failure(TEXT("No active native save slot"));
	}
	if (Candidate.SchemaVersion != FSCAnchorRestCandidate::CurrentSchemaVersion || !Candidate.CommitId.IsValid() ||
		!SCPersistence::IsValidStableId(Candidate.AnchorId) ||
		!SCPersistence::IsValidStableId(Candidate.AnchorRoomId) || Candidate.MinutesAdvanced <= 0 ||
		!FMath::IsFinite(Candidate.RealSecondsPerGameMinute) || Candidate.RealSecondsPerGameMinute <= 0.0)
	{
		return FSCAnchorRestSaveResult::Failure(
			TEXT("Anchor rest candidate has an unsupported version or invalid identity/time"));
	}

	int64 ExpectedMinutes = 0;
	if (!SCPersistence::TryAddInt64(Candidate.PreviousTotalMinutes, Candidate.MinutesAdvanced, ExpectedMinutes) ||
		ExpectedMinutes != Candidate.WorldClock.GetTotalMinutes() ||
		Snapshot->World.TotalMinutes != Candidate.PreviousTotalMinutes)
	{
		return FSCAnchorRestSaveResult::Failure(
			TEXT("Anchor rest candidate is stale or its clock delta is inconsistent"));
	}
	const int32 ExpectedTargetMinute = Candidate.Target == ESCAnchorRestTarget::Dawn   ? 300
									   : Candidate.Target == ESCAnchorRestTarget::Dusk ? 1020
																					   : -1;
	if (Candidate.TargetMinuteOfDay != ExpectedTargetMinute)
	{
		return FSCAnchorRestSaveResult::Failure(TEXT("Anchor rest target is inconsistent"));
	}
	int64 ExpectedDelta = ExpectedTargetMinute - Candidate.PreviousTotalMinutes % SCPersistence::MinutesPerDay;
	if (ExpectedDelta <= 0)
	{
		ExpectedDelta += SCPersistence::MinutesPerDay;
	}
	if (ExpectedDelta != Candidate.MinutesAdvanced)
	{
		return FSCAnchorRestSaveResult::Failure(
			TEXT("Anchor rest delta does not match the 05:00/17:00 next-target rule"));
	}

	Snapshot->World.TotalMinutes = Candidate.WorldClock.GetTotalMinutes();
	Snapshot->World.ActivatedAnchorIds.Add(Candidate.AnchorId);
	Snapshot->World.MonsterCooldowns.Reset();
	Snapshot->World.MonsterCooldowns.Reserve(Candidate.MonsterCooldowns.GetEntries().Num());
	for (const FSCAnchorRestMonsterCooldown& Cooldown : Candidate.MonsterCooldowns.GetEntries())
	{
		if (!SCPersistence::IsValidStableId(Cooldown.RoomId) || !SCPersistence::IsValidStableId(Cooldown.MonsterId) ||
			Cooldown.RemainingTicks <= 0)
		{
			return FSCAnchorRestSaveResult::Failure(TEXT("Anchor rest candidate contains an invalid monster cooldown"));
		}
		Snapshot->World.MonsterCooldowns.Add(
			{Cooldown.RoomId,
			 Cooldown.MonsterId,
			 static_cast<double>(Cooldown.RemainingTicks) / FSCMonsterCooldownSet::SimulationTicksPerSecond});
	}

	const FSCPersistenceResult Result =
		Persistence->CommitCandidateWithId(Snapshot.GetValue(), TEXT("Anchor rest"), Candidate.CommitId);
	return Result.bIsSuccess ? FSCAnchorRestSaveResult::Success() : FSCAnchorRestSaveResult::Failure(Result.Message);
}
