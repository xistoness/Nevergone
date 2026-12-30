// Copyright Xyzto Works

#include "Night/NightNav.h"

#include "Components/BoxComponent.h"
#include "GameFramework/Character.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "NavMesh/RecastNavMesh.h"

namespace
{
	// Half of a stuck body's patience: a path older than this is asked again.
	constexpr float PathMaxAge = 1.5f;

	constexpr float GoalMoved = 60.0f;

	constexpr float PointReached = 45.0f;

	FPathFindingResult FindPath(const ACharacter& Body, const FVector& Goal, TSubclassOf<UNavigationQueryFilter> FilterClass)
	{
		UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(Body.GetWorld());

		const ANavigationData* Data = Nav ? Nav->GetDefaultNavDataInstance() : nullptr;

		if (!Data)
		{
			return FPathFindingResult(ENavigationQueryResult::Error);
		}

		const FVector Extent(120.0f, 120.0f, 250.0f);

		FNavLocation From;
		FNavLocation To;

		const FSharedConstNavQueryFilter Filter = UNavigationQueryFilter::GetQueryFilter(*Data, &Body, FilterClass);

		if (!Nav->ProjectPointToNavigation(Body.GetNavAgentLocation(), From, Extent, Data, Filter)
			|| !Nav->ProjectPointToNavigation(Goal, To, Extent, Data, Filter))
		{
			return FPathFindingResult(ENavigationQueryResult::Fail);
		}

		FPathFindingQuery Query(&Body, *Data, From.Location, To.Location, Filter);

		Query.SetAllowPartialPaths(false);

		return Nav->FindPathSync(Query);
	}
}

UNightNavArea_Barrier::UNightNavArea_Barrier()
{
	DrawColor = FColor::Red;
}

UNightNavArea_Door::UNightNavArea_Door()
{
	DrawColor = FColor::Cyan;
}

UNightNavFilter_Zombie::UNightNavFilter_Zombie()
{
	AddExcludedArea(UNightNavArea_Barrier::StaticClass());
	AddExcludedArea(UNightNavArea_Door::StaticClass());
}

UNightNavFilter_Survivor::UNightNavFilter_Survivor()
{
	AddExcludedArea(UNightNavArea_Barrier::StaticClass());
}

bool FNightMover::UpdatePath(const ACharacter& Body, const FVector& Goal, TSubclassOf<UNavigationQueryFilter> Filter)
{
	const float Now = Body.GetWorld()->GetTimeSeconds();

	if (Now - PathTime < PathMaxAge && FVector::DistSquared(Goal, PathGoal) < FMath::Square(GoalMoved))
	{
		return bComplete;
	}

	float Before = 0.0f;

	const bool bMoved = GetLeft(Body, Before) && FVector::DistSquared(Goal, PathGoal) > 1.0f;

	PathTime = Now;
	PathGoal = Goal;
	Points.Reset();
	Next = 0;

	const FPathFindingResult Result = FindPath(Body, Goal, Filter);

	bComplete = Result.IsSuccessful() && Result.Path.IsValid() && !Result.IsPartial();

	if (bComplete)
	{
		for (const FNavPathPoint& Point : Result.Path->GetPathPoints())
		{
			Points.Add(Point.Location);
		}

		// The first point is where the body already is.
		Next = FMath::Min(1, Points.Num() - 1);
	}

	if (float After = 0.0f; bMoved && GetLeft(Body, After))
	{
		Shift += After - Before;
	}

	return bComplete;
}

bool FNightMover::GetLeft(const ACharacter& Body, float& OutLeft) const
{
	if (!bComplete || Points.IsEmpty())
	{
		return false;
	}

	OutLeft = 0.0f;

	FVector From = Body.GetActorLocation();

	for (int32 Index = FMath::Min(Next, Points.Num() - 1); Index < Points.Num(); ++Index)
	{
		OutLeft += FVector::Dist2D(From, Points[Index]);

		From = Points[Index];
	}

	return true;
}

float FNightMover::TakeShift()
{
	const float Taken = Shift;

	Shift = 0.0f;

	return Taken;
}

