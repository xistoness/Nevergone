// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Building/BuildingTypes.h"
#include "Engine/DataAsset.h"
#include "Types/ContainerLook.h"
#include "Types/ExplorationEnemyTypes.h"
#include "BuildingConfig.generated.h"

class ADoor;
class AExplorationEnemyCharacter;
class AExcursionExit;
class USoundBase;
class AExcursionSurvivorNPC;
class UAnimSequenceBase;
class UMaterialInterface;
class USkeletalMesh;
class UStaticMesh;
class UItemDefinition;

// A mesh of the kit, and what the planner has to know of it.
USTRUCT(BlueprintType)
struct NEVERGONE_API FBuildingPieceInfo
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Building") TSoftObjectPtr<UStaticMesh> Mesh;

	// What of it stops a body or hides one, in its own axes. An opening is
	// what is not in any.
	UPROPERTY(EditAnywhere, Category = "Building") TArray<FBox> Blocks;
};

USTRUCT(BlueprintType)
struct NEVERGONE_API FBuildingItem
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Building") FName Piece;
	UPROPERTY(EditAnywhere, Category = "Building") FVector At = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, Category = "Building") FRotator Turn = FRotator::ZeroRotator;
};

// Furniture that goes together: a desk with its chair, a bed with its stand.
// Its front is +X. One for a wall has the face of that wall at X = 0.
USTRUCT(BlueprintType)
struct NEVERGONE_API FBuildingSet
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Building") bool bWall = true;

	// Without the parts of the container, when there is one.
	UPROPERTY(EditAnywhere, Category = "Building") TArray<FBuildingItem> Items;

	// What can be searched in it: a key of UBuildingConfig::Looks.
	UPROPERTY(EditAnywhere, Category = "Building") FName Look;
	UPROPERTY(EditAnywhere, Category = "Building") FVector LookAt = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, Category = "Building") FRotator LookTurn = FRotator::ZeroRotator;

	// The whole of it, and what of it is in the way of a body.
	UPROPERTY(EditAnywhere, Category = "Building") FBox Space = FBox(ForceInit);
	UPROPERTY(EditAnywhere, Category = "Building") TArray<FBox> Blocks;

	// Room for a device, and where it goes: a key of UBuildingConfig::Devices.
	UPROPERTY(EditAnywhere, Category = "Building") FName Device;
	UPROPERTY(EditAnywhere, Category = "Building") FVector DeviceAt = FVector::ZeroVector;

	// Where whoever uses it looks, turned with it: there is floor ahead of them.
	// Zero is anywhere.
	UPROPERTY(EditAnywhere, Category = "Building") FVector2D View = FVector2D::ZeroVector;

	// With that set in the room, they look at it from in front of it.
	UPROPERTY(EditAnywhere, Category = "Building") FName Faces;

	// Away from the walls, with a way round it on all sides: cover to cross a
	// room behind.
	UPROPERTY(EditAnywhere, Category = "Building") bool bMiddle = false;
};

USTRUCT(BlueprintType)
struct NEVERGONE_API FBuildingSetOdds
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Building") FName Set;
	UPROPERTY(EditAnywhere, Category = "Building") float Odds = 1.0f;

	// In one room.
	UPROPERTY(EditAnywhere, Category = "Building") int32 Most = 1;

	// Goes in before the others, once, whenever it fits.
	UPROPERTY(EditAnywhere, Category = "Building") bool bFirst = false;
};

// A kind of room.
USTRUCT(BlueprintType)
struct NEVERGONE_API FBuildingKind
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Building") FName Wall;
	UPROPERTY(EditAnywhere, Category = "Building") FName Floor;

	// Goes to the smallest rooms of its zone.
	UPROPERTY(EditAnywhere, Category = "Building") bool bSmall = false;

	// Whether there is a ceiling under the slab.
	UPROPERTY(EditAnywhere, Category = "Building") bool bCeiling = true;

	UPROPERTY(EditAnywhere, Category = "Building") TArray<FBuildingSetOdds> Sets;

	// Sets in each 300 by 300 of floor.
	UPROPERTY(EditAnywhere, Category = "Building") float Fill = 1.0f;
};

