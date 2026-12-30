// Copyright Xyzto Works

#include "Types/DoorTypes.h"

namespace DoorKnockConstants
{
	// A zero interval would knock every frame.
	static constexpr float MinKnockIntervalSeconds = 0.1f;
}

FDoorKnock::FStep FDoorKnock::Advance(float DeltaSeconds, float KnockIntervalSeconds, float BreakSeconds)
{
	FStep Step;

	if (!bStarted)
	{
		bStarted = true;
		ElapsedSeconds = 0.0f;
		NextKnockAtSeconds = 0.0f;
	}

	ElapsedSeconds += FMath::Max(DeltaSeconds, 0.0f);

	if (ElapsedSeconds >= BreakSeconds)
	{
		Step.bBreak = true;

		return Step;
	}

	if (ElapsedSeconds >= NextKnockAtSeconds)
	{
		Step.bKnock = true;

		const float Interval = FMath::Max(KnockIntervalSeconds, DoorKnockConstants::MinKnockIntervalSeconds);

		// Keeps the rhythm; a long frame plays one knock, not several.
		NextKnockAtSeconds += Interval;

		if (NextKnockAtSeconds <= ElapsedSeconds)
		{
			NextKnockAtSeconds = ElapsedSeconds + Interval;
		}
	}

	return Step;
}

void FDoorKnock::Reset()
{
	ElapsedSeconds = 0.0f;
	NextKnockAtSeconds = 0.0f;
	bStarted = false;
}

EDoorAgentPassage DoorRules::ResolveAgentPassage(EDoorState State, bool bCanUnlatch)
{
	switch (State)
	{
	case EDoorState::Open:
	case EDoorState::Broken:
		return EDoorAgentPassage::Pass;

	case EDoorState::Closed:
		return EDoorAgentPassage::OpenFirst;

	case EDoorState::Latched:
		// Opens only for who can take the latch off: an enemy knocks, anyone
		// else waits.
		return bCanUnlatch ? EDoorAgentPassage::OpenFirst : EDoorAgentPassage::Barred;

	case EDoorState::Held:
		// Nobody takes a hold off: an enemy knocks, anyone else waits.
		return EDoorAgentPassage::Barred;

	case EDoorState::Locked:
	default:
		// A locked key door is a wall for AI: agents never use the player's key.
		return EDoorAgentPassage::Blocked;
	}
}

bool DoorRules::IsAgentLinkEnabled(EDoorState State)
{
	return ResolveAgentPassage(State, /*bCanUnlatch=*/false) != EDoorAgentPassage::Blocked;
}

bool DoorRules::IsOnLatchSide(EDoorLatchSide LatchSide, float OpenerSide)
{
	switch (LatchSide)
	{
	case EDoorLatchSide::Front:
		return OpenerSide > 0.f;

	case EDoorLatchSide::Back:
		return OpenerSide < 0.f;

	case EDoorLatchSide::None:
	default:
		return false;
	}
}

bool DoorRules::CanHoldInteract(EDoorState State, bool bOnLatchSide)
{
	return bOnLatchSide &&
		(State == EDoorState::Closed || State == EDoorState::Open || State == EDoorState::Latched);
}

EDoorInteraction DoorRules::ResolveInteraction(EDoorState State, bool bOnLatchSide, bool bHold)
{
	const bool bLatchHold = bHold && CanHoldInteract(State, bOnLatchSide);

	switch (State)
	{
	case EDoorState::Locked:
		return EDoorInteraction::UseKey;

	case EDoorState::Closed:
		return bLatchHold ? EDoorInteraction::Latch : EDoorInteraction::Open;

	case EDoorState::Open:
		return bLatchHold ? EDoorInteraction::CloseAndLatch : EDoorInteraction::Close;

	case EDoorState::Latched:
		if (!bOnLatchSide)
		{
			return EDoorInteraction::Jolt;
		}

		return bLatchHold ? EDoorInteraction::Unlatch : EDoorInteraction::UnlatchAndOpen;

	case EDoorState::Held:
		// From either side: the player pushes and the follower lets go.
		return EDoorInteraction::ReleaseAndOpen;

	case EDoorState::Broken:
	default:
		return EDoorInteraction::None;
	}
}

EFollowerAction DoorRules::ResolveFollowerOrder(EDoorState State, bool bOnLatchSide)
{
	switch (State)
	{
	case EDoorState::Open:
	case EDoorState::Closed:
		return bOnLatchSide ? EFollowerAction::LatchDoor : EFollowerAction::HoldDoor;

	case EDoorState::Latched:
		return bOnLatchSide ? EFollowerAction::UnlatchDoor : EFollowerAction::None;

	case EDoorState::Held:
		return bOnLatchSide ? EFollowerAction::None : EFollowerAction::HoldDoor;

	case EDoorState::Locked:
	case EDoorState::Broken:
	default:
		return EFollowerAction::None;
	}
}

