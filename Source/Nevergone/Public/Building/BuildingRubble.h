// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Building/BuildingTypes.h"
#include "GameFramework/Actor.h"
#include "BuildingRubble.generated.h"

class UBuildingConfig;
class UDoorLeafNavComponent;
class UStaticMeshComponent;

// ---------------------------------------------------------------------------
// ABuildingRubble
//
// A passage that may fall in. It is there from the start, with nothing to see but
// the cracks UBuildingSubsystem puts over it, and its floor is marked in the
// paths. When it falls that floor is taken away from them, as an open leaf does
// with its own: nothing is built again.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API ABuildingRubble : public AActor
{
	GENERATED_BODY()

public:

	ABuildingRubble();

	// Before the paths are made.
	void SetUp(const UBuildingConfig& Config, const FBuildingCollapse& Plan);

	// What it will fill, in the world.
	FBox GetSpace() const;

	// Dust and wood giving. It has not fallen yet.
	void Warn() const;

	// Comes down and stays. At once, and in silence, for one that fell before.
	void Fall(bool bAtOnce);

	bool HasFallen() const { return bFallen; }

	virtual void Tick(float DeltaSeconds) override;

private:

	void Settle();

	UPROPERTY(VisibleAnywhere, Category = "Building") TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, Category = "Building") TObjectPtr<UDoorLeafNavComponent> Paths;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Rubble;

	UPROPERTY(Transient) TObjectPtr<const UBuildingConfig> Kit;

	float Width = 300.0f;
	float Falling = 0.0f;
	bool bFallen = false;
};
