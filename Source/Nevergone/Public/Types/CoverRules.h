// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "CoverRules.generated.h"

// How tall a piece of cover is. High is a wall: the survivor stands behind it.
// Low is furniture: the survivor crouches behind it.
UENUM(BlueprintType)
enum class ECoverHeight : uint8
{
	// Not cover at all.
	None,

	Low,

	High,
};

// What a UCoverSpotComponent says about the height of its actor.
UENUM(BlueprintType)
enum class ECoverHeightOverride : uint8
{
	// The geometry decides.
	Automatic,

	Low,

	High,
};

// Why the survivor left cover. Logged, and the only thing that tells the
// exits apart.
enum class ECoverExitReason : uint8
{
	// The stick points away from the cover.
	Stick,

	// Sprint was pressed: leaves and runs.
	Sprint,

	// A jump.
	Jump,

	// A throw or an order is about to be aimed.
	Aim,

	// The exploration mode ended (battle, death).
	ModeEnded,

	// A screen opened or the survivor was caught.
	InputSuspended,

	// The cover is gone (destroyed) or the component ends.
	Forced,

	// The surface leant on moved away or turned (a knockable prop pushed), or
	// stopped being solid.
	SurfaceMoved,
};

// ---------------------------------------------------------------------------
// CoverRules
//
// The pure part of the cover (UExcursionCoverComponent), kept free of the
// world so it can be tested. Directions are in the world, and only their
// horizontal part counts: Z is ignored.
//
// A surface normal points out of the cover, towards the survivor who stands
// against it.
// ---------------------------------------------------------------------------
namespace CoverRules
{
	// The time spent pushing against a surface: grows by DeltaTime while the
	// push goes on, and starts over the moment it stops.
	NEVERGONE_API float AccumulatePush(float Elapsed, bool bPushing, float DeltaTime);

	// True once the push has lasted long enough to enter (or to switch).
	NEVERGONE_API bool HasPushedLongEnough(float Elapsed, float RequiredSeconds);

	// True when the stick (Move, any length) points into the surface: against
	// its normal by at least MinDot of the stick's own length. A stick at rest
	// never pushes.
	NEVERGONE_API bool IsPushingIntoSurface(const FVector& Move, const FVector& Normal, float MinDot);

	// True when the stick points out of the cover: along the normal by at
	// least Threshold of the stick's own length.
	NEVERGONE_API bool ShouldExitByStick(const FVector& Move, const FVector& Normal, float Threshold);

	// How far the stick goes along the cover, from -1 to 1 times its length:
	// positive to the left of the survivor's back (the direction of
	// SlideTangent), negative to the right.
	NEVERGONE_API float SlideAxis(const FVector& Move, const FVector& Normal);

	// The horizontal direction that runs along the cover, for a given normal.
	NEVERGONE_API FVector SlideTangent(const FVector& Normal);

	// What the two horizontal probes say: blocked at the height of hiding
	// standing is High (a wall), only at the height of hiding crouched is Low
	// (furniture), neither is not cover.
	NEVERGONE_API ECoverHeight ClassifyHeight(bool bBlocksStanding, bool bBlocksCrouched);

	// The marker on the actor wins over the geometry: an exclusion is never
	// cover, a forced height is that height.
	NEVERGONE_API ECoverHeight ResolveHeight(ECoverHeight Detected, ECoverHeightOverride Override, bool bExcluded);

	// A surface too inclined to lean on: its normal tilts up or down more
	// than MaxNormalZ allows (0 is a wall, 1 a floor).
	NEVERGONE_API bool IsSurfaceUsable(const FVector& Normal, float MaxNormalZ);

	// Whether the survivor can enter. A doorway never is, whatever else is
	// true: nobody stops there.
	NEVERGONE_API bool CanEnter(ECoverHeight Height, bool bSurfaceUsable, bool bBigEnough, bool bInDoorway);

	// How fast the survivor moves into the surface, in cm/s: the part of the
	// velocity against the normal, never negative. Sliding along a wall or
	// backing off it is zero.
	NEVERGONE_API float SpeedIntoSurface(const FVector& Velocity, const FVector& Normal);

	// The cover to switch to: the nearest of Points within MaxDistance of
	// Origin whose direction from it lies within MinDot (cosine) of Direction.
	// A cover that faces like the one left (its normal within MinSameFacingDot
	// of CurrentNormal, so the wall that goes on past a gap) wins over a nearer
	// one that does not (a wall turning a corner). Normals has one entry per
	// point. INDEX_NONE when there is none.
	NEVERGONE_API int32 PickAdjacent(const FVector& Origin, const FVector& Direction, const TArray<FVector>& Points,
		const TArray<FVector>& Normals, const FVector& CurrentNormal, float MaxDistance, float MinDot,
		float MinSameFacingDot);

	// Whether a component can be cover at all: it must block pawns (a trigger or
	// a device box that only overlaps is not a surface to lean on, whatever
	// marks it), and a physics body (a knockable prop) only counts when its
	// UCoverSpotComponent says so.
	NEVERGONE_API bool IsCoverCandidate(bool bBlocksPawn, bool bPhysicsBody, bool bSpotCountsAsCover);

	// Whether the component the survivor leans on has moved since it was taken
	// as cover: farther than MaxDistance (cm), or turned by more than
	// MaxAngleDegrees. Scale is not looked at.
	NEVERGONE_API bool HasSurfaceMoved(const FTransform& Anchor, const FTransform& Current, float MaxDistance,
		float MaxAngleDegrees);

	// Whether a cover's camera block goes back by profile name: the profile it
	// had was a named one, it is still Custom (as the block left it), and its
	// collision enabled and object type are the ones it had. Anything else
	// means something else changed the component meanwhile, and only the
	// camera response is put back.
	NEVERGONE_API bool ShouldRestoreByProfile(bool bPreviousNamed, bool bStillCustom, bool bCollisionEnabledUnchanged,
		bool bObjectTypeUnchanged);

	// How fast the survivor slides along the cover, from -1 to 1: the part of
	// the velocity along SlideTangent over MaxSpeed. Positive is the survivor's
	// right (it faces out of the cover), zero is still. A MaxSpeed of zero or
	// less gives zero.
	NEVERGONE_API float SlideAxisFromVelocity(const FVector& Velocity, const FVector& Normal, float MaxSpeed);

	// The share (0 to 1) of the shoulder offset the camera may use next frame.
	// Less room than now takes effect at once, so the camera never sits inside
	// a wall; more room is gained at Speed (per second).
	NEVERGONE_API float NextShoulderFraction(float Current, float Free, float DeltaTime, float Speed);

	NEVERGONE_API const TCHAR* HeightName(ECoverHeight Height);

	NEVERGONE_API const TCHAR* ExitReasonName(ECoverExitReason Reason);
}