bool DoorRules::IsFollowerActionDone(EDoorState State, EFollowerAction Action)
{
	switch (Action)
	{
	case EFollowerAction::HoldDoor:
		return State == EDoorState::Held;

	case EFollowerAction::LatchDoor:
		return State == EDoorState::Latched;

	case EFollowerAction::UnlatchDoor:
		return State != EDoorState::Latched;

	default:
		return true;
	}
}

EDoorInteraction DoorRules::ResolveFollowerArrival(EDoorState State, EFollowerAction Action, bool bOnLatchSide)
{
	if (IsFollowerActionDone(State, Action))
	{
		return EDoorInteraction::None;
	}

	switch (Action)
	{
	case EFollowerAction::HoldDoor:
		// From the latch side it can only close: the door was planned from
		// another side.
		if (State == EDoorState::Open)
		{
			return bOnLatchSide ? EDoorInteraction::Close : EDoorInteraction::CloseAndHold;
		}

		return State == EDoorState::Closed && !bOnLatchSide ? EDoorInteraction::Hold : EDoorInteraction::None;

	case EFollowerAction::LatchDoor:
		if (State == EDoorState::Open)
		{
			return bOnLatchSide ? EDoorInteraction::CloseAndLatch : EDoorInteraction::Close;
		}

		return State == EDoorState::Closed && bOnLatchSide ? EDoorInteraction::Latch : EDoorInteraction::None;

	case EFollowerAction::UnlatchDoor:
		return bOnLatchSide ? EDoorInteraction::Unlatch : EDoorInteraction::None;

	default:
		return EDoorInteraction::None;
	}
}

bool DoorRules::CanFollowerOperate(EDoorState State)
{
	return State == EDoorState::Open || State == EDoorState::Closed || State == EDoorState::Latched ||
		State == EDoorState::Held;
}

bool DoorRules::IsLeafSolid(EDoorState State, bool bAtRestOpen, bool bWasSolid, bool bOccupied)
{
	const bool bOpen = State == EDoorState::Open || State == EDoorState::Broken;

	return bOpen && bAtRestOpen && (bWasSolid || !bOccupied);
}

bool DoorRules::CanBeBroken(EDoorState State)
{
	return State == EDoorState::Latched || State == EDoorState::Held;
}

bool DoorRules::ShouldReleaseHold(float DistanceCm, float RadiusCm)
{
	return DistanceCm > RadiusCm;
}

float DoorRules::ChooseSwingSign(float OpenerSide, const FVector& LeafCentre, float OpenAngleDegrees, const FVector& Axis)
{
	// Where the middle of the leaf ends up for a positive yaw. Judged at 90
	// at most: near 180 the leaf comes back to the doorway plane and its
	// side no longer tells the direction.
	const float JudgedDegrees = FMath::Min(OpenAngleDegrees, 90.f);

	const FVector Swung = FQuat(FVector::UpVector, FMath::DegreesToRadians(JudgedDegrees)).RotateVector(LeafCentre);

	const float SwungSide = FVector::DotProduct(Swung, Axis);

	// The positive yaw when it lands on the other side of the opener.
	return (SwungSide * OpenerSide <= 0.f) ? 1.f : -1.f;
}

bool DoorRules::DoesDoorBlockCapture(EDoorState State)
{
	switch (State)
	{
	case EDoorState::Locked:
	case EDoorState::Closed:
	case EDoorState::Latched:
	case EDoorState::Held:
		return true;

	case EDoorState::Open:
	case EDoorState::Broken:
	default:
		return false;
	}
}

bool DoorRules::DoesSegmentCrossDoorway(const FVector& LocalFrom, const FVector& LocalTo, const FVector& BoxExtent)
{
	// Strictly on opposite sides of the door plane.
	if (LocalFrom.X * LocalTo.X >= 0.f)
	{
		return false;
	}

	// Where the segment meets the plane.
	const float Alpha = LocalFrom.X / (LocalFrom.X - LocalTo.X);

	const FVector Crossing = FMath::Lerp(LocalFrom, LocalTo, Alpha);

	return FMath::Abs(Crossing.Y) <= BoxExtent.Y && FMath::Abs(Crossing.Z) <= BoxExtent.Z;
}

float DoorRules::GetJoltOffset(float ElapsedSeconds, float DurationSeconds, float AngleDegrees)
{
	if (DurationSeconds <= 0.f || ElapsedSeconds <= 0.f || ElapsedSeconds >= DurationSeconds)
	{
		return 0.f;
	}

	const float Half = DurationSeconds * 0.5f;

	// Out to the catch, then back.
	const float Fraction = ElapsedSeconds <= Half
		? ElapsedSeconds / Half
		: 1.f - (ElapsedSeconds - Half) / Half;

	return AngleDegrees * Fraction;
}
