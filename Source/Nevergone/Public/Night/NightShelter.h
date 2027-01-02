// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Night/NightTypes.h"
#include "NightShelter.generated.h"

class ANightBarrier;
class ANightTurret;
class UBoxComponent;
class UNightConfig;
class UPointLightComponent;
class UStaticMeshComponent;

// The bounds of the night's level: the line of the perimeter and the rooms
// behind the posts. One per level.
UCLASS()
class NEVERGONE_API ANightShelter : public AActor
{
	GENERATED_BODY()

public:

	ANightShelter();

	virtual void BeginPlay() override;

	ENightZone GetZone(const FVector& Point) const;

	// World boxes; only their X and Y count.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Night") FBox Perimeter = FBox(FVector(-2000.0), FVector(2000.0));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Night") TArray<FBox> Rooms;

	// Half the size of the navmesh, around the origin.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Night") FVector NavExtent = FVector(7400.0, 7400.0, 600.0);

	// The navmesh's grain: width and height of a cell, in cm. None: the project's.
	UPROPERTY(EditAnywhere, Category = "Night") FVector2D NavCell = FVector2D::ZeroVector;
};

// A side the horde arrives from.
UCLASS()
class NEVERGONE_API ANightArrival : public AActor
{
	GENERATED_BODY()

public:

	ANightArrival();

	// Arrivals with the same number are the same side.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Night") int32 Side = 0;
};

// A place to defend, behind a barrier of its own. Its forward looks out.
UCLASS()
class NEVERGONE_API ANightPost : public AActor
{
	GENERATED_BODY()

public:

	ANightPost();

	// Whether a person there counts as being at this post.
	bool Contains(const FVector& Point) const;

	bool IsStanding() const;

	// Feet of whoever defends it.
	FVector GetStandPoint() const { return GetActorLocation(); }

	// What the player points at to mean the post and not its barrier.
	FVector GetSignPoint() const { return GetActorLocation() + FVector(0.0f, 0.0f, 235.0f); }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Night") FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Night") TObjectPtr<ANightBarrier> Barrier;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Night") TObjectPtr<ANightTurret> Turret;

	// Reach of the post around its stand point.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Night", meta = (Units = "cm")) float Radius = 210.0f;

private:

	// The lamp over the post, which is also its sign.
	UPROPERTY(VisibleAnywhere, Category = "Night") TObjectPtr<UPointLightComponent> Lamp;
};

// The shelter's stock, on a bench for anybody to count from across the room.
// It only shows what the game mode holds.
UCLASS()
class NEVERGONE_API ANightDepot : public AActor
{
	GENERATED_BODY()

public:

	ANightDepot();

	virtual void OnConstruction(const FTransform& Transform) override;

	virtual void BeginPlay() override;

	virtual void Tick(float DeltaSeconds) override;

	// How many of each are on the bench.
	int32 GetShownBoxes() const { return ShownBoxes; }

	int32 GetShownPlanks() const { return ShownPlanks; }

	int32 GetShownBars() const { return ShownBars; }

private:

	void Dress(const UNightConfig& From);

	void Show(int32 AmmoBoxes, int32 Material, int32 Safeguards);

	UPROPERTY(VisibleAnywhere, Category = "Night") TObjectPtr<UStaticMeshComponent> Bench;

	// What stops people and paths: the bench, not the panel above it.
	UPROPERTY(VisibleAnywhere, Category = "Night") TObjectPtr<UBoxComponent> Block;

	UPROPERTY(VisibleAnywhere, Category = "Night") TArray<TObjectPtr<UStaticMeshComponent>> Boxes;

	UPROPERTY(VisibleAnywhere, Category = "Night") TObjectPtr<UStaticMeshComponent> OpenBox;

	UPROPERTY(VisibleAnywhere, Category = "Night") TArray<TObjectPtr<UStaticMeshComponent>> Planks;

	UPROPERTY(VisibleAnywhere, Category = "Night") TArray<TObjectPtr<UStaticMeshComponent>> Bars;

	int32 ShownBoxes = 0;

	int32 ShownPlanks = 0;

	int32 ShownBars = 0;
};

// A steel leaf that slides open for people and stays shut for the horde.
UCLASS()
class NEVERGONE_API ANightDoor : public AActor
{
	GENERATED_BODY()

public:

	ANightDoor();

	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Night") float OpenDistance = 190.0f;

	virtual void OnConstruction(const FTransform& Transform) override;

	virtual void BeginPlay() override;

	// 0 shut to 1 open.
	float GetOpen() const { return Open; }

	const UStaticMeshComponent* GetLeaf() const { return Leaf; }

	// Keeps it that far open, for the screenshots. Negative gives it back.
	void Hold(float InOpen);

private:

	void Dress(const UNightConfig& From);

	// Leaf, bar and rollers where Open puts them.
	void Pose();

	// Whoever stands in the leaf's way along the inside wall steps out of it.
	void ClearTheWay(float DeltaSeconds);

	UPROPERTY(VisibleAnywhere, Category = "Night") TObjectPtr<UBoxComponent> NavBox;

	UPROPERTY(VisibleAnywhere, Category = "Night") TObjectPtr<UStaticMeshComponent> Frame;

	UPROPERTY(VisibleAnywhere, Category = "Night") TObjectPtr<UStaticMeshComponent> Leaf;

	UPROPERTY(VisibleAnywhere, Category = "Night") TArray<TObjectPtr<UStaticMeshComponent>> Rollers;

	UPROPERTY(VisibleAnywhere, Category = "Night") TObjectPtr<UStaticMeshComponent> Bar;

	float Open = 0.0f;

	float Held = -1.0f;
};