// Letters on a grid, one for each zone. A space is the outside. The rows go
// along Y, from the street in.
USTRUCT(BlueprintType)
struct NEVERGONE_API FBuildingSketch
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Building") TArray<FString> Rows;

	// One digit for each column and each row: 3 is 300 wide, 1 is 150.
	UPROPERTY(EditAnywhere, Category = "Building") FString ColumnSizes;
	UPROPERTY(EditAnywhere, Category = "Building") FString RowSizes;

	// One digit each: up to how many times it is repeated.
	UPROPERTY(EditAnywhere, Category = "Building") FString ColumnRepeats;
	UPROPERTY(EditAnywhere, Category = "Building") FString RowRepeats;
};

USTRUCT(BlueprintType)
struct NEVERGONE_API FBuildingZone
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Building") FString Letter;

	// One of them for each room, a different one while there are.
	UPROPERTY(EditAnywhere, Category = "Building") TArray<FName> Kinds;

	// Modules of 300 by 300 in each room. 0 leaves the zone whole.
	UPROPERTY(EditAnywhere, Category = "Building") int32 Most = 0;
	UPROPERTY(EditAnywhere, Category = "Building") int32 Least = 2;

	// Rooms of it nobody gets in, of each ten.
	UPROPERTY(EditAnywhere, Category = "Building") int32 ShutInTen = 0;

	UPROPERTY(EditAnywhere, Category = "Building") bool bSky = false;

	// People pass here: nothing to search, no survivor waiting.
	UPROPERTY(EditAnywhere, Category = "Building") bool bPassage = false;

	// What the building is worth coming for may be here.
	UPROPERTY(EditAnywhere, Category = "Building") bool bMain = false;
};

// How the rooms of one zone meet those of another.
USTRUCT(BlueprintType)
struct NEVERGONE_API FBuildingLink
{
	GENERATED_BODY()

	// Letters. A space, in To, is the outside.
	UPROPERTY(EditAnywhere, Category = "Building") FString From;
	UPROPERTY(EditAnywhere, Category = "Building") FString To;

	UPROPERTY(EditAnywhere, Category = "Building") EBuildingOpening Kind = EBuildingOpening::Door;

	// For each room of From. Between rooms of the same zone, how many besides
	// the ones that join them all. A Most of 0 is wherever they meet.
	UPROPERTY(EditAnywhere, Category = "Building") int32 Least = 1;
	UPROPERTY(EditAnywhere, Category = "Building") int32 Most = 1;

	// Only with this chance, of each ten.
	UPROPERTY(EditAnywhere, Category = "Building") int32 InTen = 10;

	// Bolted from inside From.
	UPROPERTY(EditAnywhere, Category = "Building") bool bLatched = false;

	// As far as can be from the ones already there between the same zones.
	UPROPERTY(EditAnywhere, Category = "Building") bool bFar = false;

	// Least and Most are for the whole zone, not for each of its rooms.
	UPROPERTY(EditAnywhere, Category = "Building") bool bOnce = false;
};

// One zombie, or several for the same thing.
USTRUCT(BlueprintType)
struct NEVERGONE_API FBuildingPost
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Building") EBuildingDuty Duty = EBuildingDuty::Guard;

	// The zones of its round, or where what it guards is. Empty is anywhere.
	UPROPERTY(EditAnywhere, Category = "Building") FString Zones;

	// Only with at least this many zombies in the building.
	UPROPERTY(EditAnywhere, Category = "Building") int32 From = 0;
};

