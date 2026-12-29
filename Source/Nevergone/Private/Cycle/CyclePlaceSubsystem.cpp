// Copyright Xyzto Works

#include "Cycle/CyclePlaceSubsystem.h"

#include "Actors/ContainerActor.h"
#include "Actors/Door.h"
#include "Characters/ExplorationEnemyCharacter.h"
#include "Cycle/CycleConfig.h"
#include "Cycle/CycleExcursionLink.h"
#include "Cycle/CycleSubsystem.h"
#include "Data/ContainerDefinition.h"
#include "Data/ItemDefinition.h"
#include "Data/LootTable.h"
#include "Nevergone.h"

#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "NavigationSystem.h"
#include "NavMesh/RecastNavMesh.h"
#include "TimerManager.h"

namespace
{
	// How far from the way in the building goes, along its corridors.
	constexpr double BuildingReach = 6000.0;

	// The crate: half of its depth, and of its height.
	constexpr double CrateDepth = 34.0;
	constexpr double CrateHeight = 30.0;

	// Free in front of a container, for somebody to stand and others to pass.
	constexpr double FreeInFront = 190.0;

	constexpr double DoorDistance = 220.0;

	// No zombie closer than this to whoever walks in, along the paths.
	constexpr double ZombieDistance = 1300.0;

	struct FSpot
	{
		FVector Where;
		FRotator Facing;
	};

	bool IsClear(const UWorld& World, const FVector& From, const FVector& To, FHitResult* OutHit = nullptr)
	{
		FHitResult Hit;

		const bool bHit = World.LineTraceSingleByObjectType(Hit, From, To, FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllStaticObjects), FCollisionQueryParams(NAME_None, false));

		if (OutHit)
		{
			*OutHit = Hit;
		}

		return !bHit;
	}

	void Shuffle(TArray<FSpot>& Spots, FRandomStream& Random)
	{
		// The engine does not promise the order of its polygons.
		Spots.Sort([](const FSpot& A, const FSpot& B)
		{
			const FIntVector P(A.Where), Q(B.Where);

			return P.X != Q.X ? P.X < Q.X : P.Y != Q.Y ? P.Y < Q.Y : P.Z < Q.Z;
		});

		for (int32 Index = Spots.Num() - 1; Index > 0; --Index)
		{
			Spots.Swap(Index, Random.RandRange(0, Index));
		}
	}

	// Up to Count of them, as far from each other as that many allow.
	TArray<FSpot> Spread(const TArray<FSpot>& Spots, int32 Count, double Distance)
	{
		TArray<FSpot> Chosen;

		for (; Chosen.Num() < Count && Distance > 100.0; Distance *= 0.7)
		{
			for (const FSpot& Each : Spots)
			{
				if (Chosen.Num() < Count && !Chosen.ContainsByPredicate([&](const FSpot& Other) { return FVector::Dist(Other.Where, Each.Where) < Distance; }))
				{
					Chosen.Add(Each);
				}
			}
		}

		return Chosen;
	}
}

bool UCyclePlaceSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UCyclePlaceSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	// The campaign may be out while the level that sent it is still open.
	if (CycleExcursionLink::IsOut(&InWorld) && InWorld.GetOutermost()->GetName().EndsWith(UCycleConfig::Get()->ExcursionLevel.GetAssetName()))
	{
		InWorld.GetTimerManager().SetTimer(Timer, this, &UCyclePlaceSubsystem::Try, 0.05f, true, 0.0f);
	}
}

void UCyclePlaceSubsystem::Try()
{
	UWorld* World = GetWorld();

	const UCycleSubsystem* Cycle = UCycleSubsystem::Get(World);
	const FCycleSurvivor* Who = Cycle ? Cycle->GetState().FindLeaver() : nullptr;
	const FCyclePlace* Place = Who ? CycleRules::FindPlace(Who->Place, Cycle->GetNumbers()) : nullptr;

	const APlayerController* Player = World->GetFirstPlayerController();
	const APawn* Body = Player ? Player->GetPawn() : nullptr;

	UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	const ARecastNavMesh* Paths = Navigation ? Cast<ARecastNavMesh>(Navigation->GetDefaultNavDataInstance()) : nullptr;

	if (!Place)
	{
		World->GetTimerManager().ClearTimer(Timer);

		UE_LOG(LogNevergone, Error, TEXT("[CyclePlaceSubsystem] Somebody is out, but nowhere"));
		return;
	}

	const bool bWaited = ++Tries > 200;

	if ((!Body || !Paths || Navigation->IsNavigationBuildInProgress()) && !bWaited)
	{
		return;
	}

	World->GetTimerManager().ClearTimer(Timer);

	if (!Body || !Paths)
	{
		UE_LOG(LogNevergone, Error, TEXT("[CyclePlaceSubsystem] No paths in %s: nothing to find there"), *GetNameSafe(World));
		return;
	}

	Fill(*Place, *Who, *Paths, Body->GetActorLocation());
}

