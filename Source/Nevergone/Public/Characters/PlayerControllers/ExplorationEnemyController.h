// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "EngineTools/AINavLinks.h"
#include "Interfaces/DoorAgent.h"
#include "Types/CaptureTypes.h"
#include "Types/DoorTypes.h"
#include "Types/ExplorationEnemyTypes.h"
#include "Types/ExplorationSuspicion.h"
#include "ExplorationEnemyController.generated.h"

class ADoor;
class AExcursionScentBait;
class AExplorationEnemyCharacter;
class UExplorationEnemyDefinition;
class UExplorationPerceptionComponent;
enum class EExplorationSenseChannel : uint8;

// ---------------------------------------------------------------------------
// AExplorationEnemyController
//
// The brain of a daytime enemy. Plain C++ state machine, no behaviour tree and
// no StateTree asset: a handful of states with fixed rules is not enough
// complexity to justify an asset that has to be opened in the editor to be
// read.
//
// State rules:
//   Patrol      Stationary scans in place, Route walks its waypoints, Wander
//               picks random reachable points around home. A Stationary
//               enemy that left its post walks back to it and turns to its
//               placed rotation before scanning again.
//   Suspicious  A survivor is in view and the confirmation window is open.
//               Stands still and keeps turning towards them. Confirmed, it
//               chases. Out of view for less than the type's
//               SuspicionSightLossToleranceSeconds, it holds still facing the
//               last seen point and the confirmation pauses; out of view for
//               longer, it investigates. Noise does not interrupt it: the
//               most recent noise is held, and an unconfirmed window
//               investigates it instead of the last seen point when it was
//               heard after any survivor last came into view (see
//               FExplorationSuspicion). Never returns to Patrol directly.
//   Investigate Something was heard, or the survivor was seen and then lost.
//               Turns to face the stimulus first, then walks to the last
//               known location, looks around, gives up. Facing first matters
//               because sight follows the pawn's rotation: a noise made
//               across the room is looked at from where the enemy stands,
//               instead of only once it has walked around the furniture.
//   Chase       The survivor is confirmed. Moves at ChaseSpeed and repaths.
//               Losing sight does not end the chase until MemorySeconds pass.
//   Baited      A type that can smell smelled a scent bait while patrolling
//               or investigating (ScentBaitRules::CanBeBaited); a chase and a
//               suspicion ignore baits. Walks to it, sight working as in
//               Investigate (a survivor in view opens a suspicion) and
//               hearing off, since the bait's scent would pull it straight
//               back from any noise. At the bait it turns to it and eats,
//               blind and deaf: only a survivor's scent takes it away, to a
//               chase. Several enemies eat the same bait. When the bait is
//               gone (eaten, or left too long), or cannot be reached, it
//               gives up back to Patrol, to its post or route; a bait it
//               could not reach (no path, or two walks that ended short of
//               it) is ignored from then on.
//   Catch       The survivor is within CatchDistance and
//               UExcursionEncounterSubsystem accepted the capture. The
//               capture sequence drives the body; the brain waits for
//               BeginKnockdown, Kill or FinishFeeding.
//   KnockedDown A bitten survivor pushed the enemy down. It lies for the
//               type's KnockdownSeconds, then chases that survivor again.
//   Staggered   Struck by a survivor: pushed back and stunned on its feet,
//               neither walking nor catching. Then chases whoever struck it,
//               noticed before or not.
//   Lying       On the floor like the dead, from the start. Sees and smells
//               nothing; a noise, or a survivor on their feet within
//               FExplorationLying::WakeDistance, makes it get up. Steps alone
//               are no noise to it, short of somebody running. Once up it
//               investigates where that was.
//   Dead        Killed by a safeguard. Never acts again.
//
// While a player capture freezes the world, this controller's time dilation
// is zero and Tick does nothing.
//
// Doors: a latched door pauses the enemy's move at its nav link and tells it
// through IDoorAgent. The enemy knocks there, in whatever state its path
// crosses the door (Chase, Investigate, Patrol), without changing state:
// a knock every KnockIntervalSeconds, a place noise other enemies come to,
// and after the door's BreakSeconds it breaks the door and walks on. Counted
// in Tick, so a capture freeze stops it. Knocking is not searching: the
// investigation's give-up time does not run meanwhile. Anything that moves
// the enemy elsewhere (a survivor seen, smelled, a new noise) takes it away
// from the door like from anywhere else; the knocking done so far is kept
// for that door until it opens or breaks, or the enemy goes back to patrol.
//
// Nobody stops in a doorway (FDoorwayCrossing, shared with the follower): an
// enemy entering Patrol, Suspicious or Investigate while crossing a doorway
// (or Baited) changes state (and signals) at once, but only stops, or starts
// the patrol,
// and only runs the new state, once it is out (DoesStateWaitForDoorway).
// A move that ends inside the doorway it crossed walks on to the link end.
//
// No capture without a free line (CaptureLine::FindBlock): within
// CatchDistance, a closed, latched or locked door between the enemy and its
// target (ADoor::FindClosedDoorBetween), the solid leaf of an open one
// (ADoor::FindSolidLeafBetween), or fixed scenery across the line between them
// (a wall, a door frame), holds the catch. The chase then heads
// for the target's own spot so its path runs through the door (the enemy
// opens it, or knocks until it breaks) or around the wall or the leaf.
//
// Escalation differs per sense: hearing only ever causes Investigate, sight
// needs TimeToConfirmSeconds of contact (spent in Suspicious, short losses
// inside the tolerance paused rather than reset) before it becomes a chase,
// and smell escalates immediately because by then the survivor is already
// close enough to touch. A place noise (another enemy's chase scream) is
// heard like any noise: the listener investigates where it came from, or holds it while
// Suspicious.
//
// The controller only changes state. What the player sees and hears of it
// is played by UExplorationEnemySignalComponent on the body.
//
// Targets: every survivor body counts (the player's survivor and recruited
// followers), but the enemy works on one at a time. Sight confirms the
// closest survivor in view and sticks with it while it stays in view (or,
// while Suspicious, inside the sight loss tolerance; if another survivor is in
// view meanwhile, it moves to that one and keeps the confirmation); a chase
// sticks with its target until it is lost, whoever else shows up.
//
// The controller never resolves a capture. It reports the catch to
// UExcursionEncounterSubsystem, which decides the outcome and calls back.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API AExplorationEnemyController : public AAIController, public IDoorAgent
{
	GENERATED_BODY()

public:

	AExplorationEnemyController();

	// --- Capture callbacks, called by UExcursionEncounterSubsystem ---

	// A bitten survivor pushed the enemy down. Lies for Seconds, then chases
	// ChaseTargetAfter again with the tracking grace window open.
	void BeginKnockdown(float Seconds, AActor* ChaseTargetAfter);

	// Killed by a safeguard, or shot.
	void Kill();

	// A shot, which every one of them hears, wherever it is: goes to see, as for
	// any noise, and leaves a bait for it. Who already hunts somebody goes on.
	void HearShot(const FVector& At, AActor* Source);

	// --- Strike, called by UExcursionStrikeComponent ---

	// Pushes the enemy by Push (horizontal, cut short at the end of the
	// navmesh) and stuns it for Seconds; then it chases Striker. Nothing
	// happens to one that CanBeStaggered refuses.
	void Stagger(float Seconds, const FVector& Push, AActor* Striker);

	// Guards where it stands from now on, facing the way it does.
	void TakePost();

	// False during a capture, on the ground and dead.
	bool CanBeStaggered() const;

	static bool CanStateBeStaggered(EExplorationEnemyState State);

	// Done devouring a follower. Goes to the last place it sensed the
	// player, however old, or back to patrol when it never sensed them.
	void FinishFeeding();

	virtual void OnPossess(APawn* InPawn) override;

	virtual void OnUnPossess() override;

	virtual void Tick(float DeltaTime) override;

	virtual void OnMoveCompleted(FAIRequestID RequestID, const FPathFollowingResult& Result) override;

	// --- IDoorAgent ---

	virtual void HandleDoorBarred(ADoor* Door) override;

	virtual void HandleDoorCrossing(ADoor* Door, const FVector& Exit) override;

	// True for the states whose start waits until the pawn is out of a
	// doorway it is crossing: those that stop it or send it somewhere new
	// (Idle, Patrol, Suspicious, Investigate, Baited). A chase repaths once out on
	// its own and must still catch; the capture states place the body.
	static bool DoesStateWaitForDoorway(EExplorationEnemyState State);

	// How long Target has to be in view: longer for somebody light on their feet.
	float GetSecondsToConfirm(const AActor* Target) const;

protected:

	// How close the pawn must get to a patrol destination to count as arrived.
	UPROPERTY(EditDefaultsOnly, Category = "Exploration AI", meta = (ClampMin = "1.0"))
	float MoveAcceptanceRadius = 50.0f;

	// How often a chase re-issues its move order. The survivor is moving, so
	// a path computed once goes stale; repathing every frame is wasteful.
	UPROPERTY(EditDefaultsOnly, Category = "Exploration AI", meta = (ClampMin = "0.05"))
	float ChaseRepathInterval = 0.25f;

private:

	UPROPERTY(VisibleAnywhere, Category = "Exploration AI")
	TObjectPtr<UExplorationPerceptionComponent> EnemyPerceptionComponent = nullptr;

	// --- State machine ---

	void EnterState(EExplorationEnemyState NewState);

	void TickPatrol(float DeltaTime);

	// Focus is the survivor sight is confirming, or null while it is out of
	// view. Advances the window: confirms, tolerates the loss, or gives up
	// on it and investigates.
	void TickSuspicious(float DeltaTime, AActor* Focus);

	// Sight confirmed Target: chase it.
	void ChaseConfirmedTarget(AActor* Target);

	void TickInvestigate(float DeltaTime);
	void TickChase(float DeltaTime);
	void TickKnockdown(float DeltaTime);
	void TickStagger(float DeltaTime);
	void TickBaited(float DeltaTime);
	void TickLying(float DeltaTime);

	// A shot heard while it could do nothing about it.
	void TickShotForLater();

	// Gets up, to look for what is there.
	void WakeUp(const FVector& Where, const AActor* Who);

	// --- Patrol helpers ---

	void StartPatrol();
	void TickStationaryScan(float DeltaTime);
	void AdvanceRoute();
	void PickWanderDestination();

	// Walks a Stationary enemy back to its post and turns it to its placed
	// rotation. Returns true once it is there and the scan may run.
	bool UpdateReturnToPost(float DeltaTime);

	// True once the pawn is within MoveAcceptanceRadius of its current goal, or
	// once the move request has finished for any reason.
	bool HasReachedDestination() const;

	// Turns the pawn towards TargetYaw at the type's turn rate. Returns true
	// when it already is within ToleranceDegrees.
	bool TurnTowardsYaw(float TargetYaw, float ToleranceDegrees, float DeltaTime);

	// --- Investigate ---

	// Resets the travel/search sub-state. Called on entering Investigate and
	// whenever a new stimulus re-targets an investigation in progress.
	void BeginInvestigation();

	// Turns the pawn towards FaceTarget. Returns true when it is facing it,
	// close enough, or has spent its time budget trying.
	bool UpdateStimulusFacing(float DeltaTime);

	// Shared by Wander and the search phase. Returns false when no point was
	// found or the move request failed.
	bool MoveToRandomReachablePoint(const FVector& Origin, float Radius);

	// --- Baited ---

	// Resets the walk to the bait. Called on entering Baited.
	void BeginBait();

	// At the bait and facing it: starts eating.
	void StartEating();

	// Leaves Baited for Patrol. Reason is for the log only. When Ignore is
	// set, that bait no longer pulls this enemy.
	void GiveUpBait(const TCHAR* Reason, AExcursionScentBait* Ignore = nullptr);

	// --- Doors ---

	// Knocks at KnockDoor while the move is paused there, and breaks it in
	// time. Does nothing while the enemy is not at that door.
	void TickDoorKnock(float DeltaTime);

	// True while the move is paused at the latched KnockDoor.
	bool IsKnocking() const;

	void ForgetDoorKnock();

	// True when the current state waits to start until the pawn is out of
	// the doorway it is crossing (see DoesStateWaitForDoorway). Tick then
	// runs StartStateAfterDoorway.
	bool DeferStateStartToDoorwayExit();

	// What the current state does on entry once out of the doorway: start
	// the patrol, or stop.
	void StartStateAfterDoorway();

	// --- Perception handlers ---

	void HandleSurvivorSensed(AActor* Survivor, const FVector& StimulusLocation, EExplorationSenseChannel Channel);
	void HandleSurvivorLost(AActor* Survivor);
	void HandlePlaceNoiseHeard(AActor* Source, const FVector& NoiseLocation);
	void HandleScentBaitSensed(AExcursionScentBait* Bait);

	// True in the states a noise can move: Idle, Patrol and Investigate
	// (ScentBaitRules::CanReactToNoise).
	bool CanReactToNoise() const;

	// A suspicious enemy does not move for a noise: it keeps the most recent
	// one for when the window ends unconfirmed. Source is for the log only.
	void HoldNoise(const FVector& NoiseLocation, const AActor* Source);

	// Shared by every heard noise: investigate the most recent stimulus, or
	// re-target the investigation in progress. Ignored outside the states
	// CanReactToNoise accepts.
	void ReactToNoise();

	// --- Cached context ---

	TWeakObjectPtr<AExplorationEnemyCharacter> ControlledEnemy;

	UPROPERTY()
	TObjectPtr<const UExplorationEnemyDefinition> Definition = nullptr;

	TWeakObjectPtr<AActor> ChaseTarget;

	// Rotation the pawn held on possess. Anchor for the stationary scan and the
	// pose a giving-up enemy returns to.
	FRotator HomeRotation = FRotator::ZeroRotator;

	// --- Timers ---

	// Sight contact with ConfirmTarget, and while Suspicious the sight loss
	// tolerance and the held noise. Contact resets whenever sight drops
	// outside the tolerance or a target is acquired outside a window; inside
	// a window, switching to another survivor keeps it.
	FExplorationSuspicion Suspicion;

	// How exposed Target is to this enemy right now (1 in the open, less while
	// it peeks out of cover): how fast the confirmation grows.
	float ReadExposure(const AActor* Target);

	// For the log: the confirmation is being slowed down.
	bool bConfirmationSlowed = false;

	// Survivor whose sight contact is being accumulated.
	TWeakObjectPtr<AActor> ConfirmTarget;

	// Seconds left on the ground after a bite.
	float KnockdownLeft = 0.0f;

	// Seconds until one that was lying is up. 0 while nothing woke it.
	float RiseLeft = 0.0f;

	TOptional<FVector> ShotForLater;

	// Survivor to chase again once back on its feet.
	TWeakObjectPtr<AActor> KnockdownChaseTarget;

	// How much of Push there is navmesh for.
	FVector FindStaggerPush(const FVector& Push) const;

	// Seconds left stunned after a strike.
	float StaggerLeft = 0.0f;

	// What the strike still has to push.
	FVector StaggerPushLeft = FVector::ZeroVector;

	// Who struck, to chase once recovered.
	TWeakObjectPtr<AActor> StaggerChaseTarget;

	// Struck halfway through a door: the move goes on when it recovers.
	bool bMovePausedByStagger = false;

	// Seconds since the survivor was last sensed by any channel while chasing.
	float TimeSinceLastContact = 0.0f;

	// Seconds spent standing at an investigated location.
	float InvestigateElapsed = 0.0f;

	// Countdown for the pause at a waypoint or wander destination.
	float WaitRemaining = 0.0f;

	float TimeSinceRepath = 0.0f;

	// --- Patrol state ---

	int32 CurrentWaypointIndex = 0;

	// Direction of the stationary scan sweep: 1 or -1.
	float ScanDirection = 1.0f;

	// Current yaw offset from HomeRotation during a stationary scan.
	float ScanOffsetDegrees = 0.0f;

	// Placed pawns are possessed inside PostInitializeComponents, before any
	// BeginPlay has run. Patrol waits for the first tick so the pawn's home
	// location and the navigation system are both ready.
	bool bPatrolStartPending = false;

	// A Stationary enemy walking back to its post after giving up.
	bool bReturningToPost = false;

	// A Stationary enemy turning back to HomeRotation before its scan resumes.
	bool bRestoringHomeRotation = false;

	// Point the search is centred on: the last known location at the moment
	// the investigation began.
	FVector SearchAnchor = FVector::ZeroVector;

	bool bInvestigateMoveIssued = false;

	// The enemy is standing still, turning towards the stimulus.
	bool bFacingStimulus = false;

	float FaceStimulusElapsed = 0.0f;

	FVector FaceTarget = FVector::ZeroVector;

	bool bIsSearching = false;

	// --- Baited state ---

	// The bait this enemy walks to or eats.
	TWeakObjectPtr<AExcursionScentBait> TargetBait;

	bool bBaitMoveIssued = false;

	// A walk that ended short of the bait is tried once more before the
	// bait is ignored.
	bool bBaitMoveRetried = false;

	// Baits it could not reach; they no longer pull it.
	TSet<TWeakObjectPtr<AExcursionScentBait>> IgnoredBaits;

	// --- Door state ---

	// The latched door this enemy's move is paused at, or last was.
	TWeakObjectPtr<ADoor> KnockDoor;

	// Knocking done at each latched door, kept until the door opens or
	// breaks, or the enemy goes back to patrol.
	TMap<TWeakObjectPtr<ADoor>, FDoorKnock> DoorKnocks;

	// The current state was entered while crossing a doorway: it starts
	// once the pawn is out.
	bool bStateStartAfterDoorway = false;

	FDoorwayCrossing DoorwayCrossing;

	// What holds up the catch of the chase target within CatchDistance, and
	// the door or scenery actor doing it, for the log.
	ECaptureLineBlock CatchBlock = ECaptureLineBlock::None;

	TWeakObjectPtr<const AActor> CatchBlocker;
};