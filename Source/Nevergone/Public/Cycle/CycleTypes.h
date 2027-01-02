// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "CycleTypes.generated.h"

// ---------------------------------------------------------------------------
// The state of a campaign: a group of survivors, what they own, and where in
// the day they are. Plain data, saved as it is; UCycleSubsystem is the only
// one that holds it, and CycleRules the only one that changes it.
// ---------------------------------------------------------------------------

// The parts of a day, in order.
UENUM(BlueprintType)
enum class ECyclePhase : uint8
{
	// At the board: who does what today.
	Morning,

	// One of them is out in the city.
	Excursion,

	// On foot in the shelter, getting ready for the horde.
	Preparation,

	Night,

	// Everybody died.
	Over,
};

// What somebody does with the day. The order is the board's columns.
UENUM(BlueprintType)
enum class ECycleTask : uint8
{
	Leave,
	Repair,

	// The column is on the board; the vehicle is not in the game yet.
	Vehicle,

	Heal,
	Research,

	// On no column.
	Rest,
};

// What can be mounted at a point of the yard.
UENUM(BlueprintType)
enum class ECycleMount : uint8
{
	Trap,
	Charge,
};

// One kind of thing in the depot.
USTRUCT(BlueprintType)
struct NEVERGONE_API FCycleItem
{
	GENERATED_BODY()

	// One of CycleItems, or the path of an item definition.
	UPROPERTY(SaveGame) FName Id;

	UPROPERTY(SaveGame) int32 Count = 0;

	// Strikes each worn unit has taken, the most worn first. Never longer than
	// Count.
	UPROPERTY(SaveGame) TArray<int32> Wear;

	bool operator==(const FCycleItem&) const = default;
};

// Things the rules know by name, whatever asset stands for them.
namespace CycleItems
{
	NEVERGONE_API extern const FName Material;
	NEVERGONE_API extern const FName Shells;
	NEVERGONE_API extern const FName Medicine;
	NEVERGONE_API extern const FName Food;
	NEVERGONE_API extern const FName Safeguard;
}

USTRUCT(BlueprintType)
struct NEVERGONE_API FCycleStock
{
	GENERATED_BODY()

	UPROPERTY(SaveGame) TArray<FCycleItem> Items;

	int32 Get(FName Id) const;

	void Add(FName Id, int32 Count, const TArray<int32>& Wear = {});

	// Takes up to Count, the most worn first, and says what came out.
	FCycleItem Take(FName Id, int32 Count);

	void AddAll(const FCycleStock& Other);

	// Without what is in the other one, as far as there is any.
	FCycleStock Without(const FCycleStock& Other) const;

	// Kinds in the depot, without the empty ones.
	bool operator==(const FCycleStock&) const = default;
};

USTRUCT(BlueprintType)
struct NEVERGONE_API FCycleSurvivor
{
	GENERATED_BODY()

	// Never used twice in a campaign.
	UPROPERTY(SaveGame) int32 Id = 0;

	UPROPERTY(SaveGame) FString Name;

	// Which of the bodies in the config this person has.
	UPROPERTY(SaveGame) int32 Look = 0;

	// 1 to 5. 2 is anybody.
	UPROPERTY(SaveGame) int32 Strength = 2;
	UPROPERTY(SaveGame) int32 Dexterity = 2;
	UPROPERTY(SaveGame) int32 Intelligence = 2;
	UPROPERTY(SaveGame) int32 Skill = 2;
	UPROPERTY(SaveGame) int32 Resistance = 2;

	UPROPERTY(SaveGame) bool bInfected = false;

	// The day of the bite. 0 when well.
	UPROPERTY(SaveGame) int32 BittenOn = 0;

	// Days before the infection wins, drawn at the bite. It wins in the night
	// that starts with one or less. Medicine adds to it. No screen may show it,
	// nor anything it can be told from.
	UPROPERTY(SaveGame) float DaysLeft = 0.0f;

	// Days in a row without food.
	UPROPERTY(SaveGame) int32 Hunger = 0;

	// What they carry tonight besides the pistol, one of FCycleState::Weapons.
	// None: nothing.
	UPROPERTY(SaveGame) FName Weapon;

	// Of a campaign of version 1. CycleRules::Upgrade reads it.
	UPROPERTY(SaveGame) bool bShotgun_DEPRECATED = false;

	// Wears a safeguard, taken from the depot, and what it had been through.
	UPROPERTY(SaveGame) bool bSafeguard = false;
	UPROPERTY(SaveGame) TArray<int32> SafeguardWear;

	// Where this person stands tonight. None while nobody chose: the shelter
	// gives them a post that is free.
	UPROPERTY(SaveGame) FName Post;

	// No post: goes where the pressure is.
	UPROPERTY(SaveGame) bool bPatrol = false;

	UPROPERTY(SaveGame) ECycleTask Task = ECycleTask::Rest;

	// Where in the city this person goes today, while the task is to leave. One
	// of FCycleNumbers::City.
	UPROPERTY(SaveGame) FName Place;

