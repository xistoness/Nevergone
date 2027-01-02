// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Building/BuildingTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "BuildingBotSubsystem.generated.h"

class ACharacterBase;
class ADoor;

// What the walk of one building gave, as the check reads it.
USTRUCT()
struct FBuildingBotReport
{
	GENERATED_BODY()

	UPROPERTY() FString Version;
	UPROPERTY() int32 Seed = 0;
	UPROPERTY() bool bReserve = false;

	// From the level's first instant to the building standing.
	UPROPERTY() float BuildSeconds = 0.0f;
	UPROPERTY() float PathSeconds = 0.0f;

	UPROPERTY() float WalkSpeed = 0.0f;

	// From the way in to the main container and out, the shortest way.
	UPROPERTY() float MainSeconds = 0.0f;
	UPROPERTY() float MainMetres = 0.0f;

	// The zombies that would have seen it on that trip, of all there are.
	UPROPERTY() int32 Seers = 0;
	UPROPERTY() int32 Zombies = 0;

	// Every container, every bolt drawn, and out.
	UPROPERTY() float TourSeconds = 0.0f;
	UPROPERTY() float TourMetres = 0.0f;

	UPROPERTY() int32 Containers = 0;
	UPROPERTY() int32 Reached = 0;
	UPROPERTY() int32 DoorsOpened = 0;

	// Because their own leaf, open, was in the way.
	UPROPERTY() int32 DoorsClosed = 0;

	UPROPERTY() int32 BoltsDrawn = 0;

	// Whether there was a locked room, and it got in with the key it found.
	UPROPERTY() bool bLocked = false;
	UPROPERTY() bool bUnlocked = false;

	// The way back: what changes, when, and on which of the two walks (0 is the
	// shortest). Seconds since the main thing was taken; -1 when it did not.
	UPROPERTY() FString Return;
	UPROPERTY() float ReturnSeconds = -1.0f;
	UPROPERTY() int32 ReturnLap = -1;

	// Where it stopped getting ahead, and what it was after.
	UPROPERTY() TArray<FString> Stuck;

	// What it had no way to.
	UPROPERTY() TArray<FString> NoWay;

	// -BuildingShots: how many, at the main container, and how the run out ended.
	UPROPERTY() int32 Shots = -1;
	UPROPERTY() bool bAlive = false;
	UPROPERTY() int32 Bites = 0;
	UPROPERTY() float RunSeconds = 0.0f;

	// Who came in from outside until then.
	UPROPERTY() int32 Outsiders = 0;

	UPROPERTY() bool bDone = false;
};

// ---------------------------------------------------------------------------
// UBuildingBotSubsystem
//
// -BuildingBot=<report.json>: walks a generated building with the player's own
// body, from the way in to the main container and out, then to every container
// and out again, writes what it measured and closes the game.
//
// It neither hides nor reacts, and nobody hunts it: the zombies walk their
// rounds with no senses, and it only counts whose cone it was in. Bodies go
// through each other: what it finds is where the building itself holds
// somebody.
//
// With -BuildingShots=<n> it is a measure instead: nobody hunts it up to the main
// container; there it fires that many times, everybody gets their senses back,
// and it runs for the way out. It does not hide, turn back nor fire again.
// ---------------------------------------------------------------------------
UCLASS()
class UBuildingBotSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

protected:

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:

	struct FGoal
	{
		FName Name;
		FVector At = FVector::ZeroVector;
		bool bContainer = false;

		// Its bolt is drawn on arrival.
		TWeakObjectPtr<ADoor> Bolted;

		// What lies there is taken.
		bool bItem = false;
	};

	void Prepare();

	// The goals of the lap that begins, the way out not among them.
	void BeginLap();

	// Nobody hunts it, nor stands in its way.
	void Quiet();

	// To the nearest goal by its path, or out.
	void Choose();

	void Walk(float DeltaTime);

	// -BuildingShots: one more, when the pistol can. The last one begins the run.
	void Shoot();

	// Dead, bitten, or still running.
	void WatchRun();

	// Everybody hears, sees and grabs again.
	void Wake();
	void Arrive();
	void Watch();
	void Finish();

	// False when there is no way.
	bool FindRoute(const FVector& To);

	// Closes the open door next to it, as whoever is behind the leaf does.
	bool CloseLeaf();
	const class UNavigationPath* FindPath(const FVector& To) const;

	FVector Feet() const;
	bool IsInDoorway() const;

	TWeakObjectPtr<ACharacterBase> Body;

	FBuildingPlan Plan;
	FBuildingBotReport Report;

	TArray<FGoal> Goals;
	FGoal Going;

	TArray<FVector> Route;

	TSet<FName> Seen;

	// 0 is the trip for the main container, 1 the tour.
	int32 Lap = 0;

	// Unset without -BuildingShots.
	TOptional<int32> ShotsWanted;

	bool bShooting = false;
	bool bRunning = false;
	double RunBegan = 0.0;

	// -BuildingShotsStay: seconds it stays there after the last shot.
	float StayAfter = 0.0f;
	double LastShotAt = 0.0;

	bool bPrepared = false;
	bool bLeaving = false;

	double LapBegan = 0.0;
	double Walked = 0.0;

	double TookAt = 0.0;

	FVector Last = FVector::ZeroVector;

	// Where it was when it last got ahead, and how long ago.
	FVector Mark = FVector::ZeroVector;
	float SinceMark = 0.0f;

	float SinceRoute = 0.0f;
	int32 Tries = 0;
};
