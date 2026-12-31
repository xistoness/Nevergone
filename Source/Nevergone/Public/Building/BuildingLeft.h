// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Types/DoorTypes.h"
#include "Types/ItemTypes.h"
#include "BuildingLeft.generated.h"

class UWorld;
struct FBuildingPlan;

// ---------------------------------------------------------------------------
// A building as somebody left it, for whoever goes back: the plan, with its people
// where they are now, and what the plan has no word for. Only what is not as the
// plan has it. The building stands from the plan first, and this is put over it
// before anything begins play.
// ---------------------------------------------------------------------------

USTRUCT()
struct NEVERGONE_API FBuildingLeftDoor
{
	GENERATED_BODY()

	UPROPERTY(SaveGame) FName Name;
	UPROPERTY(SaveGame) EDoorState State = EDoorState::Closed;

	// Degrees from shut (ADoor::GetSwing).
	UPROPERTY(SaveGame) float Swing = 0.0f;
};

USTRUCT()
struct NEVERGONE_API FBuildingLeftContainer
{
	GENERATED_BODY()

	UPROPERTY(SaveGame) FName Name;
	UPROPERTY(SaveGame) bool bLocked = false;
	UPROPERTY(SaveGame) bool bSearched = false;
	UPROPERTY(SaveGame) TArray<FInventoryEntry> Items;
};

// Something that fell over.
USTRUCT()
struct NEVERGONE_API FBuildingLeftProp
{
	GENERATED_BODY()

	UPROPERTY(SaveGame) FName Name;
	UPROPERTY(SaveGame) FTransform Where;
};

// An item on the floor.
USTRUCT()
struct NEVERGONE_API FBuildingLeftItem
{
	GENERATED_BODY()

	UPROPERTY(SaveGame) TSoftObjectPtr<UItemDefinition> Item;
	UPROPERTY(SaveGame) int32 Wear = 0;
	UPROPERTY(SaveGame) FVector At = FVector::ZeroVector;
	UPROPERTY(SaveGame) FRotator Turn = FRotator::ZeroRotator;
};

USTRUCT()
struct NEVERGONE_API FBuildingLeft
{
	GENERATED_BODY()

	// Somebody was there. Without it nothing here means anything.
	UPROPERTY(SaveGame) bool bVisited = false;

	UPROPERTY(SaveGame) TArray<FBuildingLeftDoor> Doors;

	// All of them.
	UPROPERTY(SaveGame) TArray<FBuildingLeftContainer> Containers;

	UPROPERTY(SaveGame) TArray<FBuildingLeftProp> Props;
	UPROPERTY(SaveGame) TArray<FBuildingLeftItem> Items;

	// The devices that are running.
	UPROPERTY(SaveGame) TArray<FName> Running;

	const FBuildingLeftContainer* FindContainer(FName Name) const { return Containers.FindByPredicate([Name](const FBuildingLeftContainer& Each) { return Each.Name == Name; }); }

	// For a save.
	TArray<uint8> Pack() const;
	static FBuildingLeft Unpack(const TArray<uint8>& Packed);

	// The building of that world as it is now. OutPlan is its plan, with every
	// zombie calm and where it is, the ones that got up on their feet, the dead
	// dead, and what fell in fallen. One too near the way in is back where it was:
	// whoever comes in would be caught at once.
	static FBuildingLeft Read(UWorld& World, FBuildingPlan& OutPlan);

	// Over the building of OutPlan, once it stands. The containers are filled by
	// whoever fills them.
	void PutBack(UWorld& World) const;
};
