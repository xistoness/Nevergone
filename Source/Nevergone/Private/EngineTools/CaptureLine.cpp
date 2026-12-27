// Copyright Xyzto Works

#include "EngineTools/CaptureLine.h"

#include "Actors/Door.h"
#include "EngineTools/CollisionChannels.h"

#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"

namespace
{
	// Hits on the line that are not scenery (a closed door's box, a ragdoll)
	// skipped before the line is taken as free.
	constexpr int32 MaxSkippedHits = 8;
}

ECaptureLineBlock CaptureLine::FindBlock(const AActor* From, const AActor* To, const AActor*& OutBlocker)
{
	OutBlocker = nullptr;

	const UWorld* World = From ? From->GetWorld() : nullptr;

	if (!World || !To)
	{
		return ECaptureLineBlock::None;
	}

	// Capsule centre to capsule centre, about 96 cm off the floor: furniture
	// lower than that is reached over, walls and door frames are not.
	const FVector Start = From->GetActorLocation();

	const FVector End = To->GetActorLocation();

	if (const ADoor* Door = ADoor::FindClosedDoorBetween(World, Start, End))
	{
		OutBlocker = Door;

		return CaptureRules::ResolveLineBlock(/*bClosedDoorBetween=*/true, /*bSolidLeafBetween=*/false, /*bSceneryBetween=*/false);
	}

	// The leaf of an open door blocks no channel the trace below could use, so
	// it is asked by itself.
	if (const ADoor* Door = ADoor::FindSolidLeafBetween(World, Start, End))
	{
		OutBlocker = Door;

		return CaptureRules::ResolveLineBlock(/*bClosedDoorBetween=*/false, /*bSolidLeafBetween=*/true, /*bSceneryBetween=*/false);
	}

	// Never the visibility channel: a swinging leaf blocks it. Noise occlusion
	// is blocked by walls and ignored by the leaf, knockable props,
	// characters and ragdolls. Whatever else still stops the trace without
	// being scenery (a closed door's box, a body with custom collision) is
	// skipped and the trace repeated.
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ExplorationCaptureLine), false);
	Params.AddIgnoredActor(From);
	Params.AddIgnoredActor(To);

	bool bSceneryBetween = false;

	FHitResult Hit;

	for (int32 Skipped = 0; Skipped < MaxSkippedHits; ++Skipped)
	{
		if (!World->LineTraceSingleByChannel(Hit, Start, End, NevergoneCollision::NoiseOcclusion, Params))
		{
			break;
		}

		const UPrimitiveComponent* HitComponent = Hit.GetComponent();

		if (!HitComponent)
		{
			break;
		}

		const bool bPartOfDoor = Cast<ADoor>(Hit.GetActor()) != nullptr;

		if (CaptureRules::IsSceneryHit(HitComponent->GetCollisionObjectType(), bPartOfDoor))
		{
			bSceneryBetween = true;

			OutBlocker = Hit.GetActor();

			break;
		}

		Params.AddIgnoredComponent(HitComponent);
	}

	return CaptureRules::ResolveLineBlock(/*bClosedDoorBetween=*/false, /*bSolidLeafBetween=*/false, bSceneryBetween);
}