	bool operator==(const FCycleSurvivor&) const = default;
};

// What becomes of somebody who goes out without the player. Drawn as they
// leave, and told when the day is over.
USTRUCT(BlueprintType)
struct NEVERGONE_API FCycleOuting
{
	GENERATED_BODY()

	UPROPERTY(SaveGame) int32 Survivor = 0;

	UPROPERTY(SaveGame) FName Place;

	UPROPERTY(SaveGame) bool bDied = false;
	UPROPERTY(SaveGame) bool bBitten = false;

	// Caught, and the safeguard they wore took it: it is gone, they are not.
	UPROPERTY(SaveGame) bool bSaved = false;

	// The dead had it on them.
	UPROPERTY(SaveGame) FCycleStock Found;

	// Whoever died there before was found, with everything they still had.
	UPROPERTY(SaveGame) bool bFoundBodies = false;

	bool operator==(const FCycleOuting&) const = default;
};

USTRUCT(BlueprintType)
struct NEVERGONE_API FCycleBarrier
{
	GENERATED_BODY()

	UPROPERTY(SaveGame) FName Id;

	// Stands at a post, and is repaired before the outer line.
	UPROPERTY(SaveGame) bool bPost = false;

	// 0 on the ground to 1 whole.
	UPROPERTY(SaveGame) float Integrity = 1.0f;

	bool operator==(const FCycleBarrier&) const = default;
};

USTRUCT(BlueprintType)
struct NEVERGONE_API FCycleMounted
{
	GENERATED_BODY()

	UPROPERTY(SaveGame) FName Point;

	UPROPERTY(SaveGame) ECycleMount Kind = ECycleMount::Trap;

	// A trap that has been stepped on has less left.
	UPROPERTY(SaveGame) int32 UsesLeft = 0;

	bool operator==(const FCycleMounted&) const = default;
};

// Something the group is told on a screen. The screen writes the sentence.
UENUM(BlueprintType)
enum class ECycleNote : uint8
{
	// --- The day's tasks ---
	Rested,
	Repaired,
	NothingToRepair,
	NoMaterial,
	Treated,
	NobodyInfected,
	NoMedicine,
	Researched,

	// --- The excursion ---
	Returned,
	DiedOutside,
	BittenOutside,
	Found,
	FoundBody,
	Joined,
	GroupFull,

	// --- The night and the dawn ---
	Survived,
	DiedTonight,
	BittenTonight,
	Turned,
	BarrierFell,
	Spent,
	Ate,
	WentHungry,
	Starved,
	FoodLeft,
};

USTRUCT(BlueprintType)
struct NEVERGONE_API FCycleLine
{
	GENERATED_BODY()

	UPROPERTY(SaveGame) ECycleNote Note = ECycleNote::Rested;

	// Who it is about, when somebody is.
	UPROPERTY(SaveGame) FString Name;

	// Who or what it was done to.
	UPROPERTY(SaveGame) FString Other;

	UPROPERTY(SaveGame) float Amount = 0.0f;

	bool operator==(const FCycleLine&) const = default;
};

// Somebody of the group who died in the city, with everything they had.
USTRUCT(BlueprintType)
struct NEVERGONE_API FCycleBody
{
	GENERATED_BODY()

	UPROPERTY(SaveGame) int32 Survivor = 0;

	UPROPERTY(SaveGame) FString Name;
	UPROPERTY(SaveGame) int32 Look = 0;

	UPROPERTY(SaveGame) FCycleStock Items;

	// Where in the building, on the floor. Nobody saw it of whoever went without
	// the player: then it is drawn as the building opens.
	UPROPERTY(SaveGame) bool bPlaced = false;
	UPROPERTY(SaveGame) FVector At = FVector::ZeroVector;
	UPROPERTY(SaveGame) float Yaw = 0.0f;

	bool operator==(const FCycleBody&) const = default;
};

// What is kept of a place of the city: its building, from the moment somebody the
// player drives goes there, and whoever died in it. Gone when somebody comes back
// from it, with whatever they left there.
USTRUCT(BlueprintType)
struct NEVERGONE_API FCycleBuilding
{
	GENERATED_BODY()

	UPROPERTY(SaveGame) FName Place;

	// FBuildingPlan::Pack: the plan itself, and not the seed, so that the building
	// is the same after the planner changes. Empty while the player was never there.
	UPROPERTY(SaveGame) TArray<uint8> Plan;

	// FBuildingLeft::Pack: how the last one the player drove left it. Empty while
	// nobody died there with the player.
	UPROPERTY(SaveGame) TArray<uint8> Left;

	UPROPERTY(SaveGame) TArray<FCycleBody> Bodies;

	// Everything that is no longer in its crates.
	UPROPERTY(SaveGame) FCycleStock Taken;

	// Of that, what was taken without the player: still to come out of the crates
	// when the building opens.
	UPROPERTY(SaveGame) FCycleStock Due;

	bool operator==(const FCycleBuilding&) const = default;
};

USTRUCT(BlueprintType)
struct NEVERGONE_API FCycleState
{
	GENERATED_BODY()

