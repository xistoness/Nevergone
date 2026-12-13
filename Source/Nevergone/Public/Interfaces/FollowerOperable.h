// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Types/FollowerOrderTypes.h"
#include "FollowerOperable.generated.h"

class APawn;

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UFollowerOperable : public UInterface
{
	GENERATED_BODY()
};

// ---------------------------------------------------------------------------
// IFollowerOperable
//
// Something the player can order a follower to go and work (ADoor,
// AExcursionDevice). The actor decides who may use it, where they stand and
// what using it does; AExcursionSurvivorController only walks there and
// calls OperateAsFollower. What it does is decided when the order is given
// (PlanFollowerAction), not on arrival.
//
// Separate from IInteractable: what a follower does at a door is not what
// the player's interact does, and most interactables are nothing a follower
// can use.
// ---------------------------------------------------------------------------
class NEVERGONE_API IFollowerOperable
{
	GENERATED_BODY()

public:

	// Whether Follower could use this in its current state, wherever it
	// stands. False makes the command aim see an ordinary piece of scenery.
	virtual bool CanFollowerOperate(const APawn* Follower) const = 0;

	// Where Follower stands to use it. Only a point it can walk to: false
	// when there is none.
	virtual bool GetFollowerUsePoint(const APawn* Follower, FVector& OutPoint) const = 0;

	// What an order given now asks of this.
	virtual EFollowerAction PlanFollowerAction(const APawn* Follower) const = 0;

	// Follower is at the use point and does what the order asked. Nothing
	// when it is done already.
	virtual void OperateAsFollower(APawn* Follower, EFollowerAction Action) = 0;
};
