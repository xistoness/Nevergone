// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Types/FollowerOrderTypes.h"
#include "ExcursionCommandComponent.generated.h"

class ACharacter;
class AExcursionSurvivorNPC;
class UExcursionThrowComponent;
class UStaticMesh;
class UStaticMeshComponent;

// ---------------------------------------------------------------------------
// UExcursionCommandComponent
//
// Ordering the follower around during an excursion. Holding the input aims
// in a straight line from the camera, with the survivor turned like when
// aiming a throw, and a marker shows what the order would be given on.
// Releasing gives it:
//   - the follower itself: it follows again;
//   - something it knows how to use (IFollowerOperable): it goes there, uses
//     it and follows again (waits when there is nothing to do to it);
//   - anywhere else: it goes to the navmesh point below the aim and waits.
// Without a marker there is nothing to order and releasing does nothing.
// Only what the follower can walk to is a target, so the marker never
// promises a place it will not reach.
//
// Does nothing without a recruited follower.
//
// Driven by UExplorationModeComponent, which also keeps this aim, the throw
// aim and the tool ring from being open together. The follower's side of an
// order is in AExcursionSurvivorController.
//
// The marker component is created on the first aim, not on every
// ACharacterBase that carries this component.
// ---------------------------------------------------------------------------
UCLASS(ClassGroup = (Excursion), meta = (BlueprintSpawnableComponent))
class NEVERGONE_API UExcursionCommandComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UExcursionCommandComponent();

	// Starts aiming. Does nothing without a recruited follower.
	void BeginAim();

	// Gives the order on what is aimed at. Does nothing when not aiming.
	void ReleaseAim();

	// Stops aiming without an order (a screen opened, the mode ended).
	void CancelAim();

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Excursion|Command")
	bool IsAiming() const { return bAiming; }

protected:

	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// How far from the survivor an order can be given.
	UPROPERTY(EditDefaultsOnly, Category = "Command", meta = (ClampMin = "0.0", Units = "cm"))
	float MaxCommandDistance = 2500.0f;

	// How far from the aimed surface the navmesh point may be.
	UPROPERTY(EditDefaultsOnly, Category = "Command", meta = (ClampMin = "0.0"))
	FVector PointSearchExtent = FVector(50.0f, 50.0f, 100.0f);

	// Drawn on what is aimed at, lying on the surface. Without one, the
	// throw's landing marker is used.
	UPROPERTY(EditDefaultsOnly, Category = "Command")
	TObjectPtr<UStaticMesh> MarkerMesh = nullptr;

private:

	// What the order would be given on right now.
	struct FAimTarget
	{
		EFollowerCommandTarget Kind = EFollowerCommandTarget::None;

		// Set for Operable.
		TWeakObjectPtr<AActor> OperableActor;

		// The navmesh point, set for Point.
		FVector Location = FVector::ZeroVector;

		// Which way the cover is from Location. Zero for anything else.
		FVector CoverDirection = FVector::ZeroVector;

		FVector MarkerLocation = FVector::ZeroVector;

		FVector MarkerNormal = FVector::UpVector;
	};

	FAimTarget FindTarget(const AExcursionSurvivorNPC& Follower) const;

	// The cover the follower would take at the surface pointed at. False when
	// it is none, or out of its reach.
	bool FindCoverSpot(const AExcursionSurvivorNPC& Follower, const FHitResult& Surface, const FVector& Aim,
		struct FCoverSpot& OutSpot) const;

	// The first thing on the interact channel between Start and End that the
	// player sees: trigger volumes around an interactable (the door's
	// sphere) are looked through. Null actor when there is none.
	FHitResult TraceInteractable(const FVector& Start, const FVector& End, const AExcursionSurvivorNPC& Follower) const;

	void UpdateMarker();

	void StopAiming();

	void EnsureMarkerComponent();

	// The recruited follower the orders go to, the nearest when there is
	// more than one. Null when nobody was recruited.
	AExcursionSurvivorNPC* FindFollower() const;

	UExcursionThrowComponent* GetThrowComponent() const;

	ACharacter* GetCharacter() const;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Marker = nullptr;

	TWeakObjectPtr<AExcursionSurvivorNPC> AimedFollower;

	bool bAiming = false;
};
