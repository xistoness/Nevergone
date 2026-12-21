// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Types/CoverRules.h"
#include "CoverSpotComponent.generated.h"

// A gap in a cover to look through without showing anything: between two
// boards, by the hinge of an open door.
USTRUCT(BlueprintType)
struct FCoverSlit
{
	GENERATED_BODY()

	// Its centre, in the actor's space. The height does not matter.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cover")
	FVector LocalPosition = FVector::ZeroVector;

	// How wide it is, along the cover.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cover", meta = (ClampMin = "0.0", Units = "cm"))
	float Width = 10.0f;
};

// ---------------------------------------------------------------------------
// UCoverSpotComponent
//
// Optional marking for an actor in the world. Walls and fixed obstacles are
// cover by their geometry alone, height included, and need no marking: this
// is for what the geometry cannot settle.
//
//  - A forced height, for furniture that reads wrong.
//  - An exclusion: there is no cover here.
//  - Counting as cover at all, for what the detection does not look at: a
//    knockable prop's mesh is a PhysicsBody, which the detection skips.
//  - Slits to peek through. An open door places its own at the hinge.
//
// The names are apart on purpose: this one marks the world, while
// UExcursionCoverComponent belongs to the character that takes cover.
// ---------------------------------------------------------------------------
UCLASS(ClassGroup = (Excursion), meta = (BlueprintSpawnableComponent))
class NEVERGONE_API UCoverSpotComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UCoverSpotComponent();

	// The marking on Actor, or null when it has none.
	static const UCoverSpotComponent* Find(const AActor* Actor);

	ECoverHeightOverride GetHeightOverride() const { return HeightOverride; }

	bool IsExcluded() const { return bExcluded; }

	bool CountsAsCover() const { return bCountsAsCover; }

	const TArray<FCoverSlit>& GetSlits() const { return Slits; }

	FVector GetSlitLocation(const FCoverSlit& Slit) const;

	// For an actor that knows where its own slits are.
	void SetSlits(const TArray<FCoverSlit>& NewSlits) { Slits = NewSlits; }

protected:

	// Automatic lets the geometry decide, Low or High forces the height.
	UPROPERTY(EditAnywhere, Category = "Cover")
	ECoverHeightOverride HeightOverride = ECoverHeightOverride::Automatic;

	// No cover here: the survivor cannot take cover against this actor.
	UPROPERTY(EditAnywhere, Category = "Cover")
	bool bExcluded = false;

	// The actor counts as cover even when its collision is not a world static
	// or dynamic object (a knockable prop, for one).
	UPROPERTY(EditAnywhere, Category = "Cover")
	bool bCountsAsCover = false;

	// The slits the survivor can peek through while leaning on this actor.
	UPROPERTY(EditAnywhere, Category = "Cover")
	TArray<FCoverSlit> Slits;
};