USTRUCT(BlueprintType)
struct NEVERGONE_API FBuildingVersion
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Building") FText Name;

	UPROPERTY(EditAnywhere, Category = "Building") TArray<FBuildingSketch> Sketches;
	UPROPERTY(EditAnywhere, Category = "Building") TArray<FBuildingZone> Zones;

	// In order: a later one takes what the ones before left.
	UPROPERTY(EditAnywhere, Category = "Building") TArray<FBuildingLink> Links;

	// The letter K of the sketch, one of these.
	UPROPERTY(EditAnywhere, Category = "Building") TArray<TObjectPtr<class UBuildingKeyRoom>> KeyRooms;

	// The outside of the building, and what its walls have of windows, of each
	// ten modules.
	UPROPERTY(EditAnywhere, Category = "Building") FName Outside;
	UPROPERTY(EditAnywhere, Category = "Building") int32 WindowsInTen = 4;
	UPROPERTY(EditAnywhere, Category = "Building") TArray<FName> Windows;

	// Of each ten windows, how many are boarded up.
	UPROPERTY(EditAnywhere, Category = "Building") int32 BoardedInTen = 4;

	// Holes in the roof.
	UPROPERTY(EditAnywhere, Category = "Building") int32 Holes = 2;

	// The leaf of its doors: a key of Doors.
	UPROPERTY(EditAnywhere, Category = "Building") FName Door;
	UPROPERTY(EditAnywhere, Category = "Building") FName Exit;

	// Two ways from the way in to the main thing that share no door.
	UPROPERTY(EditAnywhere, Category = "Building") bool bTwoWays = true;

	// The least that can be searched, whatever the crates of the place.
	UPROPERTY(EditAnywhere, Category = "Building") int32 Containers = 6;

	// In order, as far as the zombies go; what is left over guards containers.
	UPROPERTY(EditAnywhere, Category = "Building") TArray<FBuildingPost> Posts;

	// The least and the most, whatever the place asks for.
	UPROPERTY(EditAnywhere, Category = "Building") int32 FewestZombies = 3;
	UPROPERTY(EditAnywhere, Category = "Building") int32 MostZombies = 5;

	// Keys of Sets, each with its device.
	UPROPERTY(EditAnywhere, Category = "Building") TArray<FName> Devices;

	// What falls over in it: keys of UBuildingConfig::Knocks.
	UPROPERTY(EditAnywhere, Category = "Building") TArray<FName> Knocks;

	// Gives a good plan: for when a seed gives none in Tries.
	UPROPERTY(EditAnywhere, Category = "Building") int32 ReserveSeed = 1;
};

// ---------------------------------------------------------------------------
// UBuildingKeyRoom
//
// A room made by hand, or by Scripts/building/build_rooms.py, that a version
// is planned around: a small level and what the planner has to know of it. Its
// level has what is inside, with the corner of the room at the origin; the
// walls and the floor come with the building.
// ---------------------------------------------------------------------------
UCLASS(BlueprintType)
class NEVERGONE_API UBuildingKeyRoom : public UDataAsset
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, Category = "Building", meta = (AllowedClasses = "/Script/Engine.World")) FSoftObjectPath Level;

	// Modules of 300 along X and Y.
	UPROPERTY(EditAnywhere, Category = "Building") FIntPoint Size = FIntPoint(2, 2);

	// Where its walls may open: the side (0 is the low X, 1 the high X, 2 the
	// low Y, 3 the high Y) and the module along it. None is anywhere.
	UPROPERTY(EditAnywhere, Category = "Building") TArray<FIntPoint> Openings;

	// What of it is in the way of a body.
	UPROPERTY(EditAnywhere, Category = "Building") TArray<FBox> Blocks;

	// Search puts the look named What there.
	UPROPERTY(EditAnywhere, Category = "Building") TArray<FBuildingMark> Marks;
};

// How many of something a building has: one for so many modules of floor.
USTRUCT(BlueprintType)
struct NEVERGONE_API FBuildingShare
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Building") float Modules = 10.0f;
	UPROPERTY(EditAnywhere, Category = "Building") int32 Fewest = 0;
	UPROPERTY(EditAnywhere, Category = "Building") int32 Most = 10;

	int32 Of(float Floor) const { return FMath::Clamp(FMath::RoundToInt32(Floor / FMath::Max(Modules, 1.0f)), Fewest, Most); }
};

// A moment of an animation, held.
USTRUCT(BlueprintType)
struct NEVERGONE_API FBuildingPose
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Building") TSoftObjectPtr<UAnimSequenceBase> Animation;

	// Seconds. Past the end is the end.
	UPROPERTY(EditAnywhere, Category = "Building") float At = 0.0f;
};

// The zombies that lie there and stay dead.
USTRUCT(BlueprintType)
struct NEVERGONE_API FBuildingCorpses
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Building") FBuildingShare Share;

	// Every other one has the first, which is how the one that gets up lies
	// (FExplorationLying::Rest).
	UPROPERTY(EditAnywhere, Category = "Building") TArray<FBuildingPose> Poses;
};

// What lies there to be taken, on the box of the set of the same name.
USTRUCT(BlueprintType)
struct NEVERGONE_API FBuildingLoose
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Building") TSoftObjectPtr<UItemDefinition> Item;

	// In each building, in rooms near and far.
	UPROPERTY(EditAnywhere, Category = "Building") int32 Count = 1;
};

