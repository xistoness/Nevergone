// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"

class AActor;

// What the command aim is pointing at.
enum class EFollowerCommandTarget : uint8
{
	// Nothing an order can be given on: releasing does nothing.
	None,

	// A point of the navmesh: go there and wait.
	Point,

	// Something the follower knows how to use: go and use it.
	Operable,

	// The follower: follow again.
	Follower,
};

// What an order asks of an operable. Settled when the order is given and
// carried with it: the state may change while the follower walks there.
enum class EFollowerAction : uint8
{
	// Nothing to do there but wait.
	None,

	// A device.
	SwitchOn,
	SwitchOff,

	// A door. LatchDoor leaves it closed with the latch on, closing it first.
	CloseDoor,
	LatchDoor,
	UnlatchDoor,
};

// ---------------------------------------------------------------------------
// FFollowerOrder
//
// One order given to a follower. Calling the follower back is not an order:
// it is a change of state (AExcursionSurvivorNPC::FollowAgain).
// ---------------------------------------------------------------------------
struct FFollowerOrder
{
	// Go to Location and wait, or go to OperableActor and do Action there.
	bool bOperate = false;

	// The point to go to. Unused when bOperate: the use point is asked again
	// when the follower starts walking.
	FVector Location = FVector::ZeroVector;

	// An IFollowerOperable.
	TWeakObjectPtr<AActor> OperableActor;

	// What to do to OperableActor, as it stood when the order was given.
	EFollowerAction Action = EFollowerAction::None;

	// The player's stance when the order was given, kept until it is done.
	bool bCrouched = false;

	bool bSprinting = false;
};

// ---------------------------------------------------------------------------
// FollowerOrderRules
//
// The pure part of the follower's orders, with no world access so it can be
// tested on its own. What an order does to a door is in DoorRules.
// ---------------------------------------------------------------------------
namespace FollowerOrderRules
{
	// What the aim has in front of it, nearest first along the ray.
	struct FAimHits
	{
		bool bFollower = false;

		// Something the follower can use in its current state. One it cannot
		// is scenery, and never sets this.
		bool bOperable = false;

		// The follower can walk to the operable's use point.
		bool bOperableReachable = false;

		// The surface hit projects to a navmesh point the follower can walk to.
		bool bPointReachable = false;
	};

	// The follower wins over what is behind it, and an operable over the
	// floor next to it. An operable out of reach is no target at all, never
	// a point beside it.
	NEVERGONE_API EFollowerCommandTarget PickTarget(const FAimHits& Hits);

	// Index of the shortest path, or INDEX_NONE when every one is unset:
	// a way that does not exist.
	NEVERGONE_API int32 PickShortestPath(TConstArrayView<TOptional<float>> Lengths);

	// What an order to a device asks for: the other state.
	NEVERGONE_API EFollowerAction PlanSwitch(bool bIsOn);

	// Whether the device already is as the order wants it. True too for an
	// action that is not about a device.
	NEVERGONE_API bool IsSwitchActionDone(bool bIsOn, EFollowerAction Action);

	// Whether the follower goes back to following once an order is over, done
	// or not. Only an order with something to do there does: one with nothing
	// but to be there is an order to wait. Nor when following would undo it
	// (bWouldUndoOrder).
	NEVERGONE_API bool ShouldFollowAfterOrder(EFollowerAction Action, bool bWouldUndoOrder);
}