	// From 1 on. The night of a day has its number.
	UPROPERTY(SaveGame) int32 Day = 1;

	UPROPERTY(SaveGame) ECyclePhase Phase = ECyclePhase::Morning;

	UPROPERTY(SaveGame) TArray<FCycleSurvivor> Group;

	UPROPERTY(SaveGame) int32 NextId = 1;

	// Where the next draw of the campaign comes from. Saved, so that loading
	// never draws again.
	UPROPERTY(SaveGame) int32 Luck = 0;

	// Everybody who has ever been in the group.
	UPROPERTY(SaveGame) TArray<FString> NamesUsed;

	UPROPERTY(SaveGame) FCycleStock Stock;

	// Which of those who leave the player goes as, or 0.
	UPROPERTY(SaveGame) int32 Controlled = 0;

	// What that one took along. Theirs until they come back.
	UPROPERTY(SaveGame) FCycleStock Backpack;

	// Of everybody else who is out.
	UPROPERTY(SaveGame) TArray<FCycleOuting> Outings;

	// Places somebody came back from. Nobody goes twice.
	UPROPERTY(SaveGame) TArray<FName> Visited;

	UPROPERTY(SaveGame) TArray<FCycleBuilding> Buildings;

	// Every weapon of the group besides the pistols, whoever has it, by
	// UWeaponDefinition::Id. An item only out in the city, on whoever died with one.
	UPROPERTY(SaveGame) FCycleStock Weapons;

	// Of a campaign of version 1. CycleRules::Upgrade reads it.
	UPROPERTY(SaveGame) int32 Shotguns_DEPRECATED = 0;

	// Empty until the first night: everything is whole.
	UPROPERTY(SaveGame) TArray<FCycleBarrier> Barriers;

	UPROPERTY(SaveGame) TArray<FCycleMounted> Mounted;

	UPROPERTY(SaveGame) float Research = 0.0f;

	// What the next screen has to tell. Kept until it is read, so a saved game
	// shows it again.
	UPROPERTY(SaveGame) TArray<FCycleLine> Lines;

	const FCycleSurvivor* Find(int32 Id) const;
	FCycleSurvivor* Find(int32 Id);

	// Whoever the player goes out as, or null.
	const FCycleSurvivor* FindLeaver() const;

	// Whoever goes to that place, or null.
	const FCycleSurvivor* FindAt(FName Place) const;

	const FCycleMounted* FindMounted(FName Point) const;

	// Null for a place nothing is kept of.
	const FCycleBuilding* FindBuilding(FName Place) const;

	// The one there is, or a new one.
	FCycleBuilding& OpenBuilding(FName Place);

	// Somebody lies there, waiting for whoever goes next.
	bool HasBody(FName Place) const;

	bool operator==(const FCycleState&) const = default;
};

// ---------------------------------------------------------------------------
// What the modes hand back.
// ---------------------------------------------------------------------------

// Somebody who left the building with the player.
USTRUCT()
struct NEVERGONE_API FCycleRescued
{
	GENERATED_BODY()

	UPROPERTY() FString Name;
	UPROPERTY() int32 Strength = 2;
	UPROPERTY() int32 Dexterity = 2;
	UPROPERTY() int32 Intelligence = 2;
	UPROPERTY() int32 Skill = 2;
	UPROPERTY() int32 Resistance = 2;
};

USTRUCT()
struct NEVERGONE_API FCycleExcursionResult
{
	GENERATED_BODY()

	UPROPERTY() bool bDied = false;
	UPROPERTY() bool bBitten = false;

	// Everything in the backpack on the way out: what was taken and not used,
	// and what was found. It stays on the survivor who died.
	UPROPERTY() FCycleStock Brought;

	// How a survivor who died left the building, with whoever lay there before, and
	// where they lie. Without a plan nobody saw it, and only the crates change.
	UPROPERTY() FCycleBuilding Building;
	UPROPERTY() FVector At = FVector::ZeroVector;
	UPROPERTY() float Yaw = 0.0f;

	UPROPERTY() TArray<FCycleRescued> Rescued;
};

USTRUCT()
struct NEVERGONE_API FCycleNightResult
{
	GENERATED_BODY()

	// By survivor id.
	UPROPERTY() TArray<int32> Dead;
	UPROPERTY() TArray<int32> Turned;
	UPROPERTY() TArray<int32> Bitten;

	// Of each kind the night was given, by UWeaponDefinition::Ammo.
	UPROPERTY() TMap<FName, int32> AmmoLeft;
	UPROPERTY() int32 MaterialLeft = 0;
	// In the depot, and by id the people who still wear one.
	UPROPERTY() int32 SafeguardsLeft = 0;
	UPROPERTY() TArray<int32> Safeguarded;
	// And of those, whose came out of the depot tonight.
	UPROPERTY() TArray<int32> Replaced;

	// Every barrier of the level.
	UPROPERTY() TArray<FCycleBarrier> Barriers;

	// What is still there and can be used again.
	UPROPERTY() TArray<FCycleMounted> Mounted;
};
