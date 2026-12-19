// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"

class AActor;
class APawn;

// ---------------------------------------------------------------------------
// NevergoneNav
//
// Questions about where a pawn can walk, asked with the pawn's own agent.
// A path that only gets part of the way counts as no path, unless the
// question says it does not (GetPathPoints).
// ---------------------------------------------------------------------------
namespace NevergoneNav
{
	// Length of Walker's path to Goal, unset when there is none.
	NEVERGONE_API TOptional<float> GetPathLength(const APawn* Walker, const FVector& Goal);

	// The points of Walker's path to Goal, on the navmesh, empty when there
	// is none. With bAllowPartial, a path that only gets part of the way
	// counts, and the points are the ones it gets to.
	NEVERGONE_API TArray<FVector> GetPathPoints(const APawn* Walker, const FVector& Goal, bool bAllowPartial);

	// The navmesh point nearest to Point within Extent.
	NEVERGONE_API bool ProjectToNavMesh(const APawn* Walker, const FVector& Point, const FVector& Extent, FVector& OutPoint);

	// The spot beside Target (a solid object whose body fills Bounds) with
	// the shortest path for Walker. Only spots with a clear line to the
	// object count, so a wall it leans on never puts the walker on the other
	// side. False when there is none.
	NEVERGONE_API bool FindUsePointBeside(const APawn* Walker, const AActor* Target, const FBoxSphereBounds& Bounds, FVector& OutPoint);
}
