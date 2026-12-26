// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Night/NightTypes.h"
#include "NightShelter.generated.h"

class ANightBarrier;
class ANightTurret;
class UBoxComponent;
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

// A steel leaf that slides open for people and stays shut for the horde.
UCLASS()
class NEVERGONE_API ANightDoor : public AActor
{
	GENERATED_BODY()

public:

	ANightDoor();

	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Night") float OpenDistance = 190.0f;

private:

	UPROPERTY(VisibleAnywhere, Category = "Night") TObjectPtr<UBoxComponent> NavBox;

	UPROPERTY(VisibleAnywhere, Category = "Night") TObjectPtr<UStaticMeshComponent> Leaf;

	float Open = 0.0f;
};