void UCyclePlaceSubsystem::Fill(const FCyclePlace& Place, const FCycleSurvivor& Who, const ARecastNavMesh& Paths, const FVector& Start)
{
	const int32 Day = UCycleSubsystem::Get(GetWorld())->GetState().Day;

	FRandomStream Random(HashCombineFast(FCrc::StrCrc32(*Place.Id.ToString()), GetTypeHash(Day)));

	TArray<NavNodeRef> Floor;
	Paths.GetPolysWithinPathingDistance(Start, BuildingReach, Floor);

	PutContainers(Place, Who, Paths, Floor, Start, Random);
	PutZombies(Place, Paths, Floor, Start, Random);

	// The navmesh is static and knows nothing of the crates: whoever follows a path
	// along that wall brushes past one, and does not get stuck on it.
	for (TActorIterator<ACharacter> Each(GetWorld()); Each; ++Each)
	{
		for (TActorIterator<AContainerActor> Crate(GetWorld()); Crate && !Each->IsPlayerControlled(); ++Crate)
		{
			Each->GetCapsuleComponent()->IgnoreActorWhenMoving(*Crate, true);
		}
	}

	bReady = true;
}

void UCyclePlaceSubsystem::PutContainers(const FCyclePlace& Place, const FCycleSurvivor& Who, const ARecastNavMesh& Paths, const TArray<uint64>& Floor, const FVector& Start, FRandomStream& Random)
{
	UWorld& World = *GetWorld();
	const UCycleConfig* Config = UCycleConfig::Get();

	TArray<FVector> Doors;

	for (TActorIterator<ADoor> It(&World); It; ++It)
	{
		Doors.Add(It->GetActorLocation());
	}

	// --- Against a wall, wherever the floor ends at one ---

	TArray<FSpot> Spots;

	for (const NavNodeRef Each : Floor)
	{
		TArray<FVector> Corners;
		FVector Centre;

		if (!Paths.GetPolyVerts(Each, Corners) || !Paths.GetPolyCenter(Each, Centre))
		{
			continue;
		}

		for (int32 Index = 0; Index < Corners.Num(); ++Index)
		{
			const FVector& A = Corners[Index];
			const FVector& B = Corners[(Index + 1) % Corners.Num()];

			const FVector Edge = (B - A).GetSafeNormal2D();
			FVector Out(Edge.Y, -Edge.X, 0.0);

			if ((Out | (Centre - A)) > 0.0)
			{
				Out = -Out;
			}

			if (FVector::Dist2D(A, B) < 90.0)
			{
				continue;
			}

			const FVector Middle = (A + B) * 0.5 + FVector(0.0, 0.0, 45.0);

			FHitResult Wall, Left, Right, Ground;

			if (IsClear(World, Middle, Middle + Out * 110.0, &Wall) || FMath::Abs(Wall.ImpactNormal.Z) > 0.1 || (Wall.ImpactNormal | Out) > -0.95
				|| IsClear(World, Middle + Edge * 38.0, Middle + Edge * 38.0 + Out * 110.0, &Left)
				|| IsClear(World, Middle - Edge * 38.0, Middle - Edge * 38.0 + Out * 110.0, &Right)
				|| FMath::Abs(Left.Distance - Right.Distance) > 4.0
				// A wall, and not something low.
				|| IsClear(World, Middle + FVector(0.0, 0.0, 110.0), Middle + FVector(0.0, 0.0, 110.0) + Out * 125.0))
			{
				continue;
			}

			const FVector Where = Wall.ImpactPoint + Wall.ImpactNormal * (CrateDepth + 2.0);

			if (IsClear(World, Where, Where - FVector(0.0, 0.0, 140.0), &Ground) || Ground.ImpactNormal.Z < 0.98
				|| !IsClear(World, Where, Where + Wall.ImpactNormal * FreeInFront)
				|| !IsClear(World, Where, Where + FVector(0.0, 0.0, 120.0))
				|| World.OverlapAnyTestByObjectType(FVector(Where.X, Where.Y, Ground.ImpactPoint.Z + CrateHeight + 6.0), Wall.ImpactNormal.ToOrientationQuat(),
					FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllObjects), FCollisionShape::MakeBox(FVector(CrateDepth - 2.0, 42.0, CrateHeight)))
				|| Doors.ContainsByPredicate([&Where](const FVector& Door) { return FVector::Dist2D(Door, Where) < DoorDistance; })
				|| FVector::Dist2D(Start, Where) < 400.0)
			{
				continue;
			}

			Spots.Add({ FVector(Where.X, Where.Y, Ground.ImpactPoint.Z), Wall.ImpactNormal.Rotation() });
		}
	}

	Shuffle(Spots, Random);

	const TArray<FSpot> Chosen = Spread(Spots, Config->Numbers.Crates.Num(), 1200.0);
	const TArray<FCycleStock> Shares = CycleRules::ShareOut(CycleRules::FindIn(Place, Who.Intelligence, Config->Numbers, Random), MakeArrayView(Config->Numbers.Crates).Left(Chosen.Num()), Random);

	const ULootTable* Extras = Config->Loot.LoadSynchronous();

	for (int32 Index = 0; Index < Chosen.Num(); ++Index)
	{
		const FSpot& Spot = Chosen[Index];
		const FCycleCrate& Crate = Config->Numbers.Crates[Index];

		TArray<FRolledLoot> Contents;

		const auto Put = [&Contents](UItemDefinition* Item, int32 Count)
		{
			if (Item && Count > 0)
			{
				FRolledLoot& Row = Contents.AddDefaulted_GetRef();
				Row.ItemDef = Item;
				Row.Quantity = Count;
			}
		};

		for (const FCycleItem& Item : Shares[Index].Items)
		{
			Put(Config->FindItem(Item.Id), Item.Count);
		}

		for (const FLootEntry& Row : Extras ? Extras->Entries : TArray<FLootEntry>())
		{
			if (Random.FRand() < Row.DropChance * CycleRules::GetFindScale(Who.Intelligence, true, Config->Numbers) * Crate.Rare)
			{
				Put(Row.ItemDef.LoadSynchronous(), Random.RandRange(Row.MinQuantity, Row.MaxQuantity));
			}
		}

		FActorSpawnParameters Parameters;
		Parameters.Name = *FString::Printf(TEXT("CycleContainer_%d"), Index + 1);
		Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

		AContainerActor* Container = World.SpawnActor<AContainerActor>(Spot.Where + FVector(0.0, 0.0, CrateHeight), Spot.Facing, Parameters);

		if (Container)
		{
			Container->Stock(Config->Container.LoadSynchronous(), Config->Mesh(TEXT("Yard_Crate")), Config->Mesh(TEXT("Yard_Crate_Lid")), -CrateHeight, Contents);

			if (Crate.Skill > 0)
			{
				// One strap more for each kind of lock below it: how hard it is,
				// at a glance.
				TSet<int32> Easier;

				for (const FCycleCrate& Each : Config->Numbers.Crates)
				{
					if (Each.Skill > 0 && Each.Skill <= Crate.Skill)
					{
						Easier.Add(Each.Skill);
					}
				}

				Container->Lock(Crate.Skill, Easier.Num(), Config->Mesh(TEXT("LockBar")), Config->Sound(TEXT("CrateLocked")), Config->Sound(TEXT("CrateUnlock")));
			}
		}
	}

	UE_CLOG(Chosen.Num() < Config->Numbers.Crates.Num(), LogNevergone, Warning, TEXT("[CyclePlaceSubsystem] Room for only %d containers in %s"), Chosen.Num(), *GetNameSafe(&World));

	UE_LOG(LogNevergone, Log, TEXT("[CyclePlaceSubsystem] %s: %d containers, among %d walls"), *Place.Id.ToString(), Chosen.Num(), Spots.Num());
}

