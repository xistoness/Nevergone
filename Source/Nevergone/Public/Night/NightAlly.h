// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Night/NightNav.h"
#include "Night/NightRules.h"
#include "Night/NightTypes.h"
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

namespace NightOrders
{
	// What the crosshair means: a zombie to focus, a charge to set off, a
	// damaged barrier to repair or a post to man. The nearest to the centre.
	NEVERGONE_API FNightOrderTarget Pick(const ANightGameMode& Mode, const FVector& Origin, const FVector& Direction);

	// Gives it to the able person nearest to the target who is not Player.
	// Null when nobody can.
	NEVERGONE_API UNightSurvivorComponent* Give(ANightGameMode& Mode, const FNightOrderTarget& Target, const UNightSurvivorComponent* Player);
}

// ---------------------------------------------------------------------------
// UNightAllyComponent
//
// The mind of whoever the player is not controlling. Without orders it stays
// at its post, shoots what threatens it, and falls back when the post is lost.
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

	void ClearOrder();

	ENightOrder GetOrder() const { return Order.Kind; }

	const FNightOrderTarget& GetOrderTarget() const { return Order; }

	static UNightAllyComponent* Of(const UNightSurvivorComponent* Person);

	// Called when the player lets this body go: the free post it is standing
	// at becomes its own.
	void SettleAt();

private:

	// Moves towards a point. True once there.
	bool WalkTo(const FVector& Goal, float Within);

	void UpdatePost(float DeltaTime);

	// The order's own work. True while it keeps the hands or the feet busy.
	bool UpdateOrder(float DeltaTime);

	void UpdateFight(float DeltaTime);

	ANightZombie* PickTarget() const;

	bool CanHit(const ANightZombie& Zombie) const;

	void SetSprint(bool bOn);

	ANightGameMode* GetMode() const;

	UPROPERTY(Transient) TObjectPtr<UNightSurvivorComponent> Person;

	FNightOrderTarget Order;

	TWeakObjectPtr<ANightZombie> Target;

	FNightMover Mover;

	float OrderTime = 0.0f;

	// Since it started looking at the current target.
	// Since the boards of its post fell.
	float SinceLost = 0.0f;

	float OnTarget = 0.0f;

	// How often it pulls, slower than the weapon allows.
	FNightCadence Pull;

	float ThinkIn = 0.0f;

	bool bSprinting = false;

	// It was driving the body on the last tick.
	bool bInCharge = false;
};
