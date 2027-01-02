// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Building/BuildingTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "BuildingSubsystem.generated.h"

class ABuildingBody;
class ABuildingRubble;
class AContainerActor;
class ADoor;
class AExplorationEnemyCharacter;
class UBuildingConfig;

// ---------------------------------------------------------------------------
// UBuildingSubsystem
//
// Puts the plan of a building in the world it is asked in: its walls and
// furniture, its key rooms, its doors, what is in it, and the paths through it.
// Knows nothing of excursions or campaigns: UCyclePlaceSubsystem asks for the
// building of a place, and fills its containers.
//
// All of it happens within Build, before the level begins play: a door or a
// container can be given what a save has for it before its BeginPlay, and
// nobody sees a building half made. Every actor somebody may ask for has the
// name the plan gives it, in the world and in the save.
//
// The paths are made once, whole, with everything standing. After that only the
// area of a polygon changes (an open leaf, a passage that fell in).
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API UBuildingSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:

	static UBuildingSubsystem* Get(const UObject* Context);

	// Blocks until the building stands and has its paths. False, and an Error for
	// each fault, when the world is not what the plan says (Check): then nothing is
	// left of it, and another plan can be built.
	bool Build(const FBuildingPlan& InPlan);

	// Takes everything Build put in the world out of it.
	void Clear();

	// The zombies of the plan and whoever waits to be found, once it stands.
	void PutPeople();

	// One more of them, who was not in the plan and is from now on.
	AExplorationEnemyCharacter* AddZombie(const FBuildingZombie& Each);

	// Somebody of the group who died there, with nothing on them yet.
	ABuildingBody* AddBody(FName Name, int32 Look, const FText& Called, const FVector& At, float Yaw);

	// The body that kind of zombie has, for what is asked before there is one.
	UClass* FindZombieClass(const FBuildingZombie& Each) const;

	// In the order of the plan.
	ABuildingRubble* FindCollapse(int32 Index) const { return Collapses.IsValidIndex(Index) ? Collapses[Index].Get() : nullptr; }

	// One piece of the kit for another at the same place, or for none: for good,
	// in the plan too. It stops nobody from then on, and the paths stay as they
	// are. False when there is no such piece there.
	bool ChangePiece(FName From, const FVector3f& At, FName To);

	// What was to change on the way back has.
	void EndReturn() { Plan.Return = EBuildingReturn::Nothing; }

	// Whoever the player goes as, coming into it.
	void Welcome(AActor& Body) const;

	bool IsBuilt() const { return bBuilt; }

	const FBuildingPlan& GetPlan() const { return Plan; }

	// What stands at a mark, when something does.
	static FName GetMarkName(const FBuildingPlan& Plan, int32 Mark);

	// By the name the plan gives it: a door, a container, a zombie, a device.
	AActor* Find(FName Name) const;

	template <class T>
	T* Find(FName Name) const { return Cast<T>(Find(Name)); }

	// What the world has different from the plan: a door, a container or an exit
	// no path leads to, an opening a body does not fit in.
	TArray<FString> Check() const;

	// How long Build took, in seconds, and the paths alone.
	double GetBuildSeconds() const { return BuildSeconds; }
	double GetPathSeconds() const { return PathSeconds; }

protected:

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:

	AExplorationEnemyCharacter* PutZombie(const FBuildingZombie& Each);

	void PutPieces(const UBuildingConfig& Config);
	AActor* PutPiece(const UBuildingConfig& Config, const FBuildingPiece& Piece);
	void PutKeyRooms();
	void PutDoors(const UBuildingConfig& Config);
	void PutContainers(const UBuildingConfig& Config);
	void PutMarks(const UBuildingConfig& Config);

	// The Which-th zombie that lies there for good.
	void PutDead(const UBuildingConfig& Config, FName Name, const FVector& At, float Yaw, int32 Which);
	void PutCollapses(const UBuildingConfig& Config);
	void MakePaths();

	// Wind, water, and wood that gives now and then. No music.
	void PutAir(const UBuildingConfig& Config);
	void Creak();

	// On a wall or on the floor, seen along Turn.
	void PutDecal(const UBuildingConfig& Config, FName What, const FVector& At, const FRotator& Turn, double HalfSize);

	// Named, and gone with the rest on Clear.
	AActor* Spawn(UClass* Class, FName Name, const FVector& At, const FRotator& Turn);

	FBuildingPlan Plan;

	UPROPERTY(Transient) TArray<TObjectPtr<AActor>> Actors;

	// What stands for each piece of the plan, in its order. Of Actors too.
	UPROPERTY(Transient) TArray<TObjectPtr<AActor>> PieceActors;
	UPROPERTY(Transient) TMap<FName, TObjectPtr<AActor>> Named;
	UPROPERTY(Transient) TArray<TObjectPtr<class ULevelStreamingDynamic>> KeyRooms;
	UPROPERTY(Transient) TArray<TObjectPtr<class UAudioComponent>> Air;

	UPROPERTY(Transient) TArray<TObjectPtr<ABuildingRubble>> Collapses;

	FTimerHandle CreakTimer;

	double BuildSeconds = 0.0;
	double PathSeconds = 0.0;

	bool bBuilt = false;
};
