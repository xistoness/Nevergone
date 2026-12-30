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

	// An order is about to be aimed.
	Aim,

	// The exploration mode ended (another person taken, death).
	ModeEnded,

	// A screen opened or the survivor was caught.
	InputSuspended,

	// A follower called away, or following the player out.
	Called,

	// The cover is gone (destroyed) or the component ends.
	Forced,

	// The surface leant on moved away or turned (a knockable prop pushed), or
	// stopped being cover (no longer solid, or the open door shut).
	SurfaceMoved,
};

// How the survivor gets into a cover, by how fast it arrived.
enum class ECoverEntry : uint8
{
	Silent,

	// Ran into it: the entry makes a noise.
	Noisy,

	// Ran into something that falls: no entry, and the fall is the noise.
	Knocks,
};

// ---------------------------------------------------------------------------
// FCoverArrivalLog
//
// How fast a body moved over the last moment. Entering cover takes a push, and
// by the time it is done the surface has already stopped the body: the speed
// that counts is the one it came with. Plain struct so it can be tested alone.
// ---------------------------------------------------------------------------
struct NEVERGONE_API FCoverArrivalLog
{
	// How long a speed is kept, in world seconds.
	static constexpr double LifetimeSeconds = 1.0;

	void Add(float Speed, double Now);

	// The highest speed in the last Window seconds, 0 when there is none.
	float GetPeak(double Now, double Window) const;

private:

	struct FSample
	{
		double Time = 0.0;

		float Speed = 0.0f;
	};

	// Oldest first.
	TArray<FSample> Samples;
};

// How the survivor peeks out of cover.
UENUM(BlueprintType)
enum class ECoverPeekType : uint8
{
	None,

	// Out of the side of high cover.
	Edge,

	// Over the top of low cover.
	Over,

	// Through a slit, without showing anything.
	Slit,
};

// Where a peek stands between its press and its end.
enum class ECoverPeekPhase : uint8
{
	// Not released yet, and still short enough to be a tap.
	Pressed,

	// Released as a tap: runs its own duration to the end.
	Quick,

	// Kept past the tap: lasts until released.
	Held,

	Done,
};

// What there is to peek from where the survivor stands.
struct FCoverPeekSpot
{
	ECoverPeekType Type = ECoverPeekType::None;

	// 1 to the survivor's right, -1 to its left, 0 when there is no side (over
	// the top).
	float Side = 0.0f;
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

	// What an entry at ArrivalSpeed does. Below NoisySpeed it is silent; from
	// there on it makes a noise, or knocks over a cover that falls.
	NEVERGONE_API ECoverEntry ResolveEntry(float ArrivalSpeed, float NoisySpeed, bool bKnockable);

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

	// How hard to slide with Room left before the body would stick out of the
	// cover: all of it from SlowDistance on, less and less closer than that but
	// never under Least, and nothing with no room left.
	NEVERGONE_API float SlideShare(float Room, float SlowDistance, float Least);

	// The middle one of Values (the lower of two), unset with none.
	NEVERGONE_API TOptional<float> Median(TArray<float, TInlineAllocator<8>> Values);

	// How far the camera goes aside in cover, in the world: Along the cover
	// (positive to the survivor's right) and Up. Always parallel to the surface,
	// so it never runs into the wall leant on, whatever the camera looks at.
	// Looking along the cover there is no side to take: Along fades to nothing.
	NEVERGONE_API FVector CameraShift(const FVector& Normal, const FVector& CameraRight, float Along, float Up);

	// How much to turn the view this frame to bring it to Target: a share of what
	// is left (Speed, per second), never faster than MaxRate degrees a second,
	// the short way around. Zero once it is there.
	NEVERGONE_API FRotator LookStep(const FRotator& Current, const FRotator& Target, float DeltaTime, float Speed,
		float MaxRate);

	// Whether the stick still points the way it did (within MaxAngle degrees),
	// whatever its strength.
	NEVERGONE_API bool IsSameStick(const FVector2D& Held, const FVector2D& Now, float MaxAngle);

