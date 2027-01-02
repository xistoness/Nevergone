// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Night/NightNav.h"
#include "Night/NightRules.h"
#include "Night/NightTypes.h"
#include "Weapons/WeaponRules.h"
#include "NightAlly.generated.h"

class ANightBarrier;
class ANightGameMode;
class ANightPost;
class ANightZombie;
class UNightSurvivorComponent;

// Something the player pointed at, and what pointing at it means.
struct NEVERGONE_API FNightOrderTarget
{
	ENightOrder Kind = ENightOrder::None;

	TWeakObjectPtr<AActor> Actor;

	FVector Point = FVector::ZeroVector;

	bool IsValid() const { return Kind != ENightOrder::None && Actor.IsValid(); }
};

// An order that is over, for the player to be told.
struct FNightOrderNotice
{
	static constexpr float Seconds = 2.2f;

	FNightOrderTarget Order;

	// Null when nobody ever took it.
	TWeakObjectPtr<UNightSurvivorComponent> Who;

	ENightOrderEnd End = ENightOrderEnd::Done;

	float Age = 0.0f;
};

namespace NightOrders
{
	// What the crosshair means: a zombie to focus, a charge to set off, a
	// damaged barrier to repair or a post to man. The nearest to the centre.
	NEVERGONE_API FNightOrderTarget Pick(const ANightGameMode& Mode, const FVector& Origin, const FVector& Direction);

	// The able person nearest to the target who is not Player: who would do it.
	NEVERGONE_API UNightSurvivorComponent* FindExecutor(const ANightGameMode& Mode, const FNightOrderTarget& Target, const UNightSurvivorComponent* Player);

	// Whether the depot has what the order takes.
	NEVERGONE_API bool HasMaterialFor(const ANightGameMode& Mode, const FNightOrderTarget& Target);

	// Gives it to its executor. Null when nobody can, or there is no material.
	NEVERGONE_API UNightSurvivorComponent* Give(ANightGameMode& Mode, const FNightOrderTarget& Target, const UNightSurvivorComponent* Player);
}

// ---------------------------------------------------------------------------
// UNightAllyComponent
//
// The mind of whoever the player is not controlling. Without orders it holds
// its post: moves between spots behind the boards, shoots what threatens it,
// steps away from what could grab it or strike it, and falls back when the post
// is lost. On patrol it goes from post to post instead. It never repairs, nor
// fetches a safeguard, by itself.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API UNightAllyComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UNightAllyComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	void Setup(UNightSurvivorComponent* InPerson);

	void TakeOrder(const FNightOrderTarget& Target);

	void EndOrder(ENightOrderEnd End);

	ENightOrder GetOrder() const { return Order.Kind; }

	const FNightOrderTarget& GetOrderTarget() const { return Order; }

	static UNightAllyComponent* Of(const UNightSurvivorComponent* Person);

	// Called when the player lets this body go: the free post it is standing
	// at becomes its own.
	void SettleAt();

private:

	// Moves towards a point, at a run when it is far or bHurry. True once there.
	bool WalkTo(const FVector& Goal, float Within, bool bHurry = false);

	// Picks where in its post to fight from, now and then.
	void UpdateSpot(float DeltaTime);

	// A zombie about to have it, or a leaper coming down on it.
	bool IsInDanger() const;

	FNightSpot Look(const FVector& Feet, const ANightZombie* Threat) const;

	// For the report: off its post, or not getting anywhere.
	void Watch(float DeltaTime);

	void UpdatePost(float DeltaTime);

	// With no post of its own: to wherever the pressure is, or to whoever
	// needs a clear shot at what holds them.
	void UpdatePatrol(float DeltaTime);

	// Out from under a Brute's blow. True while that is all it does.
	bool UpdateEscape(float DeltaTime);

	// The post whose ground it fights from: its own, or the one it patrols.
	ANightPost* GetGround() const;

	// The order's own work. True while it keeps the hands or the feet busy.
	bool UpdateOrder(float DeltaTime);

	void UpdateFight(float DeltaTime);

	// What matters most to it now; with bInSight, among what it can hit.
	ANightZombie* PickTarget(bool bInSight) const;

	bool CanHit(const ANightZombie& Zombie) const;

	// Whether the belt is for this one: not for a lone Common far away.
	bool IsWorthTheBelt(const ANightZombie& Zombie) const;

	// For the report: how long the fixed gun holds its fire with a shot to take.
	void WatchGun(float DeltaTime);

	void SetSprint(bool bOn);

	ANightGameMode* GetMode() const;

	UPROPERTY(Transient) TObjectPtr<UNightSurvivorComponent> Person;

	FNightOrderTarget Order;

	TWeakObjectPtr<ANightZombie> Target;

	FNightMover Mover;

	// Where it stands, off the post's own point, in the post's axes.
	FVector Spot = FVector::ZeroVector;

	float SpotTime = 0.0f;

	float LookIn = 0.0f;

	bool bDanger = false;

	bool bWalking = false;

	// Where it steps to, and how long until it looks for another way.
	FVector Escape = FVector::ZeroVector;

	float EscapeIn = 0.0f;

	bool bEscaping = false;

	TWeakObjectPtr<ANightPost> Patrolled;

	// How long it has been at the post it patrols, and until it looks again.
	float PatrolTime = 0.0f;

	float PatrolIn = 0.0f;

	float Away = 0.0f;

	float Stuck = 0.0f;

	FVector StuckAt = FVector::ZeroVector;

	TWeakObjectPtr<ANightPost> SpotOf;

	float OrderTime = 0.0f;

	// How long the last walk has had nowhere to go through.
	float NoPath = 0.0f;

	// Since the boards of its post fell.
	float SinceLost = 0.0f;

	// Since it went from nobody to shoot at to somebody, whoever it is now.
	float Engaged = 0.0f;

	// How often it pulls, slower than the weapon allows.
	FWeaponCadence Pull;

	float ThinkIn = 0.0f;

	// How long the fixed gun has been silent with a shot to take. Below zero
	// while the first one has just come up.
	float GunSilence = 0.0f;

	bool bGunHasShot = false;

	float GunLookIn = 0.0f;

	bool bSprinting = false;

	// It was driving the body on the last tick.
	bool bInCharge = false;
};
