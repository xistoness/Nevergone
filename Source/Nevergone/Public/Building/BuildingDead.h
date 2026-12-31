// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BuildingDead.generated.h"

struct FBuildingPose;
class USkeletalMeshComponent;

// ---------------------------------------------------------------------------
// ABuildingDead
//
// A zombie that lies in the building and never gets up. It stops nobody, thinks
// nothing and does not breathe: that is how it is told from the one that will
// (EExplorationEnemyState::Lying).
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API ABuildingDead : public AActor
{
	GENERATED_BODY()

public:

	ABuildingDead();

	// Looks like the zombie of that body, in that pose, with its middle over the actor.
	void SetUp(const USkeletalMeshComponent& Of, const FBuildingPose& Pose);

	const USkeletalMeshComponent* GetBody() const { return Body; }

private:

	UPROPERTY(VisibleAnywhere, Category = "Components") TObjectPtr<USkeletalMeshComponent> Body;
};
