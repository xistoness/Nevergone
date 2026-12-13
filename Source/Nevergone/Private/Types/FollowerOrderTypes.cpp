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

	return Hits.bPointReachable ? EFollowerCommandTarget::Point : EFollowerCommandTarget::None;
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

FollowerOrderRules::EStayReason FollowerOrderRules::ResolveStayReason(const FDoorOnWay& Door)
{
	if (Door.bLatched && Door.bOnLatchSide)
	{
		return EStayReason::Latch;
	}

	return Door.bOrderDoor ? EStayReason::OrderDoor : EStayReason::None;
}

bool FollowerOrderRules::ShouldFollowAfterOrder(EFollowerAction Action, TConstArrayView<FDoorOnWay> DoorsOnWay)
{
	if (Action == EFollowerAction::None)
	{
		return false;
	}

	for (const FDoorOnWay& Door : DoorsOnWay)
	{
		if (ResolveStayReason(Door) != EStayReason::None)
		{
			return false;
		}
	}

	return true;
}
