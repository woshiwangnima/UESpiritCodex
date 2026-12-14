#pragma once
#include "Data/Persistence/SCSaveSlotStore.h"
#include "Domain/ExplorationPlayer/SCExplorationReserve.h"
#include "World/Prologue/SCPrologueRoute.h"

// Owns a single slot head. Gameplay projections change only after publication.
class FSCAdventureCoordinator
{
  public:
	FSCAdventureCoordinator(TSharedRef<FSCSaveSlotStore> InStore, FString InSlot)
		: Store(InStore), Slot(MoveTemp(InSlot))
	{
	}
	bool NewProfile(FVector At);
	bool Continue();
	bool OpenRunChest(FVector At);
	bool SaveProgress(const SCPrologue::FProgress& Progress, FVector At);
	bool Recruit(FVector At);
	bool AwardLookout(FVector At);
	// Positive, slot-local serials identify first acquisitions; zero means absent.
	int64 Instance(const FString& Template) const
	{
		return Balance(TEXT("instance.")+ Template);
	}
#if UE_BUILD_DEBUG
	FString ExecuteGm(const FString& Command, bool bLocalHost);
#endif
	bool PullStandard(FString& Result, int32 Seed);
	bool SelectLead(int64 Serial);
	bool BindWeapon(int64 Weapon, int64 Lead);
	const FSCAdventureSnapshot& State() const
	{
		return Snapshot.Adventure.GetValue();
	}
	int64 Balance(const FString& Id) const
	{
		return Snapshot.Resources.Balances.FindRef(Id);
	}
	SCPrologue::FProgress ProjectProgress() const;
	int32 ReservePoints() const;
	FName ReserveSkill() const;
	bool CastReserve(FName RequestedSkill, FVector Location);
	const SCExplorationReserve::FSession& ReserveState() const
	{
		return Reserve;
	}
	bool AdvanceReserve(float Dt, FVector Center, FVector Target, bool bHostile);
	void CancelCharge()
	{
		Reserve.CancelRadial();
	}

  private:
	SCExplorationReserve::FSession Reserve;
	bool Publish(FSCPersistentSnapshot Candidate);
	TSharedRef<FSCSaveSlotStore> Store;
	FString Slot;
	FSCPersistentSnapshot Snapshot;
	FGuid Head;
};