	// How high to put the camera (from the arm's own height) to hide what is past
	// low cover: BelowTop under its Top, never lower than Lowest, and never above
	// the height wanted. CameraZ is where it is with no offset. All in the world.
	NEVERGONE_API float HiddenCameraUp(float Wanted, float CameraZ, float Top, float BelowTop, float Lowest);

	// The clearance to try next where Radius did not fit, by how deep it went
	// into something: never less than Least, and always at least MinStep down.
	NEVERGONE_API float FitClearance(float Radius, float Penetration, float MinStep, float Least);

	// The distance to an edge that is not there.
	inline constexpr float NoEdge = TNumericLimits<float>::Max();

	// Whether the survivor is pressed against the surface, as a push that enters
	// asks: the surface stops the body, so it is told by the speed left into it.
	NEVERGONE_API bool IsPressedAgainst(float SpeedInto, float MaxSpeed);

	// The slit to peek through: the nearest of Points (with a half width each)
	// within Reach of Origin along Tangent, and within MaxDepth of it across.
	// OutOffset is how far along Tangent it lies. INDEX_NONE when there is none.
	NEVERGONE_API int32 PickSlit(const FVector& Origin, const FVector& Tangent, const TArray<FVector>& Points,
		const TArray<float>& HalfWidths, float Reach, float MaxDepth, float& OutOffset);

	// Where the survivor can peek. RightEdge and LeftEdge are how far the edges
	// of the cover are (NoEdge without one), SlitOffset how far the slit in
	// reach lies to the right (negative to the left), unset without one. A slit
	// wins over the top of low cover, since it shows nothing, and over an edge of
	// high cover only when it is nearer. In the middle of high cover there is
	// nothing to peek from. With both edges in reach (a narrow piece), PushedSide
	// decides: the last way the survivor was sent (1 right, -1 left, 0 none).
	NEVERGONE_API FCoverPeekSpot ResolvePeek(ECoverHeight Height, float RightEdge, float LeftEdge, float EdgeReach,
		const TOptional<float>& SlitOffset, float PushedSide = 0.0f);

	// The phase of a peek Elapsed seconds after its press. ReleasedAt is when
	// the button (or whoever drives it) let go, unset while it is still held.
	// Released before TapSeconds it is a quick peek, which lasts QuickSeconds
	// from the press; past that it is held, and ends with the release.
	NEVERGONE_API ECoverPeekPhase PeekPhase(float Elapsed, const TOptional<float>& ReleasedAt, float TapSeconds,
		float QuickSeconds);

	// The side the camera goes to while hiding: the shoulder away from the
	// nearest edge (1 right, -1 left) when one is within Distance, 0 when none
	// is. CurrentSide is kept until the other choice is better by Hysteresis, so
	// the camera does not swing between two edges.
	NEVERGONE_API float CameraSide(float RightEdge, float LeftEdge, float Distance, float CurrentSide, float Hysteresis);

	// How far along the cover (positive to the right) to move the point where a
	// hidden body is seen, to keep it Inset inside both edges: at an edge half
	// the body sticks out, and hidden is hidden. In the middle of a piece too
	// narrow for that.
	NEVERGONE_API float HiddenShift(float RightEdge, float LeftEdge, float Inset);

	// Whether Viewer is on the other side of the cover's surface.
	NEVERGONE_API bool IsAcrossCover(const FVector& Viewer, const FVector& SurfacePoint, const FVector& Normal);

	// How exposed a peek leaves the survivor to who sees it from across the
	// cover, from MinExposure to 1: the least while it is quick, growing to 1
	// over GrowSeconds of being held. Never zero: what cannot be seen is told by
	// the sight points, not by this. A slit and no peek at all are 1, since
	// nothing slows down whoever does see the body.
	NEVERGONE_API float PeekExposure(ECoverPeekType Type, float HeldSeconds, float MinExposure, float GrowSeconds);

	NEVERGONE_API const TCHAR* PeekTypeName(ECoverPeekType Type);

	NEVERGONE_API const TCHAR* HeightName(ECoverHeight Height);

	NEVERGONE_API const TCHAR* ExitReasonName(ECoverExitReason Reason);
}
