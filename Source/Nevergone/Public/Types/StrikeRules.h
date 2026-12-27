// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "StrikeRules.generated.h"

// Why a press of the strike button did nothing.
UENUM()
enum class EStrikeRefusal : uint8
{
	// Nothing in the way: the survivor strikes.
	None,

	// A screen or a capture has the survivor's input.
	InputSuspended,

	InCapture,
	InCover,

	// Holding a throw or an order.
	Aiming,

	RingOpen,
	InAir,

	// The previous strike has not ended.
	Recovering,

	NoItem,
	NoStamina,
};

// What the survivor is doing when the button is pressed.
struct FStrikeSituation
{
	bool bInputSuspended = false;
	bool bInCapture = false;
	bool bInCover = false;
	bool bAiming = false;
	bool bRingOpen = false;
	bool bInAir = false;
	bool bRecovering = false;
	bool bHasItem = false;
	float Stamina = 0.0f;
	float StaminaCost = 0.0f;
};

// An enemy the strike could reach.
struct FStrikeCandidate
{
	// Horizontal, centre to centre.
	float Distance = 0.0f;

	// Cosine of the angle to the nearest of the two ways the survivor can be
	// said to face: the body's and the camera's.
	float FrontDot = 0.0f;

	// No wall, solid leaf or closed door between them.
	bool bLineFree = false;

	// Captures, falls and deaths are not interrupted.
	bool bCanBeStruck = false;
};

// The strike's decisions, with no world access.
namespace StrikeRules
{
	NEVERGONE_API EStrikeRefusal GetRefusal(const FStrikeSituation& Situation);

	// Index of the enemy hit: the nearest one in front, in reach, that can be
	// struck through a free line. INDEX_NONE for a strike at the air.
	NEVERGONE_API int32 PickTarget(TConstArrayView<FStrikeCandidate> Candidates, float Reach, float MinFrontDot);
}
