// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "BuildingTypes.generated.h"

// To bytes and back: small, and read back also after fields are added.
namespace BuildingBytes
{
	NEVERGONE_API TArray<uint8> Pack(const UScriptStruct& Type, const void* Value);
	NEVERGONE_API void Unpack(const UScriptStruct& Type, void* Value, const TArray<uint8>& Packed);
}

// ---------------------------------------------------------------------------
// The plan of a generated building: everything that stands in it and where, in
// cm, as plain data. BuildingPlanner draws it, a campaign saves it, and
// UBuildingSubsystem puts it in the world. Nothing in it has to be drawn again,
// so a saved plan comes back the same after the planner changes.
// ---------------------------------------------------------------------------

// What is between two rooms, or between a room and the outside.
UENUM(BlueprintType)
enum class EBuildingOpening : uint8
{
	// A wall.
	None,

	// A leaf that opens.
	Door,

	// The frame of a door, without a leaf.
	Doorway,

	// 240 wide, without a door.
	Wide,

	// A hole broken through the wall.
	Broken,

	// Nothing at all between the two.
	Open,

	// A door with planks nailed across: nobody goes through.
	Barred,

	// Seen through, not walked through.
	Window,

	// The way in, which is also a way out.
	Exit,
};

// A mesh of the kit in its place.
USTRUCT()
struct NEVERGONE_API FBuildingPiece
{
	GENERATED_BODY()

	// A key of UBuildingConfig::Pieces.
	UPROPERTY(SaveGame) FName Piece;

	UPROPERTY(SaveGame) FVector3f At = FVector3f::ZeroVector;
	UPROPERTY(SaveGame) FRotator3f Turn = FRotator3f::ZeroRotator;

	// The surface of each slot. None, or no entry, is what the mesh came with.
	UPROPERTY(SaveGame) TArray<FName> Wear;

	// How far its texture is moved, so that two modules in a row do not look
	// the same.
	UPROPERTY(SaveGame) FVector2f Shift = FVector2f::ZeroVector;

	// Stops nobody, whatever its mesh says.
	UPROPERTY(SaveGame) bool bGhost = false;

	bool operator==(const FBuildingPiece&) const = default;
};

USTRUCT()
struct NEVERGONE_API FBuildingRoom
{
	GENERATED_BODY()

	// A key of UBuildingConfig::Kinds.
	UPROPERTY(SaveGame) FName Kind;

	// Its letter in the sketch.
	UPROPERTY(SaveGame) FString Zone;

	UPROPERTY(SaveGame) int32 Floor = 0;

	// The rectangles it is made of.
	UPROPERTY(SaveGame) TArray<FBox2f> Areas;

	// No roof over it.
	UPROPERTY(SaveGame) bool bSky = false;

	// Behind planks: nobody gets in.
	UPROPERTY(SaveGame) bool bShut = false;

	// Left with nothing to find and nobody in it, on purpose.
	UPROPERTY(SaveGame) bool bEmpty = false;

	// Somebody shut themselves in: whoever waits to be found is here.
	UPROPERTY(SaveGame) bool bRefuge = false;

	bool operator==(const FBuildingRoom&) const = default;
};

USTRUCT()
struct NEVERGONE_API FBuildingDoor
{
	GENERATED_BODY()

	// Its name in the world and in the save.
	UPROPERTY(SaveGame) FName Name;

	// A key of UBuildingConfig::Doors, or of Exits.
	UPROPERTY(SaveGame) FName Kind;

	// The middle of the opening, on the floor. The hinge is 60 to the left of
	// whoever looks along Yaw.
	UPROPERTY(SaveGame) FVector3f At = FVector3f::ZeroVector;
	UPROPERTY(SaveGame) float Yaw = 0.0f;

	// The rooms on both sides: behind it, and in front along Yaw. -1 is the
	// outside.
	UPROPERTY(SaveGame) int32 Back = INDEX_NONE;
	UPROPERTY(SaveGame) int32 Front = INDEX_NONE;

