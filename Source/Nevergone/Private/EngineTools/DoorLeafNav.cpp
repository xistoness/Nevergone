// Copyright Xyzto Works

#include "EngineTools/DoorLeafNav.h"

#include "Nevergone.h"

#include "AIController.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "NavAreas/NavArea_Null.h"
#include "NavigationSystem.h"
#include "NavMesh/NavMeshPath.h"
#include "Navigation/PathFollowingComponent.h"

namespace DoorLeafNavConstants
{
	// Footprints closer than this are the same one.
	static constexpr float SameFootprintTolerance = 0.1f;

	// Room around the leaf for the rounding of the navmesh, in cells.
	static constexpr float SearchMarginCells = 2.0f;

	// How far below and above the leaf its floor is looked for.
	static constexpr float FloorSearch = 50.0f;
}

UNavArea_DoorLeaf::UNavArea_DoorLeaf()
{
	DrawColor = FColor(70, 140, 220);

	// A link ends on the cheapest floor within its snap radius, not on the
	// nearest. At the price of any other floor, a door's link could end on the one
	// its own leaf takes, and nobody would pass once the door was open.
	DefaultCost = 1.01f;
}

UNavArea_Collapse::UNavArea_Collapse()
{
	DrawColor = FColor(200, 120, 60);

	// Like the leaves', so that no link ends on floor that may go.
	DefaultCost = 1.01f;
}

bool FDoorLeafFootprint::Equals(const FDoorLeafFootprint& Other) const
{
	return Center.Equals(Other.Center, DoorLeafNavConstants::SameFootprintTolerance)
		&& Extent.Equals(Other.Extent, DoorLeafNavConstants::SameFootprintTolerance)
		&& Rotation.Equals(Other.Rotation, UE_KINDA_SMALL_NUMBER);
}

UDoorLeafNavComponent::UDoorLeafNavComponent()
{
	AreaClass = UNavArea_DoorLeaf::StaticClass();
}

void UDoorLeafNavComponent::SetFootprints(const TArray<FDoorLeafFootprint>& NewFootprints)
{
	bool bSame = Footprints.Num() == NewFootprints.Num();

	for (int32 Index = 0; bSame && Index < Footprints.Num(); ++Index)
	{
		bSame = Footprints[Index].Equals(NewFootprints[Index]);
	}

	if (bSame)
	{
		return;
	}

	Footprints = NewFootprints;

	bBoundsInitialized = false;

	RefreshNavigationModifiers();
}

void UDoorLeafNavComponent::CalculateBounds() const
{
	Bounds = FBox(ForceInit);

	ComponentBounds.Reset();

	const AActor* Door = GetOwner();

	if (!Door)
	{
		return;
	}

	for (const FDoorLeafFootprint& Footprint : Footprints)
	{
		const FVector Center = Door->GetActorTransform().TransformPosition(Footprint.Center);

		const FQuat Rotation = Door->GetActorQuat() * Footprint.Rotation;

		// The base class keeps each box in the frame of its rotation.
		ComponentBounds.Add(FRotatedBox(FBox::BuildAABB(Rotation.UnrotateVector(Center), Footprint.Extent), Rotation));

		Bounds += FBox::BuildAABB(FVector::ZeroVector, Footprint.Extent).TransformBy(FTransform(Rotation, Center));
	}

	// Empty bounds are not valid for the navigation octree.
	if (!Bounds.IsValid)
	{
		Bounds = FBox::BuildAABB(Door->GetActorLocation(), FVector::OneVector);
	}
}

ARecastNavMesh* UDoorLeafNavComponent::GetNavMesh() const
{
	const UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());

	return NavSys ? Cast<ARecastNavMesh>(NavSys->GetDefaultNavDataInstance()) : nullptr;
}

