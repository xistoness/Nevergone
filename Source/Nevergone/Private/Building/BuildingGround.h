// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Building/BuildingTypes.h"

class UBuildingConfig;

// ---------------------------------------------------------------------------
// FBuildingGround
//
// The floor of a plan as points 10 cm apart: where a body fits, what stops the
// eyes, and how far everything is. For BuildingPlanner only.
// ---------------------------------------------------------------------------
class FBuildingGround
{
public:

	static constexpr int32 Step = 10;

	FBuildingGround(const FBox2f& Bounds, double InHalfPassage);

	int32 Num() const { return Crowd.Num(); }
	int32 At(const FVector2f& Point) const;
	FVector2f Where(int32 Index) const;

	// Boxes in the world, that keep a body half a passage away or that much. Undone with -1.
	void Block(const FBox& Box, int32 Times = 1, double Room = -1.0);

	void PutRoom(const FBox2f& Area, int32 Room);

	// The strip of a door, crossed only from its latch when it has one.
	void PutDoor(int32 Door, const FVector2f& Middle, const FVector2f& Along, int32 Latch);

	int32 RoomAt(int32 Index) const { return Rooms[Index]; }
	bool IsFree(int32 Index) const { return Index >= 0 && Crowd[Index] == 0; }

	// The free point nearest to that one, or -1 with none that near.
	int32 FindFree(const FVector2f& Point, double Reach) const;

	// Nothing as tall as a person between the two.
	bool Sees(const FVector2f& From, const FVector2f& To) const;

	struct FFlood
	{
		// Only through points of this room.
		int32 Room = INDEX_NONE;

		// Never into this one.
		int32 ShutRoom = INDEX_NONE;

		// As if it was a wall.
		int32 ShutDoor = INDEX_NONE;

		// So is every door with a latch, from both sides.
		bool bLatchesShut = false;

		// Keeps away from here.
		TArray<FVector2f, TInlineAllocator<8>> Avoid;
		double AvoidRadius = 0.0;
	};

	// Steps from there to every point, -1 where nobody gets.
	TArray<int32> Flood(int32 From, const FFlood& How = FFlood()) const;

	// The same into an array that is kept from one to the next, and not touched in between: for what is
	// asked hundreds of times.
	void Flood(int32 From, const FFlood& How, TArray<int32>& Steps) const;

	// The points of the shortest way between a point and where that flood began.
	TArray<int32> Way(const TArray<int32>& Steps, int32 To) const;

	// The points of that room, touching, that lead into where that flood got: a
	// list for each door and opening.
	TArray<TArray<FVector2f>> WaysInto(int32 Room, const TArray<int32>& Steps) const;

	// The doors on the shortest way between a point and where that flood began.
	TArray<int32> DoorsOnWay(const TArray<int32>& Steps, int32 To) const;

	FIntPoint GetSize() const { return Size; }

private:

	// From a point to the one beside it, by the doors alone.
	bool MayStep(int32 Here, int32 There, const FFlood& How) const;

	struct FDoor
	{
		FVector2f Middle;
		FVector2f Along;
		int32 Latch;
	};

	FIntPoint Origin;
	FIntPoint Size;
	double HalfPassage;

	// How many things are too near for a body.
	TArray<uint8> Crowd;
	TArray<uint8> Tall;
	TArray<int16> Rooms;
	TArray<int16> DoorAt;
	TArray<FDoor> Doors;

	// Where the last flood got, and the array it was written in.
	mutable TArray<int32> Queue;
	mutable const int32* Kept = nullptr;
};
