// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"

// ---------------------------------------------------------------------------
// SurvivorAnimRules
//
// The pure part of what USurvivorAnimInstance hands to the AnimBP, kept free
// of the world so it can be tested.
// ---------------------------------------------------------------------------
namespace SurvivorAnimRules
{
	// The angle, in degrees from -180 to 180, between where the body faces
	// (FacingYawDegrees) and where it moves: 0 is straight ahead, positive to
	// the body's right, +-180 straight back. Only the horizontal part of the
	// velocity counts, and a body at rest (or a drift below MinSpeed) is 0.
	NEVERGONE_API float MovementDirection(const FVector& Velocity, float FacingYawDegrees, float MinSpeed = 1.0f);
}
