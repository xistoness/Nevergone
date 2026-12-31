// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "AITypes.h"
#include "GameFramework/Actor.h"
#include "Interfaces/FollowerOperable.h"
#include "Interfaces/Interactable.h"
#include "Interfaces/SaveParticipant.h"
#include "Types/DoorTypes.h"
#include "Door.generated.h"

class USceneComponent;
class UStaticMeshComponent;
class USphereComponent;
class UBoxComponent;
class UCoverSpotComponent;
class UDoorLeafNavComponent;
class UInteractableComponent;
class USaveableComponent;
class UItemDefinition;
class UNoiseDefinition;
class UNavLinkCustomComponent;
class UPathFollowingComponent;
class ADoor;
class AExcursionSurvivorNPC;
enum class EExcursionSurvivorState : uint8;

// A shut door (closed, latched or locked) a path goes through.
struct FDoorOnPath
{
    ADoor* Door = nullptr;

    // The path comes to the door from its latch side.
    bool bOnLatchSide = false;
};

// ---------------------------------------------------------------------------
// ADoor
//
// Placed actor that represents a door in the exploration mode, crossable by
// the player and by AI (enemies and the follower).
// Implements:
//   - IInteractable    — the player's interact: unlock with the key, open,
//                        close; held on the latch side, the latch.
//   - IFollowerOperable — a follower ordered to the door: works the latch,
//                        or holds it shut when there is no latch on its side.
//                        What it will do is settled when the order
//                        is given (DoorRules::ResolveFollowerOrder) and carried
//                        out on arrival (ResolveFollowerArrival).
//   - ISaveParticipant — persists the bIsUnlocked flag via SaveableComponent.
//
// State machine (the door stays as it was left):
//
//    +-------+ has key  +--------+   open    +------+
//    |Locked | -------> | Closed | <-------> | Open |
//    +-------+   (key   +--------+   close   +------+
//        |     consumed)  ^    |   (jolts while somebody
//        |                |    |    stands in the doorway)
//        +-- no key:      |    | hold, latch side (an open door closes first)
//            locked       |    v
//            feedback   +---------+  enemy knocks   +--------+
//                       | Latched | --------------> | Broken |
//                       +---------+  BreakSeconds   +--------+
//
//   Closed <-> Held: the follower, ordered to a door with no latch on its
//   side, closes it and holds it shut (HeldBy). It lets go when the player
//   opens the door, a new order comes, it is called back, it dies or it
//   strays further than HoldReleaseRadius. An enemy knocks at a held door
//   like at a latched one and breaks it the same way (Held -> Broken).
//
//   Open never re-locks; bIsUnlocked is one-way. Latched opens from the
//   latch side only (a tap unlatches and opens, a hold only unlatches; a
//   follower in the way does both too); from the other side it jolts.
//   Held opens for the player from either side.
//   Broken stays open for the rest of the
//   excursion. Neither the latch nor a broken door is saved: the excursion
//   never saves halfway.
//
// Player and AI share TryOpen / TryClose. The player reaches them through
// Interact, which is also the only path that spends the player's key and
// works the latch (DoorRules::ResolveInteraction). AI reaches them through
// the nav link and never calls Interact; a follower ordered to the door
// works it through IFollowerOperable.
//
// AI navigation: the navmesh stays static and the collision box carves the
// doorway out of it. DoorNavLink is a smart link across the carve. When an
// agent's path reaches it, DoorRules::ResolveAgentPassage decides by state:
// walk through (Open, Broken), stop, open after AgentOpenDelaySeconds and
// walk through (Closed; Latched too for an agent that works latches and
// stands on the latch side, which takes the latch off as it opens), stop and
// wait (Latched: the controller hears it through IDoorAgent, and an enemy
// knocks until TryBreak), or never offered to pathfinding (Locked, link off).
//
// The leaf swing is C++: DoorMesh yaws OpenAngleDegrees around its pivot
// (the hinge) over SwingDurationSeconds, always away from whoever opened
// it. The leaf only answers queries (interact trace, sight, sweeps): the open
// leaf is what the player interacts with to close it. BP_OnDoorOpening
// / BP_OnDoorClosing stay as hooks for extra effects, not for the swing.
// A jolt (closing on somebody, pushing a latched door) is a short offset on
// top of the swing, JoltAngleDegrees out and back in JoltDurationSeconds,
// with no collision of its own.
//
// Solid leaf (IsLeafSolid): at rest open or broken, the leaf blocks bodies and
// thrown objects, holds a capture and takes its floor away from the paths
// (UDoorLeafNavComponent). One state feeds all of them, and the cover too.
// While it swings or jolts it goes through whoever is there and pushes nobody,
// and it does not become solid until nobody alive is inside it. It never
// counts for hearing occlusion.
//
// Cover: the solid leaf of an open door is cover on the face away from the
// doorway (IsLeafCover), with a slit at the hinge to peek through. Broken it
// is not.
//
// Every door noise is emitted with the door as its source: the door never
// counts as a wall for its own noise.
//
// Capture: a closed, latched or locked door between an enemy and its victim
// stops the capture (FindClosedDoorBetween), and the enemy goes through the
// door first, the way it always does. So does the solid leaf of an open or
// broken one (FindSolidLeafBetween), which it goes around like a wall.
//
// Component layout:
//   Root (USceneComponent)
//   ├── DoorMesh          (UStaticMeshComponent — the swinging leaf, QueryOnly)
//   ├── DoorCollisionBox  (UBoxComponent        — solid blocker, covers the whole doorway)
//   ├── InteractionSphere (USphereComponent     — QueryOnly trace volume)
//   ├── DoorNavLink       (UNavLinkCustomComponent — not a scene component)
//   └── LeafNavComponent  (UDoorLeafNavComponent   — not a scene component)
//
// The box is what seals the doorway: a leaf mesh without collision (or with
// the wrong one) never lets a pawn through. While closed, the box also blocks
// enemy sight and counts as a wall for hearing occlusion; while open it has
// no collision at all; the swung-aside leaf blocks sight and the interact
// trace, bodies and thrown objects once solid, and the camera while the player
// hides behind it.
//
// The SceneComponent root keeps the actor pivot independent from the mesh
// pivot — the swing rotates DoorMesh around its hinge without dragging the
// box or the sphere along. The actor pivot need not sit on the floor: the
// nav link ends find the floor themselves.
// ---------------------------------------------------------------------------
UCLASS(Blueprintable)
class NEVERGONE_API ADoor : public AActor,
                            public IInteractable,
                            public IFollowerOperable,
                            public ISaveParticipant
{
    GENERATED_BODY()

public:

    ADoor();

    // -----------------------------------------------------------------------
    // IInteractable
    // -----------------------------------------------------------------------
    virtual void Interact_Implementation(AActor* Interactor) override;

    // Holding interact works the latch, from the latch side only.
    virtual bool CanInteractHold(const AActor* Interactor) const override;
    virtual void InteractHold(AActor* Interactor) override;

    // -----------------------------------------------------------------------
    // IFollowerOperable
    // -----------------------------------------------------------------------
    virtual bool CanFollowerOperate(const APawn* Follower) const override;

    // The nav link end on the side Follower is on: the one it reaches
    // without crossing the door.
    virtual bool GetFollowerUsePoint(const APawn* Follower, FVector& OutPoint) const override;

    virtual EFollowerAction PlanFollowerAction(const APawn* Follower) const override;

    virtual void OperateAsFollower(APawn* Follower, EFollowerAction Action) override;

    // -----------------------------------------------------------------------
    // ISaveParticipant
    // -----------------------------------------------------------------------
    virtual void WriteSaveData_Implementation(FActorSaveData& OutData) const override;
    virtual void ReadSaveData_Implementation(const FActorSaveData& InData) override;
    virtual void OnPostRestore_Implementation() override;

    // -----------------------------------------------------------------------
    // Open / close — shared by the player (through Interact) and AI
    // -----------------------------------------------------------------------

    // Opens a Closed door. The noise is attributed to Opener. True when the
    // door is open afterwards (already open or broken counts); false while
    // Locked or Latched. Never touches the key or the latch: that is
    // Interact's job.
    bool TryOpen(AActor* Opener);

    // Closes an Open door. While a pawn stands in the doorway the leaf jolts
    // instead (a noise attributed to Closer) and it fails. True when the
    // door is closed afterwards (already closed counts); false when broken.
    bool TryClose(AActor* Closer);

    // A latched or held door gives way to Breaker: Broken, open for good,
    // every waiting agent walks through. False unless it CanBeBroken.
    bool TryBreak(AActor* Breaker);

    // For one placed by code: bolted from that side, if any, or locked, for whoever
    // has Key; Prompt is what is said to who has not. Its state comes with
    // OnPostRestore, after what a save has for it.
    void SetUp(EDoorLatchSide Side, const TSoftObjectPtr<UItemDefinition>& Key = nullptr, const FText& Prompt = FText());

    // As it was left in a visit before: at once, in silence and without anybody
    // at it. Swing is what GetSwing said then. After OnPostRestore, with the
    // paths made. A held door comes back shut.
    void PutBack(EDoorState State, float Swing);

    // Where the leaf is going, or stays: degrees from shut.
    float GetSwing() const { return TargetSwingYaw; }

    // Whether paths may go through it, until its state next changes. For a walker
    // that does not wait in front of a bolted door (UBuildingBotSubsystem).
    void SetOnPaths(bool bOnPaths);

    // True while a pawn's capsule overlaps the box (the doorway), or an
    // agent is walking the nav link through it.
    bool IsDoorwayOccupied() const;

    // True while this agent's move is paused at the door, waiting for it.
    bool IsAgentWaiting(const UPathFollowingComponent* PathFollowing) const;

    // True while Pawn stands between the two ends of the nav link, inside
    // the doorway carved out of the navmesh.
    bool IsInDoorway(const AActor* Pawn) const;

    // True when Point lies in the doorway, by the rule IsInDoorway uses for
    // pawns (the span of the nav link across the door, the box's width along
    // it), with Margin added all around. Whatever the state of the door.
    bool IsPointInDoorway(const FVector& Point, float Margin) const;

    // Where every door noise sounds: the centre of the box (the doorway).
    FVector GetNoiseLocation() const;

    // True when this door is closed, latched or locked and the straight line
    // from From to To goes through its doorway. Decided by the door's state
    // and its box, never by a collision channel. The open leaf is asked apart
    // (FindSolidLeafBetween).
    bool BlocksCaptureBetween(const FVector& From, const FVector& To) const;

    // Every shut door Walker's path to Goal goes through; none when there is
    // no path. With bAllowPartial a path that stops short counts, and the doors
    // are the ones it goes through. The latch side is judged where the path
    // comes to each door, not where Walker stands: from another room the door
    // plane says nothing.
    static TArray<FDoorOnPath> FindShutDoorsOnPath(const APawn* Walker, const FVector& Goal, bool bAllowPartial);

    // The first door in World that BlocksCaptureBetween From and To, or null.
    static ADoor* FindClosedDoorBetween(const UWorld* World, const FVector& From, const FVector& To);

    // The first door in World whose solid leaf the line from From to To goes
    // through, or null.
    static ADoor* FindSolidLeafBetween(const UWorld* World, const FVector& From, const FVector& To);

    // How long an enemy knocks at the latched door before it breaks.
    float GetBreakSeconds() const { return BreakSeconds; }

    // -----------------------------------------------------------------------
    // Read access
    // -----------------------------------------------------------------------

    UFUNCTION(BlueprintPure, Category = "Door")
    EDoorState GetState() const { return CurrentState; }

    UFUNCTION(BlueprintPure, Category = "Door")
    bool IsLocked() const { return CurrentState == EDoorState::Locked; }

    UFUNCTION(BlueprintPure, Category = "Door")
    bool IsUnlocked() const { return bIsUnlocked; }

    UFUNCTION(BlueprintPure, Category = "Door")
    bool IsLatched() const { return CurrentState == EDoorState::Latched; }

    UFUNCTION(BlueprintPure, Category = "Door")
    bool IsHeld() const { return CurrentState == EDoorState::Held; }

    // An enemy knocking at it can break it down: latched or held.
    bool CanBeBroken() const { return DoorRules::CanBeBroken(CurrentState); }

    // The doorway blocker. The one non-mesh component allowed to muffle
    // noise: it stands for the closed leaf.
    const UBoxComponent* GetCollisionBox() const { return DoorCollisionBox; }

    bool IsLeaf(const UPrimitiveComponent* Component) const;

    // True while the leaf stops bodies, thrown objects, captures and paths
    // (DoorRules::IsLeafSolid).
    bool IsLeafSolid() const { return bLeafSolid; }

    // True while a survivor can hide behind the leaf: solid, and not broken.
    bool IsLeafCover() const;

    // True when a face of the leaf at Point looking along Normal is the one
    // towards the doorway, where nobody hides.
    bool IsFacingDoorway(const FVector& Point, const FVector& Normal) const;

protected:

    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void PostInitializeComponents() override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void Tick(float DeltaSeconds) override;

    // -----------------------------------------------------------------------
    // Configuration — designer-tweakable per placement
    // -----------------------------------------------------------------------

    // If true, the door starts in the Locked state on a fresh save.
    // If false, it starts in Closed (already unlocked).
    // Once unlocked, this field is irrelevant — bIsUnlocked drives the post-load state.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door|Config")
    bool bStartLocked = true;

    // Item required to unlock this door. Consumed (one-time use) on success.
    // If null AND bStartLocked is true, a warning is logged at BeginPlay:
    // nothing can unlock the door.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door|Config")
    TSoftObjectPtr<UItemDefinition> RequiredKey;

    // Message shown to the player when interacting with a Locked door without
    // the right key. Falls back to a generic "It's locked." if left empty.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door|Config")
    FText LockedPromptText;

    // Side of the doorway the latch is on, set per placed door. From that
    // side, holding interact puts the latch on or takes it off; from the
    // other side a latched door does not open for anybody. A follower whose
    // path crosses it from this side takes it off and goes through.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door|Config")
    EDoorLatchSide LatchSide = EDoorLatchSide::None;

    // Its latch is on when the level starts.
    bool bStartLatched = false;

    // -----------------------------------------------------------------------
    // AI
    // -----------------------------------------------------------------------

    // How long an agent (enemy or follower) stands at a closed door before
    // it opens and walks through. The same wait at a latched door for who
    // takes the latch off.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door|AI", meta = (ClampMin = "0.0", Units = "s"))
    float AgentOpenDelaySeconds = 0.6f;

    // How long an enemy knocks at the latched door before it breaks it,
    // counted in the enemy's own time. The knock rhythm belongs to the
    // enemy type (KnockIntervalSeconds).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door|AI", meta = (ClampMin = "0.0", Units = "s"))
    float BreakSeconds = 5.f;

    // Distance from the door plane to each end of the nav link. Both ends
    // must land on navmesh: past the carve of the box (half its thickness
    // plus the agent radius, 42). Changing it requires rebuilding paths.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door|AI", meta = (ClampMin = "0.0", Units = "cm"))
    float NavLinkHalfLength = 80.f;

    // How far the follower holding the door may stray before it lets go
    // (flat distance from the door's centre). Provisional value.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door|AI", meta = (ClampMin = "0.0", Units = "cm"))
    float HoldReleaseRadius = 250.f;

    // -----------------------------------------------------------------------
    // Swing
    // -----------------------------------------------------------------------

    // How far the leaf turns around its pivot when open.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door|Swing", meta = (ClampMin = "0.0", ClampMax = "180.0", Units = "deg"))
    float OpenAngleDegrees = 90.f;

    // Time for a full swing, open or closed.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door|Swing", meta = (ClampMin = "0.0", Units = "s"))
    float SwingDurationSeconds = 0.5f;

    // How far the leaf moves before it catches, when closed on somebody in
    // the doorway or pushed while latched.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door|Swing", meta = (ClampMin = "0.0", ClampMax = "45.0", Units = "deg"))
    float JoltAngleDegrees = 8.f;

    // Time for a whole jolt, out and back.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door|Swing", meta = (ClampMin = "0.0", Units = "s"))
    float JoltDurationSeconds = 0.3f;

    // -----------------------------------------------------------------------
    // Noises — sound for the player and noise for enemies, one asset each.
    // Authored on the Blueprint subclass, so a squeaky door and a quiet one
    // are different subclasses (or per-instance overrides). A null entry is
    // silent to both. Attributed to whoever moved the door: enemies hunt
    // the noise of a survivor body only, so an enemy opening a door is heard
    // by the player and by no other enemy. Knocking and breaking the door
    // are the enemy's own noises (its type's signals).
    // -----------------------------------------------------------------------

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door|Noise")
    TObjectPtr<UNoiseDefinition> LockedAttemptNoise;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door|Noise")
    TObjectPtr<UNoiseDefinition> UnlockNoise;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door|Noise")
    TObjectPtr<UNoiseDefinition> OpenNoise;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door|Noise")
    TObjectPtr<UNoiseDefinition> CloseNoise;

    // The leaf catching: closed on somebody in the doorway, or pushed while
    // latched.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door|Noise")
    TObjectPtr<UNoiseDefinition> JoltNoise;

    // The latch going on or coming off. For the player only: emitted with
    // the door as instigator, which no enemy hunts, like an enemy opening
    // the door. Must not carry a place-noise tag (Noise.Scream,
    // Noise.DoorKnock, Noise.DoorBreak, Noise.Device), which enemies hear
    // from anybody.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door|Noise")
    TObjectPtr<UNoiseDefinition> LatchNoise;

    // -----------------------------------------------------------------------
    // Components
    // -----------------------------------------------------------------------

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<USceneComponent> Root;

    // Door leaf, swung by C++. QueryOnly: blocks Visibility and Interactable,
    // pawns and thrown objects only while solid, never the camera nor hearing
    // occlusion. LeafNavComponent speaks to the navmesh for it.
    // BP subclass assigns the StaticMesh asset (with simple collision), with
    // its pivot on the hinge.
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UStaticMeshComponent> DoorMesh;

    // What is left of the leaf once an enemy breaks it down: the same leaf,
    // hanging from the same hinge. None keeps it whole.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Door|Config")
    TObjectPtr<UStaticMesh> BrokenLeaf;

    // Solid collider that does the actual pawn blocking. Must cover the whole
    // doorway; the C++ default is 120 wide, for a clear opening of at least
    // 110. Thickness along local X, which is also the axis the nav link
    // crosses. Toggled on/off by ApplyState.
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UBoxComponent> DoorCollisionBox;

    // Wider trigger volume for the interaction line trace. QueryOnly — never
    // physically obstructs anything, only returns hits to the trace. A trace
    // that starts inside it misses it: up close, the leaf is the target.
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<USphereComponent> InteractionSphere;

    // Smart link across the doorway, for AI pathfinding. Ends placed by
    // OnConstruction from the box and NavLinkHalfLength.
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UNavLinkCustomComponent> DoorNavLink;

    // Marks where the leaf opens to on the navmesh, for paths to go around it
    // while solid. Placed by code. Needs Build Paths like the nav link.
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UDoorLeafNavComponent> LeafNavComponent;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UInteractableComponent> InteractableComponent;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<USaveableComponent> SaveableComponent;

    // Marks the leaf as cover and holds the slit at its hinge, placed by code.
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UCoverSpotComponent> CoverSpotComponent;

    // -----------------------------------------------------------------------
    // Blueprint hooks — implement in BP subclass to drive visuals
    // -----------------------------------------------------------------------

    UFUNCTION(BlueprintImplementableEvent, Category = "Door|Visuals")
    void BP_OnDoorOpening();

    UFUNCTION(BlueprintImplementableEvent, Category = "Door|Visuals")
    void BP_OnDoorClosing();

    UFUNCTION(BlueprintImplementableEvent, Category = "Door|Visuals")
    void BP_OnUnlocked();

    UFUNCTION(BlueprintImplementableEvent, Category = "Door|Visuals")
    void BP_OnLockedAttempt();

    UFUNCTION(BlueprintImplementableEvent, Category = "Door|Visuals")
    void BP_OnDoorBroken();

private:

    // -----------------------------------------------------------------------
    // Runtime state — never directly editable in the editor
    // -----------------------------------------------------------------------

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Door|State", meta = (AllowPrivateAccess = "true"))
    EDoorState CurrentState = EDoorState::Locked;

    UPROPERTY()
    bool bIsUnlocked = false;

    static const FName SaveKey;

    // -----------------------------------------------------------------------
    // Internal — state transitions
    // -----------------------------------------------------------------------

    // Carries out what the player's interact or a follower's order resolved to.
    void ApplyInteraction(EDoorInteraction Interaction, AActor* Interactor);

    void HandleKeyInteraction(AActor* Interactor);
    void HandleUnlockAndOpen(AActor* Interactor);
    void HandleLockedAttempt(AActor* Interactor);

    // -----------------------------------------------------------------------
    // Holding (the follower)
    // -----------------------------------------------------------------------

    // Holder holds the closed door shut: Held. Nothing when Holder is not a
    // follower.
    void BeginHold(AActor* Holder);

    // Lets go for Reason and leaves the door closed.
    void ReleaseHold(const TCHAR* Reason);

    // Forgets the holder: its montage stops and its events are unbound. Does
    // not touch the state; SetState calls it on the way out of Held.
    void EndHold(const TCHAR* Reason);

    // Called every frame while held: lets go when the holder is gone or has
    // strayed further than HoldReleaseRadius.
    void TickHold();

    void HandleHolderStateChanged(AExcursionSurvivorNPC* Survivor, EExcursionSurvivorState NewState);
    void HandleHolderOrderGiven(AExcursionSurvivorNPC* Survivor, const FFollowerOrder& Order);

    // Who holds the door while it is Held (weak: the follower may be gone).
    TWeakObjectPtr<AExcursionSurvivorNPC> HeldBy;

    FDelegateHandle HolderStateHandle;
    FDelegateHandle HolderOrderHandle;

    // Sets the state and applies everything that follows from it, including
    // what agents already waiting at the door do now.
    void SetState(EDoorState NewState);

    // Applies the state to the components:
    // - Locked / Closed / Latched: box blocks; sphere accepts the interact trace.
    // - Open: box has no collision; sphere still accepts the trace.
    // - Broken: box and sphere have no collision, and the leaf stops taking
    //   the interact trace: nothing is left to interact with.
    // - Nav link on unless DoorRules says the door is a wall for AI.
    //
    // DoorMesh collision is otherwise never touched here: the leaf keeps its
    // own, and UpdateLeafSolid decides when it is solid.
    void ApplyState();

    // The box's thickness axis in actor space, flat: what the nav link
    // crosses and the leaf swings towards.
    FVector GetDoorwayAxis() const;

    // Signed distance of a world location from the doorway along
    // GetDoorwayAxis, and of an actor.
    float GetSideOfLocation(const FVector& Location) const;
    float GetSideOf(const AActor* Actor) const;

    bool IsOnLatchSide(const AActor* Actor) const;

    // Places the nav link ends across the box, each on the floor below it.
    // Only touches the link when the ends move: SetLinkData makes the
    // navigation rebuild around the door. A floor not found while the
    // editor is still loading the level leaves the link as it was saved and
    // places it again once the level is ready (ShouldDeferNavLinkPlacement).
    void PlaceNavLinkEnds();

    // Puts the slit of the open leaf at its pivot, the hinge.
    void PlaceHingeSlit();

    // Tells the navmesh the two places the leaf can open to: one per swing
    // direction, +1 first.
    void PlaceLeafFootprints();

    // True in the editor while traces cannot be trusted: the level is still
    // running its load-time construction (physics bodies are created after
    // it) or static meshes are still compiling.
    bool ShouldDeferNavLinkPlacement() const;

    // A placement was deferred and has not been placed since: construction
    // is not asked to run again until it is.
    bool bNavLinkPlacementDeferred = false;

    // -----------------------------------------------------------------------
    // Leaf swing
    // -----------------------------------------------------------------------

    // Sets the leaf's query-only collision (see DoorMesh), overriding any
    // value saved on the Blueprint or the placed instance.
    void ApplyLeafCollision();

    // Records the authored leaf rotation as the closed pose.
    void CaptureClosedLeaf();

    // +1 or -1: the swing direction that takes the leaf to the side of the
    // doorway opposite Opener. +1 when it cannot tell.
    float ChooseSwingSign(const AActor* Opener) const;

    // Swings the leaf towards NewTargetYaw (0 is closed), ticking until there.
    void StartSwing(float NewTargetYaw);

    // A jolt towards Sign (+1 or -1 yaw) on top of the current swing, with
    // the jolt noise attributed to JoltInstigator.
    void StartJolt(float Sign, AActor* JoltInstigator);

    void ApplyLeafRotation();

    // Ticking while the leaf moves, waits to become solid, or is held.
    void UpdateTickEnabled();

    bool IsLeafSwinging() const;

    // At rest away from the closed pose.
    bool IsLeafAtRestOpen() const;

    // A living pawn's capsule is inside the leaf, where it is now.
    bool IsLeafOccupied() const;

    // Decides whether the leaf is solid and tells everything that depends on
    // it. The only place that writes bLeafSolid.
    void UpdateLeafSolid();

    // Whether the leaf blocks bodies and thrown objects, from bLeafSolid.
    void ApplyLeafSolidCollision();

    bool bLeafSolid = false;

    // For the log: the leaf is at rest and somebody inside keeps it from
    // becoming solid.
    bool bLeafWaiting = false;

    // Closed leaf pose, relative to the root.
    FQuat ClosedLeafRotation = FQuat::Identity;

    // Current and target yaw of the leaf away from the closed pose.
    float SwingYaw = 0.f;
    float TargetSwingYaw = 0.f;

    // The jolt in progress: direction and time into it.
    bool bJolting = false;
    float JoltSign = 1.f;
    float JoltElapsed = 0.f;

    // Emits one of the door noises at GetNoiseLocation, attributed to
    // NoiseInstigator, with the door as its source. Hand is whoever works the
    // door with care, more or less of it; null for a noise no care changes.
    void EmitDoorNoise(const UNoiseDefinition* Noise, const TCHAR* DebugLabel, AActor* NoiseInstigator, const AActor* Hand = nullptr) const;

    // -----------------------------------------------------------------------
    // AI passage
    // -----------------------------------------------------------------------

    // Bound to DoorNavLink: an agent's path just reached the link.
    void HandleAgentReachedLink(UNavLinkCustomComponent* Link, UObject* PathComp, const FVector& DestPoint);

    // AgentOpenDelaySeconds after the first agent stopped at a door it can
    // open. A latched one is unlatched first, by who can.
    void HandleAgentOpenDelayElapsed();

    // Lets every waiting agent walk through and clears the open delay.
    void ReleaseWaitingAgents();

    // After a state change: a Closed door starts the open delay for agents
    // already waiting; a Latched one restarts it for those who can unlatch and
    // tells the others it is barred.
    void UpdateWaitingAgents();

    void StartAgentOpenTimer();

    // True when this agent works latches and stands on this door's latch side.
    bool CanAgentUnlatch(const UPathFollowingComponent* PathFollowing) const;

    // Tells the agent's controller, if it is an IDoorAgent, that the door is barred.
    void NotifyAgentBarred(UPathFollowingComponent* PathFollowing);

    // An agent at the link, the move request it had there and the link end
    // it is heading to. A new request (the agent changed its mind) makes the
    // entry stale.
    struct FAgentMove
    {
        TWeakObjectPtr<UPathFollowingComponent> PathFollowing;
        FAIRequestID RequestId;
        FVector Exit = FVector::ZeroVector;
    };

    // True while the agent is still paused on the request it had at the door.
    static bool IsStillWaiting(const FAgentMove& Agent);

    // Records an agent that walks the link now, dropping stale entries, and
    // tells its controller, if it is an IDoorAgent, where it comes out.
    void AddCrossingAgent(const FAgentMove& Agent);

    // True while the agent is still on the request it crossed with and has
    // not yet cleared the doorway (see IsDoorwayOccupied).
    bool IsStillCrossing(const FAgentMove& Agent) const;

    static AActor* GetAgentPawn(const UPathFollowingComponent* PathFollowing);

    // Agents paused at the closed or latched door, waiting for it to open.
    TArray<FAgentMove> WaitingAgents;

    // Agents released through the link, until they clear the doorway.
    TArray<FAgentMove> CrossingAgents;

    FTimerHandle AgentOpenTimerHandle;
};
