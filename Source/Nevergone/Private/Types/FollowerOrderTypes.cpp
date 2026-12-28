// Copyright Xyzto Works

#include "Types/FollowerOrderTypes.h"

EFollowerCommandTarget FollowerOrderRules::PickTarget(const FAimHits& Hits)
{
	if (Hits.bFollower)
	{
		return EFollowerCommandTarget::Follower;
	}

	if (Hits.bOperable)
	{
		return Hits.bOperableReachable ? EFollowerCommandTarget::Operable : EFollowerCommandTarget::None;
	}

	if (Hits.bCoverReachable)
	{
		return EFollowerCommandTarget::Cover;
	}

	return Hits.bPointReachable ? EFollowerCommandTarget::Point : EFollowerCommandTarget::None;
}

int32 FollowerOrderRules::PickHidingSpot(TConstArrayView<FHidingSpot> Spots, float MaxPath, float MinDistanceToLeader,
	float MaxDistanceToLeader)
{
	// How much longer a walk the player's side is worth.
	constexpr float SideWorth = 150.0f;

	int32 Best = INDEX_NONE;

	float BestCost = 0.0f;

	for (int32 Index = 0; Index < Spots.Num(); ++Index)
	{
		const FHidingSpot& Spot = Spots[Index];

		if (Spot.bRuledOut || !Spot.PathLength.IsSet() || Spot.PathLength.GetValue() > MaxPath
			|| Spot.DistanceToLeader < MinDistanceToLeader || Spot.DistanceToLeader > MaxDistanceToLeader)
		{
			continue;
		}

		const float Cost = Spot.PathLength.GetValue() - Spot.LeaderFacing * SideWorth;

		if (Best == INDEX_NONE || Cost < BestCost)
		{
			Best = Index;
			BestCost = Cost;
		}
	}

	return Best;
}

int32 FollowerOrderRules::PickShortestPath(TConstArrayView<TOptional<float>> Lengths)
{
	int32 Best = INDEX_NONE;

	for (int32 Index = 0; Index < Lengths.Num(); ++Index)
	{
		if (Lengths[Index].IsSet() && (Best == INDEX_NONE || Lengths[Index].GetValue() < Lengths[Best].GetValue()))
		{
			Best = Index;
		}
	}

	return Best;
}

EFollowerAction FollowerOrderRules::PlanSwitch(bool bIsOn)
{
	return bIsOn ? EFollowerAction::SwitchOff : EFollowerAction::SwitchOn;
}

bool FollowerOrderRules::IsSwitchActionDone(bool bIsOn, EFollowerAction Action)
{
	switch (Action)
	{
	case EFollowerAction::SwitchOn:
		return bIsOn;

	case EFollowerAction::SwitchOff:
		return !bIsOn;

	default:
		return true;
	}
}

bool FollowerOrderRules::LeavesDoorShut(EFollowerAction Action)
{
	return Action == EFollowerAction::LatchDoor || Action == EFollowerAction::HoldDoor;
}

FollowerOrderRules::EStayReason FollowerOrderRules::ResolveStayReason(EFollowerAction Action, const FDoorOnWay& Door)
{
	if (Door.bLatched && Door.bOnLatchSide)
	{
		return EStayReason::Latch;
	}

	return Door.bOrderDoor && LeavesDoorShut(Action) ? EStayReason::OrderDoor : EStayReason::None;
}

bool FollowerOrderRules::ShouldFollowAfterOrder(EFollowerAction Action, TConstArrayView<FDoorOnWay> DoorsOnWay)
{
	// Nothing to do there, or holding a door: an order to wait.
	if (Action == EFollowerAction::None || Action == EFollowerAction::HoldDoor)
	{
		return false;
	}

	for (const FDoorOnWay& Door : DoorsOnWay)
	{
		if (ResolveStayReason(Action, Door) != EStayReason::None)
		{
			return false;
		}
	}

	return true;
}
