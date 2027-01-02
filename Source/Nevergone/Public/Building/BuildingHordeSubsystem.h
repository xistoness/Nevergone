// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Building/BuildingTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "BuildingHordeSubsystem.generated.h"

class AExplorationEnemyCharacter;
struct FBuildingHorde;

// Where somebody from outside comes in by.
struct NEVERGONE_API FBuildingEntry
{
	// Over the sill, in the middle of the opening; for a hole in the roof, in it.
	FVector At = FVector::ZeroVector;

	// Into the building. Zero for a hole: down.
	FVector Way = FVector::ZeroVector;

	int32 Room = INDEX_NONE;

	// Of the window, the key of UBuildingConfig::Pieces without what comes after
	// it: Window, ShopWindow or HighWindow. None for a hole.
	FName Kind;

	// Where its pieces are in the plan.
	FVector3f Piece = FVector3f::ZeroVector;
};

// ---------------------------------------------------------------------------
// BuildingHorde
//
// What of the shots needs no world.
// ---------------------------------------------------------------------------
namespace BuildingHorde
{
	// Every way in from outside, windows first: not one that is near an exit, nor
	// into a room nobody gets out of.
	NEVERGONE_API TArray<FBuildingEntry> FindEntries(const FBuildingPlan& Plan, float FromExit);

	// How many a shot brings, for how many there have been with it. -1: they stop
	// coming no more.
	NEVERGONE_API int32 CountBrought(const FBuildingHorde& Numbers, int32 Shots);
}

// ---------------------------------------------------------------------------
// UBuildingHordeSubsystem
//
// What a shot costs by day. Every zombie of the building hears it and goes to
// see, and more come in from the street: as many as shots so far, and from one
// of them on without end, until the excursion is over. They come for the place
// of the shot, not for the player, by the windows, and never into the room the
// player is in nor near a way out.
//
// Nobody of these belongs to the place: they are in no plan, and nothing of
// them is kept (FBuildingLeft). The windows they broke are.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API UBuildingHordeSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:

	static UBuildingHordeSubsystem* Get(const UObject* Context);

	// Fired there, whatever it hit.
	void NoteShot(const FVector& At);

	// As after the shot that brings them all, for who wants to see them at once.
	void Call(const FVector& At);

	// How many there have been in this excursion. It only grows.
	int32 GetShots() const { return Shots; }

	// They come without end.
	bool IsHorde() const { return bHorde; }

	// Of those from outside: on their feet or on their way in.
	int32 CountAlive() const;

	// Everybody who came in so far.
	int32 CountBorn() const { return Born; }

	const TArray<TWeakObjectPtr<AExplorationEnemyCharacter>>& GetOutsiders() const { return Outsiders; }

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	// One began to come in. By where, and where the player was.
	DECLARE_MULTICAST_DELEGATE_TwoParams(FOnBorn, AExplorationEnemyCharacter&, const FBuildingEntry&);
	FOnBorn OnBorn;

protected:

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:

	struct FDue
	{
		float Left = 0.0f;
		FVector Shot = FVector::ZeroVector;
	};

	// On its way from the street to the floor.
	struct FEntering
	{
		TWeakObjectPtr<AExplorationEnemyCharacter> Body;
		FVector From = FVector::ZeroVector;
		FVector Through = FVector::ZeroVector;
		FVector To = FVector::ZeroVector;
		float FromYaw = 0.0f;
		float ToYaw = 0.0f;
		float Elapsed = 0.0f;
		FVector Shot = FVector::ZeroVector;
	};

	// The ways in of the building that stands now.
	void FindWays();

	// Whoever is born now comes by it: false when nowhere is good.
	bool PickWay(const FVector& Shot, int32& OutWay, FVector& OutFloor);

	bool BeBorn(const FVector& Shot);

	// Glass and planks give, and the window stays so.
	void Break(const FBuildingEntry& Way);

	void UpdateEntering(float DeltaTime);

	void Land(const FEntering& Each);

	// The bodies of many shot ones, the oldest first and out of sight.
	void ClearDead();

	int32 Shots = 0;

	int32 Born = 0;

	bool bHorde = false;

	// Where the last one was, which the horde comes for.
	FVector LastShot = FVector::ZeroVector;

	// Until the next of the horde.
	float NextOfHorde = 0.0f;

	TArray<FDue> Due;

	TArray<FEntering> Entering;

	TArray<FBuildingEntry> Ways;

	// How many came by each.
	TArray<int32> Used;

	// What the ways were found for.
	FName WaysVersion;
	int32 WaysSeed = 0;

	TArray<TWeakObjectPtr<AExplorationEnemyCharacter>> Outsiders;
};