// How often a building is not on the way back what it was on the way in, and
// what lies in it. None of it is tuned.
USTRUCT(BlueprintType)
struct NEVERGONE_API FBuildingSurprises
{
	GENERATED_BODY()

	// Of the visits, how many change once the main thing is taken.
	UPROPERTY(EditAnywhere, Category = "Building") float ReturnOdds = 0.33f;

	// Of the visits, how many have a zombie among the dead.
	UPROPERTY(EditAnywhere, Category = "Building") float LyingOdds = 0.25f;

	// Seconds from the main thing to the change, at the least.
	UPROPERTY(EditAnywhere, Category = "Building") float Delay = 2.0f;

	// Of the player and of whoever follows: nothing changes nearer than this, nor
	// where the player can see it. What falls may be seen, from Clear away.
	UPROPERTY(EditAnywhere, Category = "Building") float Unseen = 700.0f;
	UPROPERTY(EditAnywhere, Category = "Building") float Clear = 350.0f;

	// The ceiling gives a sign this long before it comes down.
	UPROPERTY(EditAnywhere, Category = "Building") float Warning = 2.0f;

	// How many come to a passage that is infested.
	UPROPERTY(EditAnywhere, Category = "Building") int32 Infest = 2;

	UPROPERTY(EditAnywhere, Category = "Building") FExplorationLying Lying;
};

// What a shot brings from outside (UBuildingHordeSubsystem). None of it is tuned.
USTRUCT(BlueprintType)
struct NEVERGONE_API FBuildingHorde
{
	GENERATED_BODY()

	// By the first shot, by the second... After the last of these they come
	// without end.
	UPROPERTY(EditAnywhere, Category = "Building") TArray<int32> Brought = { 1, 2, 3, 4 };

	// Seconds from the shot until the first comes in, and between the others.
	UPROPERTY(EditAnywhere, Category = "Building") float FirstLeast = 8.0f;
	UPROPERTY(EditAnywhere, Category = "Building") float FirstMost = 12.0f;
	UPROPERTY(EditAnywhere, Category = "Building") float ApartLeast = 1.0f;
	UPROPERTY(EditAnywhere, Category = "Building") float ApartMost = 2.0f;

	// The same, once they come without end.
	UPROPERTY(EditAnywhere, Category = "Building") float EveryLeast = 1.0f;
	UPROPERTY(EditAnywhere, Category = "Building") float EveryMost = 2.0f;

	// From outside and alive at the same time, and how many of their bodies stay.
	UPROPERTY(EditAnywhere, Category = "Building") int32 MostAlive = 15;
	UPROPERTY(EditAnywhere, Category = "Building") int32 MostDead = 15;

	// Nobody comes in nearer than this to a way out.
	UPROPERTY(EditAnywhere, Category = "Building") float FromExit = 1000.0f;
};

// ---------------------------------------------------------------------------
// UBuildingConfig
//
// The kit, the furniture and the versions of the generated buildings. Made by
// Scripts/building/build_data.py. A new version is one more entry of Versions
// and one more line there: it needs no code.
// ---------------------------------------------------------------------------
UCLASS(BlueprintType)
class NEVERGONE_API UBuildingConfig : public UDataAsset
{
	GENERATED_BODY()

public:

	// The one of the campaign (UCycleConfig::Building). Null, and an Error in the
	// log, without the asset.
	static const UBuildingConfig* Get();

	UPROPERTY(EditAnywhere, Category = "Kit") TMap<FName, FBuildingPieceInfo> Pieces;
	UPROPERTY(EditAnywhere, Category = "Kit") TMap<FName, TSoftObjectPtr<UMaterialInterface>> Surfaces;
	UPROPERTY(EditAnywhere, Category = "Kit") TMap<FName, TSoftClassPtr<ADoor>> Doors;
	UPROPERTY(EditAnywhere, Category = "Kit") TMap<FName, TSoftClassPtr<AExcursionExit>> Exits;
	UPROPERTY(EditAnywhere, Category = "Kit") TMap<FName, TSoftClassPtr<AActor>> Devices;
	UPROPERTY(EditAnywhere, Category = "Kit") TMap<FName, TSoftClassPtr<AActor>> Knocks;

