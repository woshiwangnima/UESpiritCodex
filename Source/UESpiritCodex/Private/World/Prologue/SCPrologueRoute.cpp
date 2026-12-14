#include "World/Prologue/SCPrologueRoute.h"
#include "Components/BoxComponent.h"
#include "Components/SphereComponent.h"
#include "EngineUtils.h"
#include "World/Platforms/SCPlatform.h"

namespace SCPrologue
{
#include "SCRoomTable.inl"
	const FRoom* FindRoom(FName Id)
	{
		for (const FRoom& R : Rooms)
		{
			if (Id == FName(R.Id))
			{
				return &R;
			}
		}
		return nullptr;
	}
	TConstArrayView<FEntry> Catalog()
	{
		return MakeArrayView(Entries);
	}
	FVector Point(const FRoom& R, double X, double Y)
	{
		return FVector(R.X + X, 0, -(R.Y + Y));
	}
	static bool Is(const TCHAR* A, const TCHAR* B)
	{
		return FCString::Strcmp(A, B) == 0;
	}
	bool FProgress::Tap(bool bInPrologue, bool bHitPlayer, bool bTouch, int64 NowMs)
	{
		if (!bInPrologue || !bHitPlayer || Taps >= 9 || (!bTouch && bLastTouch && NowMs - LastMs < 80))
		{
			return false;
		}
		LastMs = NowMs;
		bLastTouch = bTouch;
		if (++Taps == 9)
		{
			Abilities.Add(TEXT("walk"));
		}
		return true;
	}
	bool FProgress::Reach(const FEntry& E)
	{
		if (!Is(E.Group, TEXT("checkpoints")))
		{
			return false;
		}
		const FName Key(E.Id);
		const bool bChanged = Checkpoint != Key;
		Checkpoint = Key;
		if (*E.Grant && !Abilities.Contains(FName(E.Grant)))
		{
			Abilities.Add(FName(E.Grant));
			return true;
		}
		return bChanged;
	}
	bool FProgress::Collect(const FEntry& E)
	{
		const FName Key(E.Id);
		if (!Is(E.Group,
				TEXT("pickups")) ||
				Collected.Contains(Key) || (*E.Requires && !Collected.Contains(FName(E.Requires))))
		{
			return false;
		}
		if (Is(E.Kind, TEXT("health_cell")))
		{
			HealthCells += int32(E.Amount);
		}
		else if (Is(E.Kind, TEXT("spare_cell")))
		{
			SpareCells += int32(E.Amount);
		}
		else if (FCString::Strncmp(E.Kind, TEXT("coin_"), 5) == 0)
		{
			Credits += int32(E.Amount);
		}
		else
		{
			return false;
		}
		Collected.Add(Key);
		return true;
	}
} // namespace SCPrologue
using namespace SCPrologue;
ASCPrologueRoute::ASCPrologueRoute()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Route")));
}
FVector ASCPrologueRoute::SpawnPoint(FName Id) const
{
	const FRoom* R = FindRoom(Id);
	check(R);
	return GetActorTransform().TransformPosition(Point(*R, R->SpawnX, R->SpawnY));
}
USceneComponent* ASCPrologueRoute::Instance(const FEntry& E) const
{
	return Instances.FindRef(&E).Get();
}
void ASCPrologueRoute::BeginPlay()
{
	Super::BeginPlay();
	for (const FEntry& E : Catalog())
	{
		const bool bTerrain = Is(E.Group, TEXT("platforms"));
		if (bTerrain)
		{
			for (TActorIterator<ASCPlatform> It(GetWorld()); It; ++It)
			{
				if (It->RoomId == FName(E.Room) && It->PlatformId == FName(E.Id))
				{
					Instances.Add(&E, CastChecked<ISCPlatformSurface>(*It)->GetSurfaceBox());
					break;
				}
			}
			if (Instances.Contains(&E))
			{
				continue;
			}
		}
		UPrimitiveComponent* Shape = nullptr;
		if (E.W > 0 && E.H > 0)
		{
			auto* Box = NewObject<UBoxComponent>(this);
			Box->InitBoxExtent(FVector(E.W / 2, 32, E.H / 2));
			Shape = Box;
		}
		else if (E.Radius > 0)
		{
			auto* Sphere = NewObject<USphereComponent>(this);
			Sphere->InitSphereRadius(E.Radius);
			Shape = Sphere;
		}
		USceneComponent* C = Shape ? static_cast<USceneComponent*>(Shape) : NewObject<USceneComponent>(this);
		AddInstanceComponent(C);
		C->SetupAttachment(GetRootComponent());
		C->ComponentTags.Add(FName(E.Room));
		C->ComponentTags.Add(FName(E.Id));
		C->SetRelativeLocation(Point(*FindRoom(FName(E.Room)), E.X + E.W / 2, E.Y + E.H / 2));
		if (Shape)
		{
			Shape->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			Shape->SetCollisionResponseToAllChannels(ECR_Ignore);
			Shape->SetCollisionResponseToChannel(ECC_Pawn, bTerrain ? ECR_Block : ECR_Overlap);
			Shape->SetGenerateOverlapEvents(!bTerrain);
		}
		C->RegisterComponent();
		Instances.Add(&E, C);
	}
}
void ASCPrologueRoute::BeforeMove(FProgress& S, FVector Center, FVector Half, double Vz, double Dt)
{
	GroundBeltSpeed = 0;
	for (const FEntry& E : Catalog())
	{
		USceneComponent* C = Instance(E);
		if (!C)
		{
			continue;
		}
		if (Cast<ASCPlatform>(C->GetOwner()))
		{
			continue;
		}
		const FVector D = Center - C->GetComponentLocation();
		const bool bOver = FMath::Abs(D.X) < E.W / 2 + Half.X && FMath::Abs(D.Y) <= 32 + Half.Y;
		if (Is(E.Group, TEXT("checkpoints")) && bOver && FMath::Abs(D.Z) <= E.H / 2 + Half.Z)
		{
			S.Reach(E);
		}
		if (Is(E.Group, TEXT("pickups")))
		{
			const FVector Outside = (D.GetAbs() - Half).ComponentMax(FVector::ZeroVector);
			if (Outside.SizeSquared() <= E.Radius * E.Radius)
			{
				S.Collect(E);
			}
			const bool bActive =
				!S.Collected.Contains(FName(E.Id)) && (!*E.Requires || S.Collected.Contains(FName(E.Requires)));
			C->SetVisibility(bActive, true);
			CastChecked<UPrimitiveComponent>(C)->SetCollisionEnabled(
				bActive ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
		}
		if (!Is(E.Kind, TEXT("one_way")))
		{
			continue;
		}
		const double Gap = D.Z - Half.Z - E.H / 2;
		const bool bOnTop = bOver && FMath::Abs(Gap) <= 2 && Vz <= 0;
		bool bBlock = Gap >= -2 && Vz <= 0;
		if (E.CollapseDelay > 0 && (bOnTop || CollapseAge.Contains(&E)))
		{
			double& Age = CollapseAge.FindOrAdd(&E);
			Age += Dt;
			if (Age >= E.CollapseDelay)
			{
				bBlock = false;
			}
			if (Age >= E.CollapseDelay + 2 && (FMath::Abs(D.X) > E.W / 2 + 32 || FMath::Abs(D.Z) > E.H / 2 + 32))
			{
				CollapseAge.Remove(&E);
			}
		}
		if (bBlock && bOnTop)
		{
			GroundBeltSpeed = E.BeltSpeed;
		}
		CastChecked<UPrimitiveComponent>(C)->SetCollisionResponseToChannel(ECC_Pawn, bBlock ? ECR_Block : ECR_Ignore);
	}
}
