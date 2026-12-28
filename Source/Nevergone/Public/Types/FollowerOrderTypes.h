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

	// A wall or a counter to hide against: go there, take cover and wait.
	Cover,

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
	// HoldDoor leaves it closed with the follower holding it shut there, and
	// ends in waiting, not in following.
	LatchDoor,
	UnlatchDoor,
	HoldDoor,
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

	// Which way the cover is from Location. Zero when the order is not to take
	// cover.
	FVector CoverDirection = FVector::ZeroVector;

	bool TakesCover() const { return !CoverDirection.IsZero(); }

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

		// The surface hit is cover, and the follower can walk up to it.
		bool bCoverReachable = false;

		// The surface hit projects to a navmesh point the follower can walk to.
		bool bPointReachable = false;
	};

	// The follower wins over what is behind it, and an operable over the
	// floor next to it. An operable out of reach is no target at all, never
	// a point beside it.
	NEVERGONE_API EFollowerCommandTarget PickTarget(const FAimHits& Hits);

	// A cover the follower could hide at while the player is in one.
	struct FHidingSpot
	{
		// The walk there. Unset when there is no way.
		TOptional<float> PathLength;

		// From the player's body.
		float DistanceToLeader = 0.0f;

		// 1 when it hides from the same side as the player's cover, -1 when it
		// is open to it.
		float LeaderFacing = 0.0f;

		// Somebody stands there, or the follower tried and could not get there.
		bool bRuledOut = false;
	};

	// Index of the spot to hide at: the shortest walk, with a preference for
	// the side the player hides on. Never the player's own place, nor one
	// too far to walk or too far from the player to be hiding with them.
	// INDEX_NONE when there is none.
	NEVERGONE_API int32 PickHidingSpot(TConstArrayView<FHidingSpot> Spots, float MaxPath, float MinDistanceToLeader,
		float MaxDistanceToLeader);

	// Index of the shortest path, or INDEX_NONE when every one is unset:
	// a way that does not exist.
	NEVERGONE_API int32 PickShortestPath(TConstArrayView<TOptional<float>> Lengths);

	// What an order to a device asks for: the other state.
	NEVERGONE_API EFollowerAction PlanSwitch(bool bIsOn);

	// Whether the device already is as the order wants it. True too for an
	// action that is not about a device.
	NEVERGONE_API bool IsSwitchActionDone(bool bIsOn, EFollowerAction Action);

	// A shut door (closed, latched or locked) on the follower's way back to
	// the player, as it stands when an order is over.
	struct FDoorOnWay
	{
		// The door the order was about.
		bool bOrderDoor = false;

		bool bLatched = false;

		// The way comes to it from the latch side.
		bool bOnLatchSide = false;
	};

	// Whether Action leaves the order's door shut on purpose: the door the
	// order was about, when it is on the way back, then keeps the follower
	// from opening it again. Taking the latch off does not: the follower goes
	// back to following and opens that door like any other.
	NEVERGONE_API bool LeavesDoorShut(EFollowerAction Action);

	// Why a door on the way keeps the follower where it is.
	enum class EStayReason : uint8
	{
		// It does not: the follower goes through it, or waits at it.
		None,

		// Following would take a latch off.
		Latch,

		// Following would open again the door the order left shut.
		OrderDoor,
	};

	// Action is the order that was carried out (or tried): the same shut door
	// keeps the follower after some actions and not after others.
	NEVERGONE_API EStayReason ResolveStayReason(EFollowerAction Action, const FDoorOnWay& Door);

	// Whether the follower goes back to following once an order is over, done
	// or not. Only an order with something to do there does: one with nothing
	// but to be there is an order to wait, and so is holding a door. Nor when
	// a door on the way to the player has a reason to keep it
	// (ResolveStayReason).
	NEVERGONE_API bool ShouldFollowAfterOrder(EFollowerAction Action, TConstArrayView<FDoorOnWay> DoorsOnWay);
}
