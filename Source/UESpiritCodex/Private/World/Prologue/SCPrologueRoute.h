#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SCPrologueRoute.generated.h"

class UBoxComponent;
namespace SCPrologue
{
	struct FRoom
	{
		const TCHAR* Id;
		double X, Y, SpawnX, SpawnY;
	};
	struct FEntry
	{
		const TCHAR *Room, *Group, *Id, *Kind, *Requires, *Grant, *Payload;
		double X, Y, W, H, Radius, Amount, CollapseDelay, BeltSpeed;
	};
	const FRoom* FindRoom(FName Id);
	TConstArrayView<FEntry> Catalog();
	FVector Point(const FRoom& Room, double X, double Y);
	// One per new game; session owner may retain this across world rebuilds.
	struct FProgress
	{
		int32 Taps = 0, Credits = 0, HealthCells = 0, SpareCells = 0;
		TSet<FName> Abilities, Collected;
		FName Checkpoint;
		bool Tap(bool bInPrologue, bool bHitPlayer, bool bTouch, int64 NowMs);
		bool Reach(const FEntry& Entry);
		bool Collect(const FEntry& Entry);

	  private:
		bool bLastTouch = false;
		int64 LastMs = 0;
	};
} // namespace SCPrologue

UCLASS()
class ASCPrologueRoute : public AActor
{
	GENERATED_BODY()
  public:
	ASCPrologueRoute();
	// Spawn at identity. Call before the bound player's movement sweep (one local player).
	void BeforeMove(
		SCPrologue::FProgress& State, FVector PlayerCenter, FVector HalfExtent, double VelocityZ, double DeltaSeconds);
	void ApplyRewardState(const SCPrologue::FProgress& State, bool bChestOpen);
	FVector SpawnPoint(FName RoomId) const;
	USceneComponent* Instance(const SCPrologue::FEntry& Entry) const;
	double GroundBeltSpeed = 0;

  protected:
	virtual void BeginPlay() override;

  private:
	TMap<const SCPrologue::FEntry*, TWeakObjectPtr<USceneComponent>> Instances;
	TMap<FName, TWeakObjectPtr<AActor>> RewardVisuals;
	double NextVisualScan = 0;
	TMap<const SCPrologue::FEntry*, double> CollapseAge;
};
