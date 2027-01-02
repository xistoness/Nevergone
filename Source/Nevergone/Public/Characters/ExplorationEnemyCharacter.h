// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Types/ExplorationEnemyTypes.h"
#include "ExplorationEnemyCharacter.generated.h"

class ADoor;
class UExplorationEnemyDefinition;
class UExplorationEnemySignalComponent;

DECLARE_MULTICAST_DELEGATE_TwoParams(FOnExplorationEnemyStateChanged,
	EExplorationEnemyState /*OldState*/, EExplorationEnemyState /*NewState*/);

DECLARE_MULTICAST_DELEGATE_TwoParams(FOnExplorationEnemyDoorSignal,
	EExplorationEnemySignalMoment /*Moment*/, ADoor* /*Door*/);

DECLARE_MULTICAST_DELEGATE_OneParam(FOnExplorationEnemyEatingChanged, bool /*bEating*/);

DECLARE_MULTICAST_DELEGATE(FOnExplorationEnemyRising);

// ---------------------------------------------------------------------------
// AExplorationEnemyCharacter
//
// The body of a daytime enemy. Holds no decision logic: it applies its
// UExplorationEnemyDefinition, resolves one visual variant, exposes its
// behaviour state, and answers proximity questions. All decisions belong to
// AExplorationEnemyController; turning state changes into animation and sound
// belongs to UExplorationEnemySignalComponent.
//
// Deliberately derives from ACharacter and NOT from ACharacterBase: that class
// carries a spring arm and camera, the exploration mode and the attributes,
// which a daytime enemy never uses.
//
// Usage:
//  1. Create a Blueprint subclass (art only, no logic).
//  2. Assign a UExplorationEnemyDefinition.
//  3. For Route patrol, fill PatrolWaypoints on the placed instance.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API AExplorationEnemyCharacter : public ACharacter
{
	GENERATED_BODY()

public:

	AExplorationEnemyCharacter();

	// Broadcast whenever the controller moves this enemy between states.
	// The encounter flow listens for the transition into Catch.
	FOnExplorationEnemyStateChanged OnStateChanged;

	// Broadcast when the controller knocks at a door or breaks it. Played by
	// UExplorationEnemySignalComponent, like the state signals.
	FOnExplorationEnemyDoorSignal OnDoorSignal;

	// Moment is DoorKnock or DoorBreak.
	void AnnounceDoorSignal(EExplorationEnemySignalMoment Moment, ADoor* Door);

	// --- Definition ---

	UExplorationEnemyDefinition* GetDefinition() const { return Definition; }

	// --- Behaviour state ---

	EExplorationEnemyState GetBehaviorState() const { return BehaviorState; }

	// Sets the state, applies the matching movement speed, and broadcasts.
	// No-op when the state is unchanged.
	void SetBehaviorState(EExplorationEnemyState NewState);

	// Eating a scent bait: the part of Baited spent at the bait. Owned here
	// like the state, so the AnimInstance and the signals read it.
	bool IsEating() const { return bEating; }

	// Sets the flag and broadcasts OnEatingChanged. No-op when unchanged.
	void SetEating(bool bInEating);

	// Played by UExplorationEnemySignalComponent: the eat loop.
	FOnExplorationEnemyEatingChanged OnEatingChanged;

	// --- Lying ---

	// For one placed by code, before it begins play: starts on the floor
	// (EExplorationEnemyState::Lying).
	void SetLying(const FExplorationLying& How);

	bool StartsLying() const { return bStartsLying; }

	// For one placed by code, before it begins play: killed in a visit before. It
	// lies there, and nobody drives it.
	void SetCorpse(const FExplorationLying& How);

	const FExplorationLying& GetLying() const { return Lying; }

	// Where the body is seen while it lies.
	FVector GetLyingLocation() const;

	// Something woke it: starts getting up. Returns the seconds it takes.
	float Rise();

	// Played by UExplorationEnemySignalComponent: it stops breathing like the
	// sleeping and gets up.
	FOnExplorationEnemyRising OnRising;

	// --- Queries used by the controller ---

	// Location the actor occupied on spawn. Anchor for Stationary and Wander,
	// and the point a giving-up enemy returns to.
	const FVector& GetHomeLocation() const { return HomeLocation; }

	// The round it walks, in order; after the last stop comes the first.
	const TArray<FExplorationRoundStop>& GetRound() const { return Round; }

	// For one placed by code, before it begins play: walks this round, or guards
	// where it stands when there is none, whatever its type does.
	void SetRound(const TArray<FExplorationRoundStop>& Stops);

	// Walks about around that place from now on, whatever its type does.
	void SetWandering(const FVector& Centre);

	// --- Shot at ---

	// The straight line meets it, and how far along.
	bool TraceShot(const FVector& Origin, const FVector& Direction, float Length, float& OutDistance, bool& bOutHead) const;

	void TakeShot(float Damage, bool bHead);

	float GetHealth() const { return Health; }

	// Another place to guard from now on. It has to be put there, or walks to it.
	void SetPost(const FVector& Location);

	// Effective patrol mode, downgraded to Stationary when Route is configured
	// without at least two usable waypoints.
	EExplorationPatrolMode GetEffectivePatrolMode() const;

	float GetCatchDistance() const;

	// Horizontal distance check against CatchDistance. Horizontal on purpose:
	// a survivor one floor up is not caught, and a capsule height difference
	// on a ramp should not block a catch that visually happened.
	bool IsWithinCatchDistance(const AActor* Target) const;

protected:

	virtual void PostInitializeComponents() override;
	virtual void BeginPlay() override;

	// The enemy type. Every tuning value comes from here.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy")
	TObjectPtr<UExplorationEnemyDefinition> Definition = nullptr;

	// Ordered patrol route, authored per placed instance. Only read when the
	// definition uses EExplorationPatrolMode::Route.
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Enemy|Patrol")
	TArray<TObjectPtr<AActor>> PatrolWaypoints;

	// Plays the montage and sound of each state change.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy")
	TObjectPtr<UExplorationEnemySignalComponent> SignalComponent = nullptr;

private:

	// Applies collision, movement and visuals from the definition.
	void ApplyDefinition();

	// Loads and applies one variant. Soft references are resolved synchronously
	// here: this runs once per actor at spawn, and an async load would leave
	// the enemy invisible for the first frames of an excursion.
	void ApplyVisualVariant();

	// Resolves which variant this actor uses.
	//
	// Derived from the actor's FName rather than randomised, so the same enemy
	// keeps the same body across save/load and PIE sessions — a runtime
	// FMath::RandRange would reshuffle every zombie on every load. Level-placed
	// actors have an FName serialised in the level asset, which is exactly the
	// P0 case. When procedural buildings arrive (P3) enemies will be spawned at
	// runtime and their names stop being stable: the seed must move to a value
	// persisted through USaveableComponent at that point.
	int32 ResolveVisualVariantIndex(int32 VariantCount) const;

	EExplorationEnemyState BehaviorState = EExplorationEnemyState::Idle;

	bool bEating = false;

	TArray<FExplorationRoundStop> Round;

	bool bRoundGiven = false;

	bool bWandering = false;

	float Health = 0.0f;

	UPROPERTY(Transient)
	FExplorationLying Lying;

	bool bStartsLying = false;

	FVector HomeLocation = FVector::ZeroVector;

	int32 ActiveVisualVariantIndex = INDEX_NONE;
};