void UDoorLeafNavComponent::BlockFootprint(int32 Index)
{
	Unblock();

	ARecastNavMesh* NavMesh = GetNavMesh();

	const AActor* Door = GetOwner();

	if (!NavMesh || !Door || !Footprints.IsValidIndex(Index))
	{
		return;
	}

	const FDoorLeafFootprint& Footprint = Footprints[Index];

	const FTransform Leaf(Door->GetActorQuat() * Footprint.Rotation,
		Door->GetActorTransform().TransformPosition(Footprint.Center));

	// The build grows every area by the agent's radius, and rounds it to cells.
	const float Grow = NavMesh->GetConfig().AgentRadius
		+ NavMesh->GetCellSize(ENavigationDataResolution::Default) * DoorLeafNavConstants::SearchMarginCells;

	const FBox Local = FBox::BuildAABB(FVector::ZeroVector,
		Footprint.Extent + FVector(Grow, Grow, DoorLeafNavConstants::FloorSearch));

	TArray<FNavPoly> Found;

	NavMesh->GetPolysInBox(Local.TransformBy(Leaf), Found);

	const int32 LeafArea = NavMesh->GetAreaID(AreaClass);

	for (const FNavPoly& Poly : Found)
	{
		// Only what was built for this leaf: a door nearby has its own.
		if (static_cast<int32>(NavMesh->GetPolyAreaID(Poly.Ref)) == LeafArea
			&& Local.IsInsideOrOn(Leaf.InverseTransformPosition(Poly.Center)))
		{
			BlockedPolys.Add(Poly);
		}
	}

	if (BlockedPolys.IsEmpty())
	{
		// Floor all around and none of it marked: the navmesh is older than the door.
		if (Found.Num() > 0)
		{
			UE_LOG(LogNevergone, Warning,
				TEXT("[DoorLeafNav] %s has no marked floor under its open leaf: AI will walk into it. Run Build Paths and save the level."),
				*GetNameSafe(Door));
		}

		return;
	}

	NavMesh->SetPolyArrayArea(BlockedPolys, UNavArea_Null::StaticClass());

	InvalidatePathsAcross();

	UE_LOG(LogNevergone, Verbose, TEXT("[DoorLeafNav] %s takes %d polygons away from the paths"),
		*GetNameSafe(Door), BlockedPolys.Num());
}

void UDoorLeafNavComponent::Unblock()
{
	if (BlockedPolys.IsEmpty())
	{
		return;
	}

	if (ARecastNavMesh* NavMesh = GetNavMesh())
	{
		NavMesh->SetPolyArrayArea(BlockedPolys, AreaClass);
	}

	BlockedPolys.Reset();
}

void UDoorLeafNavComponent::RefreshPath(const UPathFollowingComponent* PathFollowing)
{
	const FNavPathSharedPtr Path = PathFollowing ? PathFollowing->GetPath() : nullptr;

	const FNavMeshPath* MeshPath = Path.IsValid() ? Path->CastPath<FNavMeshPath>() : nullptr;

	const ARecastNavMesh* NavMesh = MeshPath ? Cast<ARecastNavMesh>(Path->GetNavigationDataUsed()) : nullptr;

	if (!NavMesh || !Path->IsValid())
	{
		return;
	}

	const int32 NullArea = NavMesh->GetAreaID(UNavArea_Null::StaticClass());

	const bool bCrosses = MeshPath->PathCorridor.ContainsByPredicate([NavMesh, NullArea](NavNodeRef Node)
	{
		return static_cast<int32>(NavMesh->GetPolyAreaID(Node)) == NullArea;
	});

	// A link that is off has the null area too, and a new path is right for it as well.
	if (bCrosses)
	{
		UE_LOG(LogNevergone, Verbose, TEXT("[DoorLeafNav] %s finds another way: its path went through the leaf of a door"),
			*GetNameSafe(PathFollowing->GetOwner()));

		Path->Invalidate();
	}
}

void UDoorLeafNavComponent::InvalidatePathsAcross() const
{
	for (TActorIterator<AAIController> It(GetWorld()); It; ++It)
	{
		const UPathFollowingComponent* PathFollowing = It->GetPathFollowingComponent();

		// Resuming a paused move with an invalid path ends it: the door it waits
		// at refreshes it then.
		if (PathFollowing && PathFollowing->GetStatus() != EPathFollowingStatus::Paused)
		{
			RefreshPath(PathFollowing);
		}
	}
}