	// How many of them, where people pass.
	UPROPERTY(EditAnywhere, Category = "Kit") FBuildingShare KnockOdds;

	// What the marks of Kind Item are: keys of Sets too.
	UPROPERTY(EditAnywhere, Category = "Kit") TMap<FName, FBuildingLoose> Loose;

	// What is left on walls and floors: Blood, Drag, CrackLong and CrackCorner.
	UPROPERTY(EditAnywhere, Category = "Kit") TMap<FName, TSoftObjectPtr<UMaterialInterface>> Decals;

	// What a building sounds like: Wind, Drip, Creak1 to Creak3, Breath,
	// CollapseWarn and Collapse, Howl, WindowBreak and PlanksBreak.
	UPROPERTY(EditAnywhere, Category = "Kit") TMap<FName, TSoftObjectPtr<USoundBase>> Sounds;

	// Where water drips: keys of Kinds.
	UPROPERTY(EditAnywhere, Category = "Kit") TArray<FName> Wet;

	// The walls, keys of Surfaces, that crack like plaster.
	UPROPERTY(EditAnywhere, Category = "Kit") TArray<FName> Cracked;

	// Whoever waits to be found.
	UPROPERTY(EditAnywhere, Category = "Kit") TSoftClassPtr<AExcursionSurvivorNPC> Survivor;

	// Whoever of the group died there: the body of each look, in the order
	// CycleNightLink has them, and the fall that leaves them on the floor.
	UPROPERTY(EditAnywhere, Category = "Kit") TArray<TSoftObjectPtr<USkeletalMesh>> Bodies;
	UPROPERTY(EditAnywhere, Category = "Kit") TSoftObjectPtr<UAnimSequenceBase> Fall;

	UPROPERTY(EditAnywhere, Category = "Zombies") FBuildingCorpses Dead;

	// The bodies of whoever stands by something, and of whoever walks a round.
	UPROPERTY(EditAnywhere, Category = "Zombies") TArray<TSoftClassPtr<AExplorationEnemyCharacter>> Guards;
	UPROPERTY(EditAnywhere, Category = "Zombies") TArray<TSoftClassPtr<AExplorationEnemyCharacter>> Walkers;

	// What can be searched. The pivot is the one of its body.
	UPROPERTY(EditAnywhere, Category = "Kit") TMap<FName, FContainerLook> Looks;

	// Each look standing open: what cannot be searched has been.
	UPROPERTY(EditAnywhere, Category = "Kit") TMap<FName, FBuildingSet> Emptied;

	UPROPERTY(EditAnywhere, Category = "Furniture") TMap<FName, FBuildingSet> Sets;
	UPROPERTY(EditAnywhere, Category = "Furniture") TMap<FName, FBuildingKind> Kinds;

	UPROPERTY(EditAnywhere, Category = "Versions") TMap<FName, FBuildingVersion> Versions;

	// The version of each place of the city.
	UPROPERTY(EditAnywhere, Category = "Versions") TMap<FName, FName> Places;

	UPROPERTY(EditAnywhere, Category = "Building") FBuildingSurprises Surprises;

	UPROPERTY(EditAnywhere, Category = "Building") FBuildingHorde Horde;

	// The flashlight of whoever the player goes as.
	UPROPERTY(EditAnywhere, Category = "Building") float Torch = 0.6f;

	// Seeds tried before the reserve.
	UPROPERTY(EditAnywhere, Category = "Building") int32 Tries = 50;

	// Free for a body to pass, wherever a way has to be.
	UPROPERTY(EditAnywhere, Category = "Building") float Passage = 110.0f;

	// Free of furniture all along a passage: to run past a zombie, which catches
	// from 100 cm (UExplorationEnemyDefinition::CatchDistance) of its middle.
	UPROPERTY(EditAnywhere, Category = "Building") float Lane = 360.0f;

	// In a room of so many modules, no part of the floor is farther than this from something to crouch behind.
	UPROPERTY(EditAnywhere, Category = "Building") float CoverGap = 330.0f;
	UPROPERTY(EditAnywhere, Category = "Building") float HallModules = 15.0f;

	// Between the open leaves of two doors.
	UPROPERTY(EditAnywhere, Category = "Building") float LeafGap = 100.0f;
};
