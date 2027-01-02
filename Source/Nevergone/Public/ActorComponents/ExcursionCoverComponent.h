// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Types/CoverRules.h"
#include "ExcursionCoverComponent.generated.h"

class ACharacter;
class AKnockableProp;
class UNoiseDefinition;
class UPrimitiveComponent;
class USpringArmComponent;

// A place to hide, found without going there.
struct FCoverSpot
{
	// Where the survivor would stand, on the floor.
	FVector Stand = FVector::ZeroVector;

	// Which way the cover is from there.
	FVector Toward = FVector::ZeroVector;
};

// ---------------------------------------------------------------------------
// UExcursionCoverComponent
//
// Taking cover during an excursion: leaning against a wall or crouching
// behind furniture, sliding along it, switching to another one nearby and the
// camera that goes with it. It is the owner of the cover state, the detection,
// the movement while in cover and the player's camera framing. The survivor's
// whole body is the user: the follower will take cover through TryEnterCover
// and ExitCover with no input at all (slice 4b), which is why nothing here
// depends on one.
//
// Walls and fixed obstacles are cover by their geometry, height included:
// a sweep in the direction of the push finds the surface, and two horizontal
// probes (at the height of hiding standing and crouched) tell a wall (High:
// the survivor stands, back to the wall) from furniture (Low: crouched). A
// UCoverSpotComponent on an actor forces the height, excludes it or makes it
// count at all. Nothing uses ECC_Visibility and there is no collision channel
// of its own: the queries go by object type, like the throw's arc.
//
// Entering takes a push: the stick held against a valid surface, with the
// survivor almost still, for EnterPushSeconds. Getting close is not enough.
// Pointing the stick away leaves, and so does sprint (which then runs), a
// jump, an order aim, and anything that takes the player's
// control (the mode ending, a screen, a capture, death). The crouch button
// does nothing in cover: the stance is the cover's height. Leaving low cover
// brings back the stance from before it.
//
// Entering at a walk or crouched is silent. Arriving at a run (NoisyEntrySpeed,
// by the speed before the surface stopped the body) makes a noise at the
// contact point, once per entry; nothing else about the cover makes one. A
// knockable prop marked as cover falls instead (by its own bump, or else
// AKnockableProp::KnockByRunner), the survivor stays out, and it is no cover
// while it moves.
//
// While the player (never the follower) is in cover the cover sound mix is on
// (UAudioSubsystem::SetCoverMixActive): enemies stand out.
//
// The stick along the cover slides the survivor through the character
// movement component, at crouch speed behind low cover and walking speed
// behind high. It stops short of the edge of the cover, with the whole body
// inside it (round a barrel or a column it goes on); pushing on there for the
// same push time goes to another cover nearby in that direction, without
// leaving the stance (which becomes the new cover's).
//
// The solid leaf of an open door is cover too (ADoor::IsLeafCover), on the face
// away from the doorway, entered and left like any other.
//
// Peeking (BeginPeek / ReleasePeek / EndPeek, no input here either): out of
// the side of high cover at its edge, over the top of low cover anywhere, or
// through a slit (UCoverSpotComponent, the hinge of an open door). Released
// before PeekTapSeconds it is a quick peek that runs QuickPeekSeconds, else it
// lasts while held. The survivor does not slide meanwhile. What enemies can see
// of the body comes from this state, not from the mesh: GetSightPoints is the
// head and a shoulder at the peek and the rest hidden, or all of it hidden. A
// slit shows nothing. GetSightExposure slows their confirmation down.
//
// While in cover the survivor makes no step noise: UAnimNotify_Footstep asks
// IsInCover. The step sound goes with it, since both come out of the same
// noise.
//
// The camera keeps its distance: centred behind the survivor, over the
// shoulder away from an edge nearby, out to the side of an edge or slit peek,
// and higher for a peek over the top. It blends between them, and collides with the cover the player is in: what ignores the camera
// (furniture, knockable props) blocks it only while the player (never the
// follower) is there, and gets back exactly the response (and the named
// collision profile) it had when he leaves. In cover the pivot is the body's own
// axis (the Blueprint may put the arm to one side), which is always in free
// space, and the shoulder goes along the wall and up, never into it. The way
// to the shoulder is swept and shortened to the room there is, in and out of
// cover.
//
// While hiding the player does not turn the camera: it looks at the cover, and
// behind low cover it stays under the top, so little more than the heads past
// it show without peeking. A peek gives the look back until it ends.
//
// The cover also ends when the surface leant on moves away (a knockable prop
// pushed), turns or stops being solid. Only components that block pawns are
// cover: a trigger that merely overlaps never is.
//
// The state is transient and never saved: an excursion is a single session.
// Driven by UExplorationModeComponent, which hands it the move input and
// ends it with the mode.
// ---------------------------------------------------------------------------
UCLASS(ClassGroup = (Excursion))
class NEVERGONE_API UExcursionCoverComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UExcursionCoverComponent();

	// The move input of the frame (the raw axes, like Input_Move). Out of
	// cover it only remembers it, for the push that enters, and returns false:
	// the survivor moves as usual. In cover it slides, switches or leaves, and
	// returns true when it took the input (the survivor must not also walk).
	bool HandleMoveInput(float Right, float Forward);

	// Takes cover against the surface in TowardDirection (horizontal, any
	// length) at once, with no push to wait for. It looks MaxDistance from the
	// survivor's centre, or just past the capsule when that is zero. The arrival
	// speed counts as in any entry. False when there is no valid cover there, the
	// survivor ran into something that falls or the owner is not exploring.
	bool TryEnterCover(const FVector& TowardDirection, float MaxDistance = 0.0f);

	// The cover this survivor would find from Origin going Direction, within
	// Reach, by the rules of an entry. Only on the floor it stands on now.
	bool FindSpotToward(const FVector& Origin, const FVector& Direction, float Reach, FCoverSpot& OutSpot) const;

	// The covers in sight of Center within Radius, one per direction looked.
	void FindSpotsAround(const FVector& Center, float Radius, TArray<FCoverSpot>& OutSpots) const;

	// Out of the cover this survivor is in. Zero out of cover.
	FVector GetCoverNormal() const { return bInCover ? Contact.Normal : FVector::ZeroVector; }

	// Leaves the cover, with the stance and the camera going back. Does
	// nothing out of cover.
	void ExitCover(ECoverExitReason Reason);

	// Tells the cover which stance to bring back when it ends. Hold-to-crouch
	// pressed or released while in cover changes what the player wants once
	// out. Does nothing out of cover.
	void SetStanceAfterCover(bool bCrouched);

	// The look input does nothing: the player is hiding. False while peeking,
	// where the look aims.
	bool IsLookLocked() const { return bInCover && !IsPeeking() && IsPlayerCharacter(); }

	// The capsule grew (positive) or shrank by this much as the survivor stood
	// up or crouched. Only for a change that keeps the feet in place, which
	// moves the body's centre. The cover does that on its own, so its camera
	// follows gradually, in cover and while it blends out. Does nothing after.
	void NotifyHalfHeightChanged(float ScaledChange);

	// The boom's offset is written only here. Whoever wants the camera further
	// over the shoulder, as while aiming at night, asks for it.
	void SetExtraShoulder(float Right) { ExtraShoulder = Right; }

	// True from the moment the survivor is in cover, switching included.
	bool IsInCover() const { return bInCover; }

	ECoverHeight GetHeight() const { return bInCover ? Contact.Height : ECoverHeight::None; }

	// How the last entry (or the last one refused by a falling prop) went.
	ECoverEntry GetLastEntry() const { return LastEntry; }

	// True while the survivor walks to another cover.
	bool IsSwitching() const { return bInCover && bSwitching; }

	// How fast the survivor slides along the cover, -1 to 1, zero when still
	// or out of cover. Positive is the survivor's right (it faces out of the
	// cover). Read from the real velocity, so a body held by a wall is zero.
	float GetSlideAxis() const;

	// --- Peek ---

	// Starts peeking from where the survivor is. False, with nothing done, when
	// there is nothing to peek from: out of cover, while switching, or in the
	// middle of high cover. Called again during a quick peek it starts over.
	bool BeginPeek();

	// Lets go: a tap goes on to the end of the quick peek, a held one ends.
	void ReleasePeek();

	// Ends the peek at once. The survivor stays in cover.
	void EndPeek();

	bool IsPeeking() const { return PeekPhase != ECoverPeekPhase::Done; }

	// True once the peek has lasted longer than a tap, until it is let go.
	bool IsPeekHeld() const { return PeekPhase == ECoverPeekPhase::Held; }

	// None when not peeking.
	ECoverPeekType GetPeekType() const { return IsPeeking() ? Peek.Type : ECoverPeekType::None; }

	// 1 to the survivor's right, -1 to its left, 0 over the top or when not
	// peeking.
	float GetPeekSide() const { return IsPeeking() ? Peek.Side : 0.0f; }

	// Something can be thrown from this peek: held, and not through a slit.
	bool CanThrowFromPeek() const;

	// A shot out of it: seen whole until this peek ends.
	void ExposePeek() { bPeekExposed = IsPeeking(); }

	// Where a throw leaves from while peeking: past the edge or above the top,
	// as far as a sweep from the body gets. False when CanThrowFromPeek is.
	bool GetPeekThrowOrigin(FVector& OutOrigin) const;

	// A throw left from Origin. For the log.
	void NotifyPeekThrow(const FVector& Origin) const;

	// --- Sight ---

	// The points of the body enemies look for while in cover. False when the
	// cover has no say in it: out of cover, or walking to another one.
	bool GetSightPoints(TArray<FVector, TInlineAllocator<4>>& OutPoints) const;

	// How exposed the survivor is to who sees it from Viewer, above 0 and up to
	// 1: how fast its sight confirms. Below 1 only while peeking, and only from
	// across the cover.
	float GetSightExposure(const FVector& Viewer) const;

