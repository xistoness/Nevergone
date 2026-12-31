// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "NavAreas/NavArea.h"
#include "NavMesh/RecastNavMesh.h"
#include "NavModifierComponent.h"
#include "DoorLeafNav.generated.h"

class UPathFollowingComponent;

// ---------------------------------------------------------------------------
// UNavArea_DoorLeaf
//
// Where the leaf of a door stands once open. Walked like any other floor: it
// exists so the navmesh is built with these polygons cut out on their own, and
// a door can take them away while its leaf is solid.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API UNavArea_DoorLeaf : public UNavArea
{
	GENERATED_BODY()

public:

	UNavArea_DoorLeaf();
};

// Floor that something may fall on (ABuildingRubble). Its own area, so that no
// door takes it for the place of its leaf, nor gives it back.
UCLASS()
class NEVERGONE_API UNavArea_Collapse : public UNavArea
{
	GENERATED_BODY()

public:

	UNavArea_Collapse();
};

// A box the leaf fills at one of its open poses: centre and rotation in the
// door's space, half size in world units.
USTRUCT()
struct FDoorLeafFootprint
{
	GENERATED_BODY()

	UPROPERTY()
	FVector Center = FVector::ZeroVector;

	UPROPERTY()
	FQuat Rotation = FQuat::Identity;

	UPROPERTY()
	FVector Extent = FVector::ZeroVector;

	bool Equals(const FDoorLeafFootprint& Other) const;
};

// ---------------------------------------------------------------------------
// UDoorLeafNavComponent
//
// Makes paths go round the open leaf of a door, on a static navmesh.
//
// The navmesh is built in the editor with every place the leaf can open to
// marked as UNavArea_DoorLeaf (Build Paths, needed again when a door is placed
// or moved). In game nothing is rebuilt: BlockFootprint changes the area of the
// polygons of one place to null, the way a smart link is turned off, and
// Unblock gives them back. The nav link across the doorway is never touched.
//
// Changing an area does not tell the paths already being walked, so
// BlockFootprint invalidates those that cross the leaf. The engine finds them
// again, and an agent walking a nav link gets out of it first. An agent paused
// at a door would lose its move with an invalid path, so its path waits until
// the door lets it go (RefreshPath).
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API UDoorLeafNavComponent : public UNavModifierComponent
{
	GENERATED_BODY()

public:

	UDoorLeafNavComponent();

	// What the floor is marked as, for one that is not a door. Before it is
	// registered.
	void SetArea(TSubclassOf<UNavArea> Area) { AreaClass = Area; }

	// The places the leaf can open to. Marks the navigation dirty only when
	// one of them changed, so loading a level rebuilds nothing.
	void SetFootprints(const TArray<FDoorLeafFootprint>& NewFootprints);

	// Takes the floor under a place away from every path. Whatever was blocked
	// before is given back first.
	void BlockFootprint(int32 Index);

	void Unblock();

	bool IsBlocking() const { return BlockedPolys.Num() > 0; }

	// Makes an agent find another path when its own goes through floor that was
	// taken away. For one that resumes after a pause. Does nothing otherwise.
	static void RefreshPath(const UPathFollowingComponent* PathFollowing);

protected:

	virtual void CalculateBounds() const override;

private:

	ARecastNavMesh* GetNavMesh() const;

	// Makes the agents whose path crosses the blocked polygons find another.
	// Paused ones are left alone (RefreshPath).
	void InvalidatePathsAcross() const;

	// Saved with the door, to tell on load that nothing changed.
	UPROPERTY()
	TArray<FDoorLeafFootprint> Footprints;

	// The polygons taken away, to give back.
	TArray<FNavPoly> BlockedPolys;
};