	UPROPERTY(SaveGame) bool bExit = false;

	// Bolted from this side: 1 in front, -1 behind, 0 not at all.
	UPROPERTY(SaveGame) int32 Latch = 0;

	// Opens with the key that lies somewhere else: the mark of an Item, RoomKey.
	UPROPERTY(SaveGame) bool bLocked = false;

	bool operator==(const FBuildingDoor&) const = default;
};

USTRUCT()
struct NEVERGONE_API FBuildingContainer
{
	GENERATED_BODY()

	UPROPERTY(SaveGame) FName Name;

	// A key of UBuildingConfig::Looks.
	UPROPERTY(SaveGame) FName Look;

	// Where its body stands.
	UPROPERTY(SaveGame) FVector3f At = FVector3f::ZeroVector;
	UPROPERTY(SaveGame) FRotator3f Turn = FRotator3f::ZeroRotator;

	// Where somebody stands to open it.
	UPROPERTY(SaveGame) FVector3f Stand = FVector3f::ZeroVector;

	UPROPERTY(SaveGame) int32 Room = INDEX_NONE;

	// What the building is worth coming for. A zombie has to be passed.
	UPROPERTY(SaveGame) bool bMain = false;

	// Its crate in FCycleNumbers::Crates, or -1 with nothing of the place.
	UPROPERTY(SaveGame) int32 Crate = INDEX_NONE;

	bool operator==(const FBuildingContainer&) const = default;
};

// What a zombie is there for.
UENUM(BlueprintType)
enum class EBuildingDuty : uint8
{
	// Stands by something.
	Guard,

	// Walks a round.
	Patrol,

	// Behind a door that does not open, to be heard.
	Behind,

	// On the floor, like the dead.
	Lying,
};

USTRUCT()
struct NEVERGONE_API FBuildingZombie
{
	GENERATED_BODY()

	// Its name in the world. Its looks come from it.
	UPROPERTY(SaveGame) FName Name;

	UPROPERTY(SaveGame) EBuildingDuty Duty = EBuildingDuty::Guard;

	UPROPERTY(SaveGame) FVector3f At = FVector3f::ZeroVector;
	UPROPERTY(SaveGame) float Yaw = 0.0f;

	UPROPERTY(SaveGame) int32 Room = INDEX_NONE;

	// The round, in order, closed: after the last comes the first.
	UPROPERTY(SaveGame) TArray<FVector3f> Round;

	// Seconds it stops at each point of the round.
	UPROPERTY(SaveGame) TArray<float> Pauses;

	// What it guards: the name of a container or of a door.
	UPROPERTY(SaveGame) FName Guards;

	// Killed in a visit before.
	UPROPERTY(SaveGame) bool bDead = false;

	bool operator==(const FBuildingZombie&) const = default;
};

// A place for something that is not one of the above.
USTRUCT()
struct NEVERGONE_API FBuildingMark
{
	GENERATED_BODY()

	// Survivor, Device, Knock, Item, Body, Dead, Crack, Sign; Search in a key room. A Body
	// is where somebody died, and who it was may lie there; a Dead is a zombie; a Sign is
	// painted beside the door of a refuge.
	UPROPERTY(EditAnywhere, SaveGame, Category = "Building") FName Kind;

	// Which one, when there are several.
	UPROPERTY(EditAnywhere, SaveGame, Category = "Building") FName What;

	UPROPERTY(EditAnywhere, SaveGame, Category = "Building") FVector3f At = FVector3f::ZeroVector;
	UPROPERTY(EditAnywhere, SaveGame, Category = "Building") float Yaw = 0.0f;

	UPROPERTY(SaveGame) int32 Room = INDEX_NONE;

	bool operator==(const FBuildingMark&) const = default;
};