protected:

	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

	virtual void BeginPlay() override;

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// --- Entering. All the numbers here are provisional. ---

	// How long the stick must be held against a surface to enter.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Enter", meta = (ClampMin = "0.0", Units = "s"))
	float EnterPushSeconds = 0.1f;

	// The stick length (0 to 1) below which nothing is a push or an exit.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Enter", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MinStickMagnitude = 0.4f;

	// How much of the stick must point into the surface (cosine of the angle)
	// for it to count as a push.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Enter", meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float MinPushDot = 0.5f;

	// The speed into the surface above which the survivor is not pressed
	// against it, just coming up to it. Sliding along it does not count: an
	// angled push that scrapes the wall still enters.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Enter", meta = (ClampMin = "0.0", Units = "cm/s"))
	float EntryMaxSpeed = 30.0f;

	// How far past the capsule the sweep looks for the surface.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Enter", meta = (ClampMin = "0.0", Units = "cm"))
	float EntryReachMargin = 14.0f;

	// The horizontal speed on arrival from which entering makes a noise, or
	// knocks over a knockable cover. Between walking and sprinting.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Enter", meta = (ClampMin = "0.0", Units = "cm/s"))
	float NoisyEntrySpeed = 400.0f;

	// How long before the push the arrival speed still counts.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Enter", meta = (ClampMin = "0.0", ClampMax = "0.5", Units = "s"))
	float ArrivalMemorySeconds = 0.15f;

	// The noise of arriving at a run, tagged Noise.CoverEntry. Empty for a silent
	// entry.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Enter")
	TObjectPtr<UNoiseDefinition> CoverEntryNoise = nullptr;

	// --- Detection ---

	// Radius of the sphere that sweeps for the surface.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Detection", meta = (ClampMin = "1.0", Units = "cm"))
	float SweepRadius = 12.0f;

	// Height above the floor where hiding standing is told: a surface that
	// stops here is a wall (high cover).
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Detection", meta = (ClampMin = "1.0", Units = "cm"))
	float StandingHideHeight = 150.0f;

	// Height above the floor where hiding crouched is told, and so the least
	// height of any cover: what stops here and not above is low cover.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Detection", meta = (ClampMin = "1.0", Units = "cm"))
	float CrouchedHideHeight = 55.0f;

	// The surface must be this wide, to each side of the contact point in
	// total, to be cover.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Detection", meta = (ClampMin = "0.0", Units = "cm"))
	float MinCoverWidth = 80.0f;

	// The highest normal Z a surface can have: 0 is a vertical wall.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Detection", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MaxSurfaceNormalZ = 0.3f;

	// How far in front of the surface the probes start and how far into it
	// they end.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Detection", meta = (ClampMin = "1.0", Units = "cm"))
	float ProbeStandoff = 30.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Cover|Detection", meta = (ClampMin = "1.0", Units = "cm"))
	float ProbeDepth = 15.0f;

	// How far around a doorway's box a cover is still not allowed.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Detection", meta = (ClampMin = "0.0", Units = "cm"))
	float DoorwayMargin = 30.0f;

	// A physics body moving or turning faster than this is falling or rolling:
	// no cover until it settles.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Detection", meta = (ClampMin = "0.0", Units = "cm/s"))
	float SettledMaxSpeed = 10.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Cover|Detection", meta = (ClampMin = "0.0", Units = "deg/s"))
	float SettledMaxTurnRate = 15.0f;

	// --- In cover ---

	// How much of the stick pointing away from the cover leaves it.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Move", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ExitStickThreshold = 0.5f;

	// How fast the body turns its back to the cover.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Move", meta = (ClampMin = "0.0", Units = "deg/s"))
	float FacingTurnRate = 540.0f;

	// How far inside an edge the survivor stops: half a body, so none of it
	// sticks out. Must be less than PeekEdgeReach.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Move", meta = (ClampMin = "0.0", Units = "cm"))
	float EdgeBodyInset = 35.0f;

	// How far before that the slide starts to slow down.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Move", meta = (ClampMin = "0.0", Units = "cm"))
	float EdgeSlowDistance = 40.0f;

	// How far ahead of the survivor's centre the slide looks to see whether
	// the cover goes on.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Move", meta = (ClampMin = "0.0", Units = "cm"))
	float EdgeLookahead = 12.0f;

	// The stick along the cover (0 to 1) below which it does not slide.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Move", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SlideDeadZone = 0.25f;

	// How much alike two normals must be (cosine) to be the same surface.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Move", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SameSurfaceDot = 0.9f;

	// --- Peek. All the numbers here are provisional. ---

	// Let go before this and it was a tap: a quick peek.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Peek", meta = (ClampMin = "0.0", Units = "s"))
	float PeekTapSeconds = 0.2f;

	// How long a quick peek lasts, from the press.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Peek", meta = (ClampMin = "0.0", Units = "s"))
	float QuickPeekSeconds = 0.4f;

	// How close to the edge of high cover the survivor must be to peek past it.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Peek", meta = (ClampMin = "0.0", Units = "cm"))
	float PeekEdgeReach = 45.0f;

	// How much open space there must be past the edge for it to be one: a
	// closed door in the wall, or a gap narrower than this, is not.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Peek", meta = (ClampMin = "1.0", Units = "cm"))
	float EdgeClearance = 25.0f;

	// How far along the cover a slit can be from the survivor.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Peek", meta = (ClampMin = "0.0", Units = "cm"))
	float SlitReach = 80.0f;

	// How far across the cover a slit can be from the survivor: farther, it is
	// on another face of the same actor.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Peek", meta = (ClampMin = "0.0", Units = "cm"))
	float SlitDepth = 80.0f;

	// How far past the edge, or above the top, the head goes.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Peek", meta = (ClampMin = "0.0", Units = "cm"))
	float PeekHeadOut = 20.0f;

	// The same for the shoulder.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Peek", meta = (ClampMin = "0.0", Units = "cm"))
	float PeekShoulderOut = 8.0f;

	// The same for the point a throw leaves from.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Peek", meta = (ClampMin = "0.0", Units = "cm"))
	float PeekThrowOut = 30.0f;

	// Height above the floor a throw past an edge leaves from.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Peek", meta = (ClampMin = "0.0", Units = "cm"))
	float PeekThrowHeight = 140.0f;

	// --- Sight ---

	// How far inside the edges the points of a hidden body stay.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Sight", meta = (ClampMin = "0.0", Units = "cm"))
	float HiddenInset = 35.0f;

	// How far from the surface the points of the body are: the back is to it.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Sight", meta = (ClampMin = "0.0", Units = "cm"))
	float SightDepth = 10.0f;

	// The exposure of a quick peek, and of a held one as it starts: how fast an
	// enemy confirms, as a share of its normal speed.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Sight", meta = (ClampMin = "0.05", ClampMax = "1.0"))
	float MinPeekExposure = 0.5f;

	// How long a held peek takes to be as exposed as no cover at all.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Sight", meta = (ClampMin = "0.0", Units = "s"))
	float PeekExposureGrowSeconds = 3.0f;

	// --- Switching ---

	// How far from the survivor another cover can be to switch to it.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Switch", meta = (ClampMin = "0.0", Units = "cm"))
	float SwitchRadius = 485.0f;

	// The width a cover must have to switch to it: a body's, narrower than
	// the one that enters, so a short piece of wall past a gap still counts.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Switch", meta = (ClampMin = "0.0", Units = "cm"))
	float SwitchMinCoverWidth = 30.0f;

	// The spacing of the probes along the way, looking back at the wall for
	// the one that goes on past a gap or a door.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Switch", meta = (ClampMin = "5.0", Units = "cm"))
	float SwitchForwardStep = 20.0f;

	// How long the stick must be held on at the edge to switch.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Switch", meta = (ClampMin = "0.0", Units = "s"))
	float SwitchPushSeconds = 0.2f;

	// A cover whose normal is this alike (cosine) to the one left faces the
	// same way: the wall that goes on past a gap. It wins over a nearer cover
	// that does not, such as a wall turning a corner.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Switch", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SwitchSameFacingDot = 0.7f;

	// A piece of the cover the survivor is in (one wall mesh with a gap in it)
	// counts as another cover when it lies at least this far along the way.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Switch", meta = (ClampMin = "0.0", Units = "cm"))
	float SwitchSameCoverMinDistance = 60.0f;

	// How far in front of a candidate cover the survivor would stand, past the
	// capsule, to pick the one to switch to.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Switch", meta = (ClampMin = "0.0", Units = "cm"))
	float SwitchStandOff = 5.0f;

	// How much alike the push and the way to the other cover must be
	// (cosine).
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Switch", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SwitchMinDot = 0.3f;

	// Rays around the survivor looked along for another cover.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Switch", meta = (ClampMin = "4", ClampMax = "64"))
	int32 SwitchProbeRays = 16;

	// The distance from the other cover's spot at which the switch is done.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Switch", meta = (ClampMin = "1.0", Units = "cm"))
	float SwitchArriveRadius = 20.0f;

	// A switch that has not arrived by now is given up: back to the edge.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Switch", meta = (ClampMin = "0.1", Units = "s"))
	float SwitchTimeoutSeconds = 4.0f;

	// --- Surface that moves ---

	// How far the surface leant on may move from where it was taken before the
	// cover ends.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Surface", meta = (ClampMin = "0.0", Units = "cm"))
	float SurfaceMoveTolerance = 15.0f;

	// How far it may turn before the cover ends.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Surface", meta = (ClampMin = "0.0", Units = "deg"))
	float SurfaceTurnTolerance = 10.0f;

	// --- Camera ---

	// The camera's offset from the survivor in cover. X is forward, the way the
	// camera looks. Y is how far it goes along the cover when it takes a side
	// (chosen by the cover, and the middle is none). Z is up. The arm length
	// does not change.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Camera")
	FVector CoverSocketOffset = FVector(0.0f, 50.0f, 30.0f);

	// An edge nearer than this sends the camera to the opposite shoulder.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Camera", meta = (ClampMin = "0.0", Units = "cm"))
	float CameraEdgeDistance = 150.0f;

	// How much better the other side must be to change it.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Camera", meta = (ClampMin = "0.0", Units = "cm"))
	float CameraEdgeHysteresis = 20.0f;

	// How far past the edge the camera goes while peeking there.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Camera", meta = (ClampMin = "0.0", Units = "cm"))
	float PeekCameraOut = 50.0f;

	// How high the camera goes while peeking over the top (the Z of the
	// offset), from a crouched survivor.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Camera", meta = (ClampMin = "0.0", Units = "cm"))
	float PeekOverCameraHeight = 90.0f;

	// Behind low cover, how far under its top the camera stays while hiding.
	// More hides more of who stands past it, and sees less.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Camera", meta = (ClampMin = "0.0", Units = "cm"))
	float LowCameraBelowTop = 10.0f;

	// The lowest it goes for that, above the floor.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Camera", meta = (ClampMin = "0.0", Units = "cm"))
	float LowCameraMinHeight = 35.0f;

	// The camera's pitch while hiding. The yaw is straight at the cover.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Camera", meta = (ClampMin = "-60.0", ClampMax = "30.0", Units = "deg"))
	float HiddenLookPitch = -10.0f;

	// How fast the camera turns to the cover: the share of what is left per
	// second, and the most degrees per second.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Camera", meta = (ClampMin = "0.1"))
	float LookTurnSpeed = 6.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Cover|Camera", meta = (ClampMin = "1.0"))
	float LookTurnMaxRate = 360.0f;

	// How fast the camera blends in, out and between covers.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Camera", meta = (ClampMin = "0.1"))
	float CameraBlendSpeed = 6.0f;

	// How close the camera must be to where it would be without the cover
	// for the blend-out to end.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Camera", meta = (ClampMin = "0.0", Units = "cm"))
	float CameraSnapTolerance = 0.5f;

	// Radius of the sphere swept from the pivot to the shoulder, to keep the
	// camera off the walls. Larger than the spring arm's own probe, so the
	// camera stays clear of a wall seen at an angle. In cover it shrinks to the
	// room the body has next to the wall it leans on.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Camera", meta = (ClampMin = "1.0", Units = "cm"))
	float ShoulderClearanceRadius = 20.0f;

	// Out of cover, how far up the camera goes at most to pass over a wall just
	// lower than itself, instead of being pushed in by it.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Camera", meta = (ClampMin = "0.0", Units = "cm"))
	float LowWallLift = 25.0f;

	// How fast the shoulder goes back out when the room opens up again, as a
	// share of the whole offset per second. Closing in is immediate.
	UPROPERTY(EditDefaultsOnly, Category = "Cover|Camera", meta = (ClampMin = "0.1"))
	float ShoulderRecoverSpeed = 4.0f;