void UCyclePlaceSubsystem::PutZombies(const FCyclePlace& Place, const ARecastNavMesh& Paths, const TArray<uint64>& Floor, const FVector& Start, FRandomStream& Random)
{
	UWorld& World = *GetWorld();

	const TSet<NavNodeRef> Reachable(Floor);

	// --- The ones placed in the building stay, up to the place's number ---

	TArray<AExplorationEnemyCharacter*> Placed;
	TArray<UClass*> Kinds;

	for (TActorIterator<AExplorationEnemyCharacter> It(&World); It; ++It)
	{
		Placed.Add(*It);
	}

	Placed.Sort([&Start](const AExplorationEnemyCharacter& A, const AExplorationEnemyCharacter& B)
	{
		return FVector::Dist(A.GetActorLocation(), Start) < FVector::Dist(B.GetActorLocation(), Start);
	});

	TArray<FVector> There;

	for (AExplorationEnemyCharacter* Each : Placed)
	{
		const bool bInside = Reachable.Contains(Paths.FindNearestPoly(Each->GetActorLocation(), FVector(120.0, 120.0, 200.0)));

		if (bInside)
		{
			Kinds.AddUnique(Each->GetClass());
		}

		if (bInside && There.Num() < Place.Zombies)
		{
			There.Add(Each->GetActorLocation());
			continue;
		}

		// With whoever drives it.
		if (AController* Mind = Each->GetController())
		{
			Mind->Destroy();
		}

		Each->Destroy();
	}

	const int32 Kept = There.Num();

	if (Kinds.IsEmpty())
	{
		UE_LOG(LogNevergone, Warning, TEXT("[CyclePlaceSubsystem] No zombie in %s to take after"), *GetNameSafe(&World));
		return;
	}

	// --- The others, out of sight of the way in ---

	TArray<NavNodeRef> Near;
	Paths.GetPolysWithinPathingDistance(Start, ZombieDistance, Near);

	const TSet<NavNodeRef> TooNear(Near);

	TArray<FSpot> Spots;

	for (const NavNodeRef Each : Floor)
	{
		FVector Centre;

		if (!TooNear.Contains(Each) && Paths.GetPolyCenter(Each, Centre)
			&& !IsClear(World, Start, Centre + FVector(0.0, 0.0, 90.0))
			&& !There.ContainsByPredicate([&Centre](const FVector& Other) { return FVector::Dist(Other, Centre) < 400.0; }))
		{
			Spots.Add({ Centre, FRotator(0.0, Random.FRandRange(-180.0, 180.0), 0.0) });
		}
	}

	Shuffle(Spots, Random);

	int32 Tried = Kept;

	// Where one does not fit, the next spot.
	TArray<FSpot> Order = Spread(Spots, Place.Zombies - Kept, 900.0);
	Order.Append(Spots);

	for (const FSpot& Spot : Order)
	{
		if (There.Num() >= Place.Zombies)
		{
			break;
		}

		if (There.ContainsByPredicate([&Spot](const FVector& Other) { return FVector::Dist(Other, Spot.Where) < 400.0; }))
		{
			continue;
		}

		UClass* Kind = Kinds[There.Num() % Kinds.Num()];
		const AExplorationEnemyCharacter* Body = Kind->GetDefaultObject<AExplorationEnemyCharacter>();

		FVector Where = Spot.Where + FVector(0.0, 0.0, Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 4.0);

		// Asked first: the engine warns of each one that does not fit.
		if (!World.FindTeleportSpot(Body, Where, Spot.Facing))
		{
			continue;
		}

		FActorSpawnParameters Parameters;
		// Their looks come from the name. Each its own, also after one that did
		// not fit: it is gone, and its name is still taken.
		Parameters.Name = *FString::Printf(TEXT("CycleZombie_%s_%d_%d"), *Place.Id.ToString(), UCycleSubsystem::Get(&World)->GetState().Day, ++Tried);
		Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;

		AExplorationEnemyCharacter* Zombie = World.SpawnActor<AExplorationEnemyCharacter>(Kind, Where, Spot.Facing, Parameters);

		if (Zombie)
		{
			if (!Zombie->GetController())
			{
				Zombie->SpawnDefaultController();
			}

			There.Add(Zombie->GetActorLocation());
		}
	}

	UE_LOG(LogNevergone, Log, TEXT("[CyclePlaceSubsystem] %s: %d zombies, %d of them placed"), *Place.Id.ToString(), There.Num(), Kept);
}
