// Copyright Xyzto Works

#include "EngineTools/NavReach.h"

#include "Types/FollowerOrderTypes.h"

#include "CollisionQueryParams.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "NavigationData.h"
#include "NavigationSystem.h"

namespace NavReachConstants
{
	// Directions tried around an object.
	static constexpr int32 UsePointDirections = 8;

	// Gaps tried between the object and the walker, nearest first: the far
	// ones reach over the furniture the object stands on.
	static constexpr float UsePointGaps[] = { 10.0f, 60.0f, 110.0f };

	// How far a tried spot may be from the navmesh, flat and vertical. The
	// vertical one adds to the object's half height.
	static constexpr float UsePointFlatTolerance = 30.0f;

	static constexpr float UsePointFloorSearch = 150.0f;
}

namespace
{
	ANavigationData* GetNavData(const APawn* Walker, UNavigationSystemV1*& OutNavSys)
	{
		OutNavSys = Walker ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(Walker->GetWorld()) : nullptr;

		return OutNavSys
			? OutNavSys->GetNavDataForProps(Walker->GetNavAgentPropertiesRef(), Walker->GetNavAgentLocation())
			: nullptr;
	}
}

namespace
{
	// Walker's path to Goal, null when there is none. A path that stops
	// short counts only with bAllowPartial.
	FNavPathSharedPtr FindPath(const APawn* Walker, const FVector& Goal, bool bAllowPartial)
	{
		UNavigationSystemV1* NavSys = nullptr;

		const ANavigationData* NavData = GetNavData(Walker, NavSys);

		if (!NavData)
		{
			return nullptr;
		}

		FPathFindingQuery Query(Walker, *NavData, Walker->GetNavAgentLocation(), Goal);
		Query.SetAllowPartialPaths(bAllowPartial);

		const FPathFindingResult Result = NavSys->FindPathSync(Walker->GetNavAgentPropertiesRef(), Query);

		if (!Result.IsSuccessful() || (Result.IsPartial() && !bAllowPartial))
		{
			return nullptr;
		}

		return Result.Path;
	}
}

TOptional<float> NevergoneNav::GetPathLength(const APawn* Walker, const FVector& Goal)
{
	const FNavPathSharedPtr Path = FindPath(Walker, Goal, /*bAllowPartial=*/false);

	if (!Path.IsValid())
	{
		return {};
	}

	return static_cast<float>(Path->GetLength());
}

TArray<FVector> NevergoneNav::GetPathPoints(const APawn* Walker, const FVector& Goal, bool bAllowPartial)
{
	TArray<FVector> Points;

	if (const FNavPathSharedPtr Path = FindPath(Walker, Goal, bAllowPartial))
	{
		for (const FNavPathPoint& Point : Path->GetPathPoints())
		{
			Points.Add(Point.Location);
		}
	}

	return Points;
}

bool NevergoneNav::ProjectToNavMesh(const APawn* Walker, const FVector& Point, const FVector& Extent, FVector& OutPoint)
{
	UNavigationSystemV1* NavSys = nullptr;

	const ANavigationData* NavData = GetNavData(Walker, NavSys);

	FNavLocation Projected;

	if (!NavData || !NavSys->ProjectPointToNavigation(Point, Projected, Extent, NavData))
	{
		return false;
	}

	OutPoint = Projected.Location;

	return true;
}

bool NevergoneNav::FindUsePointBeside(const APawn* Walker, const AActor* Target, const FBoxSphereBounds& Bounds, FVector& OutPoint)
{
	const UWorld* World = Walker ? Walker->GetWorld() : nullptr;

	if (!World || !Target)
	{
		return false;
	}

	const float WalkerRadius = Walker->GetSimpleCollisionRadius();

	const FVector Extent(NavReachConstants::UsePointFlatTolerance, NavReachConstants::UsePointFlatTolerance,
		Bounds.BoxExtent.Z + NavReachConstants::UsePointFloorSearch);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(FollowerUsePoint), false, Walker);
	Params.AddIgnoredActor(Target);

	for (const float Gap : NavReachConstants::UsePointGaps)
	{
		TArray<FVector, TInlineAllocator<NavReachConstants::UsePointDirections>> Spots;
		TArray<TOptional<float>, TInlineAllocator<NavReachConstants::UsePointDirections>> Lengths;

		for (int32 Index = 0; Index < NavReachConstants::UsePointDirections; ++Index)
		{
			const FVector Direction = FRotator(0.0f, Index * 360.0f / NavReachConstants::UsePointDirections, 0.0f).Vector();

			// From the centre to the edge of the box in this direction.
			const double ToEdge = FMath::Min(
				Bounds.BoxExtent.X / FMath::Max(FMath::Abs(Direction.X), UE_KINDA_SMALL_NUMBER),
				Bounds.BoxExtent.Y / FMath::Max(FMath::Abs(Direction.Y), UE_KINDA_SMALL_NUMBER));

			FVector Spot;

			if (!ProjectToNavMesh(Walker, Bounds.Origin + Direction * (ToEdge + WalkerRadius + Gap), Extent, Spot))
			{
				continue;
			}

			// At the height of the object: a low one is seen over nothing,
			// one on a table over the table.
			const FVector LineStart(Spot.X, Spot.Y, Bounds.Origin.Z);

			if (World->LineTraceTestByChannel(LineStart, Bounds.Origin, ECC_Visibility, Params))
			{
				continue;
			}

			Spots.Add(Spot);
			Lengths.Add(GetPathLength(Walker, Spot));
		}

		const int32 Best = FollowerOrderRules::PickShortestPath(Lengths);

		if (Best != INDEX_NONE)
		{
			OutPoint = Spots[Best];

			return true;
		}
	}

	return false;
}