FVector FNightMover::Steer(const ACharacter& Body)
{
	const FVector Location = Body.GetActorLocation();

	while (Points.IsValidIndex(Next) && FVector::DistSquared2D(Points[Next], Location) < FMath::Square(PointReached))
	{
		++Next;
	}

	return Points.IsValidIndex(Next) ? (Points[Next] - Location).GetSafeNormal2D() : FVector::ZeroVector;
}

void FNightMover::Reset()
{
	Points.Reset();
	Next = 0;
	PathTime = -1000.0f;
	bComplete = false;
	Shift = 0.0f;
}

bool FNightMover::CanReach(const ACharacter& Body, const FVector& Goal, TSubclassOf<UNavigationQueryFilter> Filter, float* OutLength)
{
	const FPathFindingResult Result = FindPath(Body, Goal, Filter);

	const bool bReached = Result.IsSuccessful() && Result.Path.IsValid() && !Result.IsPartial();

	if (bReached && OutLength)
	{
		*OutLength = Result.Path->GetLength();
	}

	return bReached;
}

// ---------------------------------------------------------------------------
// ANightNavBounds
// ---------------------------------------------------------------------------

ANightNavBounds::ANightNavBounds(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	Bounds = CreateDefaultSubobject<UBoxComponent>(TEXT("Bounds"));
	Bounds->SetupAttachment(RootComponent);
	Bounds->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Bounds->SetCanEverAffectNavigation(false);
}

namespace
{
	// The system only takes a navmesh of the engine's own class, so the one value
	// that has to be different, protected and meant for the editor, is written by name.
	void SetGeneration(ARecastNavMesh& Mesh, ERuntimeGenerationType Type)
	{
		const FProperty* Generation = ANavigationData::StaticClass()->FindPropertyByName(TEXT("RuntimeGeneration"));

		if (ensure(Generation))
		{
			*Generation->ContainerPtrToValuePtr<ERuntimeGenerationType>(&Mesh) = Type;
		}
	}
}

void ANightNavBounds::Lock(ARecastNavMesh& Mesh)
{
	SetGeneration(Mesh, ERuntimeGenerationType::DynamicModifiersOnly);
}

void ANightNavBounds::Freeze(ARecastNavMesh& Mesh)
{
	SetGeneration(Mesh, ERuntimeGenerationType::Static);

	// The generator there already is would go on building areas: with this mode,
	// it is taken away and none is made.
	Mesh.ConditionalConstructGenerator();
}

ANightNavBounds* ANightNavBounds::Spawn(UWorld& World, const FVector& Extent, const FVector2D& Cell, const FVector& Centre)
{
	UNavigationSystemV1* System = FNavigationSystem::GetCurrent<UNavigationSystemV1>(&World);

	if (!System)
	{
		return nullptr;
	}

	ARecastNavMesh* Mesh = World.SpawnActorDeferred<ARecastNavMesh>(ARecastNavMesh::StaticClass(), FTransform::Identity);

	SetGeneration(*Mesh, ERuntimeGenerationType::Dynamic);

	Mesh->SetConfig(System->GetDefaultSupportedAgentConfig());

	if (Cell.X > 0.0 && Cell.Y > 0.0)
	{
		for (int32 Index = 0; Index < static_cast<int32>(ENavigationDataResolution::MAX); ++Index)
		{
			const ENavigationDataResolution Resolution = static_cast<ENavigationDataResolution>(Index);

			Mesh->SetCellSize(Resolution, static_cast<float>(Cell.X));
			Mesh->SetCellHeight(Resolution, static_cast<float>(Cell.Y));
		}
	}

	Mesh->FinishSpawning(FTransform::Identity);

	ANightNavBounds* Volume = World.SpawnActorDeferred<ANightNavBounds>(StaticClass(), FTransform(Centre));

	Volume->Bounds->SetBoxExtent(Extent);

	Volume->FinishSpawning(FTransform(Centre));

	// The system looked for something to build when the world was made, before
	// any of this existed. A new one finds it, and the level's geometry too.
	FNavigationSystem::AddNavigationSystemToWorld(World, FNavigationSystemRunMode::GameMode, nullptr, true, true);

	return Volume;
}