private:

	// What a probe found: one surface a survivor can take cover against.
	struct FCoverContact
	{
		TWeakObjectPtr<AActor> Actor;

		TWeakObjectPtr<UPrimitiveComponent> Component;

		// Where the surface was touched.
		FVector Point = FVector::ZeroVector;

		// Horizontal, unit, out of the cover.
		FVector Normal = FVector::ZeroVector;

		ECoverHeight Height = ECoverHeight::None;
	};

	// How one hit of a probe reads.
	enum class EHitRole : uint8
	{
		// Not in the way of cover (a movable prop without a marking).
		Ignore,

		// A surface that is not cover and covers what is behind it.
		Blocked,

		Cover,
	};

	// A camera response taken over, to hand back.
	struct FCameraBlock
	{
		TWeakObjectPtr<UPrimitiveComponent> Component;

		ECollisionResponse Previous = ECR_Ignore;

		// The profile the component had. A named one goes back by name, so the
		// component does not stay as Custom; Custom goes back by the response.
		FName PreviousProfile = NAME_None;

		// What a profile also sets: if either changed while the cover lasted,
		// something else owns the component and the profile is not put back.
		ECollisionEnabled::Type PreviousCollisionEnabled = ECollisionEnabled::QueryAndPhysics;

		ECollisionChannel PreviousObjectType = ECC_WorldStatic;
	};

	ACharacter* GetCharacter() const;

	// The stick as a world direction (control yaw, like DoMove), as long as
	// the stick. In cover, a stick held while the camera turns to the cover
	// keeps meaning what it did when the turn began.
	FVector ToWorldMove(float Right, float Forward) const;

	// --- Detection ---

	// What a probe asks of a surface besides being cover. Sliding asks nothing:
	// the size and the doorway were settled on entering. Entering asks for the
	// cover width and that neither the surface nor the survivor is in a
	// doorway. Switching asks for the narrower width of a body, and leaves the
	// doorway to the caller (the survivor already stands next to it).
	// Entry: a body stands at the origin. Spot: the origin is only where the
	// probe starts.
	enum class EProbeChecks : uint8 { None, Entry, Spot, Switch };

	// Why a probe found no cover, for the log.
	enum class EProbeFail : uint8 { None, NoSurface, Blocked, Steep, NoHeight, TooNarrow, Doorway, Moving, Count };

	// Finds a cover surface from Origin along Direction within Reach. OutFail, when given, says why nothing was found.
	bool ProbeSurface(const FVector& Origin, const FVector& Direction, float Reach, EProbeChecks Checks,
		FCoverContact& OutContact, EProbeFail* OutFail = nullptr) const;

	EHitRole ClassifyHit(const FHitResult& Hit) const;

	// The first thing on a line from Start to End that matters to cover, and
	// how it reads. Ignore when there is none.
	EHitRole FindFirstOnLine(const FVector& Start, const FVector& End, FHitResult* OutHit = nullptr) const;

	// True when a line from Start to End meets cover.
	bool LineHitsCover(const FVector& Start, const FVector& End) const;

	// True when something stops the probe at Height above the floor in front
	// of Point, against the surface whose horizontal normal is Normal.
	bool BlocksAtHeight(const FVector& Point, const FVector& Normal, float Height) const;

	bool IsInAnyDoorway(const FVector& Location, float Margin) const;

	float GetFloorZ() const;

	// --- Edges and slits ---

	// The point of the surface behind the survivor's centre, on the floor.
	FVector GetSurfaceAtBody() const;

	// Looks for the edges and the slit again, from where the survivor is.
	void UpdateEdges();

	// How far the edge of the cover to Side (1 right, -1 left) is, NoEdge when
	// it goes on past what the camera cares about or ends against a wall.
	float FindEdge(float Side) const;

	// --- State ---

	void TickEntry(float DeltaTime, bool bHadInput);

	void TickInCover(float DeltaTime, bool bHadInput);

	// The survivor can start a cover now: on the ground, and not busy with an
	// aim, the tool ring or a screen.
	bool CanTakeCover() const;

	// The highest horizontal speed since a moment before the push.
	float GetArrivalSpeed() const;

	// Knocks over the knockable cover the survivor has just run into, going
	// Direction. False when there is none. Apart from the entry checks: a prop
	// falls even where it would be too narrow, or too near a door, to hide at.
	bool TryKnockOver(const FVector& Direction);

	// The knockable cover standing in front of the body, as wide as it is: a
	// shoulder is enough to bump it. Null when there is none, or it is falling.
	AKnockableProp* FindBumpedProp(const FVector& Direction) const;

	// Enters Found, with the noise of a run when it was one.
	void EnterContact(const FCoverContact& Found);

	void EmitEntryNoise() const;

	// A falling or rolling physics body.
	bool IsSurfaceMoving(UPrimitiveComponent* Component) const;

	UFUNCTION()
	void HandleControllerChanged(APawn* Pawn, AController* OldController, AController* NewController);

	// Every movement update of the character, whoever drives it.
	UFUNCTION()
	void HandleMovementUpdated(float DeltaSeconds, FVector OldLocation, FVector OldVelocity);

	// Turns the cover sound mix on or off to match the state.
	void UpdateCoverMix();

	void EnterCover(const FCoverContact& NewContact);

	bool HandleCoverMove(const FVector& Move);

	// Whether the same cover goes on one step to Direction. When it does, the
	// contact moves along with it.
	bool CanSlideToward(const FVector& Direction);

	void TrySwitch(const FVector& Direction);

	void TickSwitch(float DeltaTime);

	// How far the survivor can still slide to that side (1 right, -1 left) with
	// its whole body in the cover. NoEdge when nothing ends there.
	float GetRoomToward(float Side) const;

	// What looks like an edge is the cover curving away (a barrel, a column).
	bool CurvesAway(float Side, float Edge) const;

	// Brings back in a body that sticks out past an edge: it arrived there from
	// another cover, or the cover got shorter.
	void SettleInsideEdges();

	void TickPeek(float DeltaTime);

	// The height of the top of the cover, Along it from the survivor (positive to
	// its right) or at the nearest point inside the edges. Unset when there is
	// none under StandingHideHeight.
	TOptional<float> FindCoverTop(float Along = 0.0f) const;

	void ApplyPosture(ECoverHeight Height);

	void ResetPush();

	// Remembers where the surface in Contact is, to tell when it moves away.
	void AnchorSurface();

	// Whether the surface leant on moved, turned or stopped being solid. Logs
	// why.
	bool HasSurfaceChanged() const;

	// --- Camera ---

	bool IsPlayerCharacter() const;

	USpringArmComponent* GetBoom() const;

	// Takes the boom's shoulder offset as the one to keep clear of walls.
	void BeginCamera(const USpringArmComponent& Boom);

	void UpdateCamera(float DeltaTime);

	// Turns the player's view to the cover while it is hiding.
	void UpdateLook(float DeltaTime, bool bHadInput);

	// Where the cover and the peek want the shoulder, from the body's axis, in
	// the world.
	FVector GetWantedCoverShift(const USpringArmComponent& Boom) const;

	// In cover: the share (0 to 1) of Shoulder (from the pivot, in the world) the
	// walls leave, by a sweep. The clearance shrinks to what fits at the pivot,
	// down to the arm's own probe: pressed against a wall there is no more than
	// the body's radius.
	float FindFreeShoulderFraction(const USpringArmComponent& Boom, const FVector& Shoulder) const;

	// The share of the way from one point to the other that a ball of this radius
	// goes before it meets something the camera cannot be in. All of it when it is
	// already in something at the start.
	float SweepCamera(const USpringArmComponent& Boom, const FVector& From, const FVector& To, float Radius) const;

	// Out of cover: the share of Side the walls leave from Pivot. The clearance is
	// as thin as the arm's probe, so that what is lower than the camera does not
	// count, and it fits the room there is.
	float FindFreeSideFraction(const USpringArmComponent& Boom, const FVector& Pivot, const FVector& Side) const;

	// Out of cover: the least lift, up to LowWallLift, that takes the camera and
	// its arm over what is in the way. Zero when no lift would.
	float FindLowWallLift(const USpringArmComponent& Boom, const FVector& Pivot, const FVector& Side) const;

	void RestoreCameraNow();

	void BlockCameraWith(UPrimitiveComponent* Component);

	void ReleaseCameraBlocks();

	// --- Data ---

	bool bInCover = false;

	FCoverArrivalLog ArrivalLog;

	ECoverEntry LastEntry = ECoverEntry::Silent;

	// This component turned the cover sound mix on.
	bool bCoverMixOn = false;

	// For the log: the push meets a prop that still moves.
	bool bMovingLogged = false;

	FCoverContact Contact;

	// How far the edges of the cover are, refreshed every frame in cover.
	float RightEdge = CoverRules::NoEdge;

	float LeftEdge = CoverRules::NoEdge;

	// How far along the cover the slit in reach is, and half its width.
	TOptional<float> SlitOffset;

	float SlitHalfWidth = 0.0f;

	// The peek, while PeekPhase is not Done.
	ECoverPeekPhase PeekPhase = ECoverPeekPhase::Done;

	FCoverPeekSpot Peek;

	float PeekElapsed = 0.0f;

	bool bPeekExposed = false;

	TOptional<float> PeekReleasedAt;

	// Where the top of low cover was when the peek over it began.
	float PeekTopZ = 0.0f;

	// The shoulder the camera takes: 1 right, -1 left, 0 centred.
	float CameraSide = 0.0f;

	// The stance before the cover: what leaving low cover goes back to.
	bool bWasCrouchedBeforeCover = false;

	// The move input of this frame, remembered out of cover for the push.
	FVector PendingMove = FVector::ZeroVector;

	bool bMoveInputThisFrame = false;

	// The last stick there was.
	FVector2D LastStick = FVector2D::ZeroVector;

	// The view a held stick is read by, and that stick: set while the camera
	// turns to the cover on its own, until the stick is let go or changes.
	TOptional<float> HeldStickYaw;

	FVector2D HeldStick = FVector2D::ZeroVector;

	// The view turned under a stick that has not been let go since: pointing away
	// from the cover may be what is left of the push that entered, not a wish to
	// leave.
	bool bStickExitBlocked = false;

	// The last way along the cover the survivor was sent: 1 right, -1 left, 0
	// not yet. Picks the side of a peek in a narrow piece.
	float PushedSide = 0.0f;

	// The push that enters (out of cover) or switches (at the edge).
	float PushElapsed = 0.0f;

	TWeakObjectPtr<UPrimitiveComponent> PushComponent;

	// The other cover being walked to, while switching.
	bool bSwitching = false;

	FCoverContact SwitchTarget;

	FVector SwitchStandPoint = FVector::ZeroVector;

	// Where the other cover was when picked.
	FTransform SwitchTargetTransform = FTransform::Identity;

	float SwitchElapsed = 0.0f;

	// The component Contact leans on as it was when taken, to tell when it moves.
	TWeakObjectPtr<UPrimitiveComponent> AnchorComponent;

	FTransform AnchorTransform = FTransform::Identity;

	// Shoulder framing, the player's only: active from the entry (or from the
	// first frame the boom has an offset of its own) until it has blended back
	// out and there is nothing left to keep clear.
	bool bCameraActive = false;

	// The boom's shoulder offset from before the cover: what the blend-out goes
	// back to.
	FVector BaseSocketOffset = FVector::ZeroVector;

	// Where the top of the low cover hidden behind is, last measured.
	TOptional<float> HiddenTopZ;

	// The boom's pivot offset from before the cover.
	FVector BaseTargetOffset = FVector::ZeroVector;

	// How much of the camera is the cover's: 0 out of it, 1 in it, blended.
	float CoverCameraWeight = 0.0f;

	// Where the cover wants the shoulder, from the body's axis, in the world. Kept
	// after leaving, for the blend-out.
	FVector CoverShift = FVector::ZeroVector;

	// What is left of the last change of stance to follow, up or down.
	float StanceLift = 0.0f;

	// The share of the shoulder offset the walls leave (0 to 1).
	float ShoulderFraction = 1.0f;

	// And of the camera's own height, that a ceiling leaves.
	float HeightFraction = 1.0f;

	// How far beside the body the arm hangs: less next to a wall on that side.
	float PivotFraction = 1.0f;

	// What there is of its own side, giving up slowly the room it likes to have.
	float SideFraction = 1.0f;

	// How far up it is, to pass over a low wall.
	float WallLift = 0.0f;

	// More to the right than the boom's own offset, asked for by SetExtraShoulder.
	float ExtraShoulder = 0.0f;

	// For the log: the shoulder is being cut short.
	bool bShoulderClamped = false;

	TArray<FCameraBlock> CameraBlocks;
};
