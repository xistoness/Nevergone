// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "NavAreas/NavArea.h"
#include "NavFilters/NavigationQueryFilter.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "NightNav.generated.h"

class ACharacter;
class ARecastNavMesh;

// Ground under a standing barrier.
UCLASS()
class NEVERGONE_API UNightNavArea_Barrier : public UNavArea
{
	GENERATED_BODY()

public:

	UNightNavArea_Barrier();
};

// A steel door of the shelter: people pass, the horde does not.
UCLASS()
class NEVERGONE_API UNightNavArea_Door : public UNavArea
{
	GENERATED_BODY()

public:

	UNightNavArea_Door();
};

UCLASS()
class NEVERGONE_API UNightNavFilter_Zombie : public UNavigationQueryFilter
{
	GENERATED_BODY()

public:

	UNightNavFilter_Zombie();
};

UCLASS()
class NEVERGONE_API UNightNavFilter_Survivor : public UNavigationQueryFilter
{
	GENERATED_BODY()

public:

	UNightNavFilter_Survivor();
};

// Where the night has a navmesh. A box and not a brush, because brushes cannot
// be built from the command line. The shelter spawns it when the level starts,
// together with a navmesh that is built and kept up to date while it runs; the
// excursion's navmeshes stay as they are.
UCLASS(NotPlaceable)
class NEVERGONE_API ANightNavBounds : public ANavMeshBoundsVolume
{
	GENERATED_BODY()

public:

	ANightNavBounds(const FObjectInitializer& ObjectInitializer);

	static ANightNavBounds* Spawn(UWorld& World, const FVector& Extent, const FVector2D& Cell = FVector2D::ZeroVector, const FVector& Centre = FVector::ZeroVector);

	// From now on nothing is built again: only what is walked at what cost
	// changes, by area.
	static void Lock(ARecastNavMesh& Mesh);

	// From now on nothing at all is built, not even areas. For a level with doors:
	// they turn their own links and polygons on and off (UDoorLeafNavComponent),
	// and a tile built again after that would forget it.
	static void Freeze(ARecastNavMesh& Mesh);

private:

	UPROPERTY() TObjectPtr<class UBoxComponent> Bounds;
};

// ---------------------------------------------------------------------------
// FNightMover
//
// Walks a character along the navmesh by plain movement input, with no AI
// controller: light enough for a horde, and the same for allies and the bot.
// ---------------------------------------------------------------------------
struct NEVERGONE_API FNightMover
{
	// Asks for the way to Goal again only when it moved or the path is old.
	// False when there is no complete path.
	bool UpdatePath(const ACharacter& Body, const FVector& Goal, TSubclassOf<UNavigationQueryFilter> Filter);

	// Direction to walk now, zero when there. Advances along the path.
	FVector Steer(const ACharacter& Body);

	void Reset();

	bool HasPath() const { return Points.IsValidIndex(Next); }

	// The way still to go along the path, and false when there is none.
	bool GetLeft(const ACharacter& Body, float& OutLeft) const;

	// How much longer the way got since the last call because the goal moved.
	float TakeShift();

	// Whether a complete path exists, without keeping it.
	static bool CanReach(const ACharacter& Body, const FVector& Goal, TSubclassOf<UNavigationQueryFilter> Filter,
		float* OutLength = nullptr);

private:

	TArray<FVector> Points;

	int32 Next = 0;

	FVector PathGoal = FVector::ZeroVector;

	float PathTime = -1000.0f;

	bool bComplete = false;

	float Shift = 0.0f;
};