// A key room: a level of its own, put in the building as it is.
USTRUCT()
struct NEVERGONE_API FBuildingKeyPlace
{
	GENERATED_BODY()

	UPROPERTY(SaveGame) FSoftObjectPath Level;

	UPROPERTY(SaveGame) FVector3f At = FVector3f::ZeroVector;
	UPROPERTY(SaveGame) float Yaw = 0.0f;

	bool operator==(const FBuildingKeyPlace&) const = default;
};

// A passage that may fall in on the way back: the pieces that close it, there
// from the start in the plan and in the world only when it falls.
USTRUCT()
struct NEVERGONE_API FBuildingCollapse
{
	GENERATED_BODY()

	UPROPERTY(SaveGame) FVector3f At = FVector3f::ZeroVector;
	UPROPERTY(SaveGame) float Yaw = 0.0f;

	// From wall to wall, along its Y: more than one piece when it is more than a module.
	UPROPERTY(SaveGame) float Width = 300.0f;

	// It fell, in a visit before.
	UPROPERTY(SaveGame) bool bFallen = false;

	bool operator==(const FBuildingCollapse&) const = default;
};

// What is not the same on the way back, once the main thing is taken.
UENUM()
enum class EBuildingReturn : uint8
{
	Nothing,

	// A zombie stands somewhere else.
	Move,

	// A passage falls in.
	Collapse,

	// More of them come to a passage.
	Infest,
};

USTRUCT()
struct NEVERGONE_API FBuildingPlan
{
	GENERATED_BODY()

	// A key of UBuildingConfig::Versions. None is no plan.
	UPROPERTY(SaveGame) FName Version;

	// What it was asked for, and the seed it came out of, some tries later.
	UPROPERTY(SaveGame) int32 Seed = 0;
	UPROPERTY(SaveGame) int32 DrawnSeed = 0;

	// Nothing the seed gave was good: this is the version's own.
	UPROPERTY(SaveGame) bool bReserve = false;

	UPROPERTY(SaveGame) FBox2f Bounds = FBox2f(FVector2f::ZeroVector, FVector2f::ZeroVector);

	// Where whoever comes in stands, and where they look.
	UPROPERTY(SaveGame) FVector3f Start = FVector3f::ZeroVector;
	UPROPERTY(SaveGame) float StartYaw = 0.0f;

	UPROPERTY(SaveGame) TArray<FBuildingRoom> Rooms;
	UPROPERTY(SaveGame) TArray<FBuildingPiece> Pieces;
	UPROPERTY(SaveGame) TArray<FBuildingKeyPlace> KeyPlaces;
	UPROPERTY(SaveGame) TArray<FBuildingDoor> Doors;
	UPROPERTY(SaveGame) TArray<FBuildingContainer> Containers;
	UPROPERTY(SaveGame) TArray<FBuildingZombie> Zombies;
	UPROPERTY(SaveGame) TArray<FBuildingMark> Marks;
	UPROPERTY(SaveGame) TArray<FBuildingCollapse> Collapses;

	// Still to happen (UBuildingReturnSubsystem). Drawn, with who lies among the
	// dead, by BuildingPlanner::Surprise.
	UPROPERTY(SaveGame) EBuildingReturn Return = EBuildingReturn::Nothing;
	UPROPERTY(SaveGame) bool bSurprised = false;

	bool IsValid() const { return !Version.IsNone(); }

	const FBuildingContainer* FindMain() const { return Containers.FindByPredicate([](const FBuildingContainer& Each) { return Each.bMain; }); }

	// The room that point is in, or -1.
	int32 FindRoom(const FVector2f& Point) const;

	// In the room somebody comes in by, or close to it: no zombie is put there,
	// before or after they are in.
	bool IsAtTheWayIn(const FVector3f& Point) const;

	bool operator==(const FBuildingPlan&) const = default;

	// For a save.
	TArray<uint8> Pack() const;
	static FBuildingPlan Unpack(const TArray<uint8>& Packed);
};
