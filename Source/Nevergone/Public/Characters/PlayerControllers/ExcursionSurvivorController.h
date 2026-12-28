// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "EngineTools/AINavLinks.h"
#include "Interfaces/DoorAgent.h"
#include "Types/FollowerOrderTypes.h"
#include "ExcursionSurvivorController.generated.h"

class ACharacter;
class ADoor;
class AExcursionSurvivorNPC;
class UExplorationModeComponent;
enum class EExcursionSurvivorState : uint8;

// ---------------------------------------------------------------------------
// AExcursionSurvivorController
//
// The brain of a rescued survivor. While the survivor is Following, it does
// two things:
//
//   Follow  Walks toward the player-controlled survivor and stops at
//           StopDistance. Starts again only past ResumeDistance, so small
//           steps by the player do not make the follower twitch.
//   Mimic   Copies the player's crouch and sprint after MimicDelaySeconds.
//           Speed comes from the follower's own UExplorationModeComponent,
//           the same component with the same numbers as the player's, so the
//           gap does not close while the player walks: the follower only
//           catches up when the player stops. Running to catch up would make
//           noise the player did not choose.
//
//   Hide    When the player takes cover, so does the follower, against the
//           nearest cover that is not the player's own place; with none near,
//           it crouches where it is. It comes out when the player does. No
//           camera and no sound mix: its cover is only a body behind
//           something, seen and heard by the same rules as the player's.
//
// While Waiting the follower stops, keeps the stance it had and lets go of
// the sprint. Stamina and panting belong to its own component and keep
// working in every state.
//
// While Ordered it walks to the point of the order, or to the use point of
// what it was sent to work (IFollowerOperable), in the stance the player had
// when giving the order, instead of mimicking. An order to a point ends in a
// wait there, and one to a cover in a wait behind it, until called. An order to
// do something (the thing, once) ends in following again, done or not: no way there, the thing gone. Except when the way back
// to the player goes through a latch on its side (any door), or through the
// order's own door left shut: it waits.
//
// The follower never stands still in a doorway: the doorway is carved out of
// the navmesh, and a path started from there can begin on either side of the
// door. Told to wait halfway through, it finishes crossing first. A follow
// move that reaches StopDistance halfway through walks straight on to the
// link end it was heading to (the door tells it, IDoorAgent). Both rules
// live in FDoorwayCrossing, shared with the enemies.
//
// A latched door in its way: from the latch side the follower takes the latch
// off and goes through (WorksLatches); from the other side it waits, its move
// paused by the door, until somebody opens it.
//
// The leader is read from player 0 every tick instead of cached, so swapping
// the party leader mid-excursion needs no notification.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API AExcursionSurvivorController : public AAIController, public IDoorAgent
{
	GENERATED_BODY()

public:

	AExcursionSurvivorController();

	virtual void OnPossess(APawn* InPawn) override;

	virtual void OnUnPossess() override;

	virtual void Tick(float DeltaTime) override;

	virtual void OnMoveCompleted(FAIRequestID RequestID, const FPathFollowingResult& Result) override;

	// --- IDoorAgent ---

	// Nothing to do at a door barred to it: the follower waits there.
	virtual void HandleDoorBarred(ADoor* Door) override {}

	// A latch in the way comes off, whether it follows or walks an order.
	virtual bool WorksLatches() const override { return true; }

	virtual void HandleDoorCrossing(ADoor* Door, const FVector& Exit) override;

protected:

	// Distance to the leader at which the follower stops walking.
	UPROPERTY(EditDefaultsOnly, Category = "Survivor AI", meta = (ClampMin = "0.0"))
	float StopDistance = 200.0f;

	// Distance at which a stopped follower starts walking again. Kept above
	// StopDistance so the follower does not start and stop on every step.
	UPROPERTY(EditDefaultsOnly, Category = "Survivor AI", meta = (ClampMin = "0.0"))
	float ResumeDistance = 300.0f;

	// Reaction time before a change of stance is copied. Reads as a person
	// reacting instead of a mirror.
	UPROPERTY(EditDefaultsOnly, Category = "Survivor AI", meta = (ClampMin = "0.0"))
	float MimicDelaySeconds = 0.3f;

	// How far from the follower, and from the player, it looks for a cover to
	// hide at, and the longest walk it takes to one.
	UPROPERTY(EditDefaultsOnly, Category = "Survivor AI|Cover", meta = (ClampMin = "0.0", Units = "cm"))
	float HideSearchRadius = 450.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Survivor AI|Cover", meta = (ClampMin = "0.0", Units = "cm"))
	float HideMaxWalk = 900.0f;

	// Nearer than this to the player is the player's own place.
	UPROPERTY(EditDefaultsOnly, Category = "Survivor AI|Cover", meta = (ClampMin = "0.0", Units = "cm"))
	float HideMinLeaderDistance = 90.0f;

	// The player went on to another cover: farther than this, it hides again
	// nearer.
	UPROPERTY(EditDefaultsOnly, Category = "Survivor AI|Cover", meta = (ClampMin = "0.0", Units = "cm"))
	float HideLeaveDistance = 800.0f;

	// No cover farther than this from the player is hiding with them. Kept
	// below HideLeaveDistance, or it would leave one as soon as it got there.
	UPROPERTY(EditDefaultsOnly, Category = "Survivor AI|Cover", meta = (ClampMin = "0.0", Units = "cm"))
	float HideMaxLeaderDistance = 600.0f;

	// With none found, or none reached, it looks again this often.
	UPROPERTY(EditDefaultsOnly, Category = "Survivor AI|Cover", meta = (ClampMin = "0.1", Units = "s"))
	float HideRetrySeconds = 1.0f;

	// How close to the point of an order the follower gets.
	UPROPERTY(EditDefaultsOnly, Category = "Survivor AI", meta = (ClampMin = "1.0"))
	float OrderAcceptanceRadius = 20.0f;

private:

	void HandleSurvivorStateChanged(AExcursionSurvivorNPC* Survivor, EExcursionSurvivorState NewState);

	// --- Orders ---

	enum class EOrderPhase : uint8
	{
		None,

		// Given, not walking for it yet: it may be crossing a doorway.
		Pending,

		// Its move was requested.
		Moving,
	};

	void HandleOrderGiven(AExcursionSurvivorNPC* Survivor, const FFollowerOrder& Order);

	void TickOrder();

	// Requests the order's move. False when there is no way there.
	bool StartOrderMove();

	// At the end of the order's move: uses what it was sent to use, and ends
	// the order.
	void CompleteOrder();

	// Ends the order without carrying it out.
	void AbandonOrder(const TCHAR* Reason);

	// Leaves the order behind: follows again or waits.
	void EndOrder();

	// Whether the order ends in following again, given the shut doors on the
	// way to the leader. Logs the door it stays for.
	bool ShouldFollowNow() const;

	void ClearOrder();

	// Stops now, or once out of the doorway it is crossing.
	void StopOutsideDoorway();

	FFollowerOrder CurrentOrder;

	EOrderPhase OrderPhase = EOrderPhase::None;

	FAIRequestID OrderMoveRequest;

	bool bOrderMoveSucceeded = false;

	// --- Hiding with the player ---

	enum class EHidePhase : uint8
	{
		None,

		// Walking to the cover it chose.
		Moving,

		InCover,

		// No cover near: crouched where it was, or following crouched when the
		// player is too far.
		InTheOpen,
	};

	// Takes over following while the player is in cover. False when there is
	// nothing to hide for.
	bool TickHide(float DeltaTime, const ACharacter& Leader);

	// Walks to the best cover near. False, with nothing changed, when there is
	// none.
	bool TryHide(const ACharacter& Leader);

	bool PickHidingSpot(const ACharacter& Leader);

	// Leaves whatever hiding was going on.
	void StopHiding();

	EHidePhase HidePhase = EHidePhase::None;

	// Where it hides, and which way the cover is from there.
	FVector HideStand = FVector::ZeroVector;
	FVector HideToward = FVector::ZeroVector;

	// How long the player's cover has disagreed with the hiding: the same
	// reaction time as any other change of stance.
	float HideReaction = 0.0f;

	// Until it may look for a cover again.
	float HideRetryLeft = 0.0f;

	// How long its walk to the cover has stood still, at a door that does not
	// open.
	float HideHeldUp = 0.0f;

	// Covers it could not get into since the player took cover.
	TArray<FVector> HideFailed;

	// Sent to wait in a cover: should it be lost, crouched is the next best.
	bool bWaitsInCover = false;

	void TickFollow(ACharacter* Leader);

	void TickMimic(float DeltaTime, const ACharacter* Leader);

	// Pushes a stance into the follower's pawn and exploration mode. Safe to
	// call every tick: it only acts on what differs.
	void ApplyStance(bool bCrouched, bool bSprinting);

	// Re-reads everything cached about the leader when player 0's pawn is a
	// different one than last tick.
	void RefreshLeader(ACharacter* Leader);

	ACharacter* GetLeader() const;

	// True while walking a nav link, or walking out of a doorway.
	bool IsCrossingDoorway() const;

	// A stop asked while crossing a doorway: done once the pawn is out.
	bool bStopAfterNavLink = false;

	// Never standing still in a doorway, same rule as the enemies.
	FDoorwayCrossing DoorwayCrossing;

	TWeakObjectPtr<AExcursionSurvivorNPC> ControlledSurvivor;

	// The follower's own moveset. Sprint goes through it so stamina and
	// panting apply to the follower exactly as they do to the player.
	TWeakObjectPtr<UExplorationModeComponent> SurvivorMode;

	TWeakObjectPtr<ACharacter> CachedLeader;

	TWeakObjectPtr<UExplorationModeComponent> LeaderMode;

	// Stance being copied. Applied once the delay runs out.
	bool bTargetCrouched = false;

	bool bTargetSprinting = false;

	float StanceDelayLeft = 0.0f;
};
