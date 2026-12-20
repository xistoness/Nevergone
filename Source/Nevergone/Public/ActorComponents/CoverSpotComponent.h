// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Types/CoverRules.h"
#include "CoverSpotComponent.generated.h"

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
};
