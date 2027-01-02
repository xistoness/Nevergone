// Copyright Xyzto Works


#include "Characters/PlayerControllers/ExplorationEnemyController.h"

#include "Nevergone.h"
#include "ActorComponents/ExplorationModeComponent.h"
#include "ActorComponents/ExplorationPerceptionComponent.h"
#include "Actors/Door.h"
#include "Actors/ExcursionScentBait.h"
#include "Characters/ExcursionSurvivorNPC.h"
#include "Characters/ExplorationEnemyCharacter.h"
#include "EngineTools/CaptureLine.h"
#include "Data/ExplorationEnemyDefinition.h"
#include "EngineTools/AINavLinks.h"
#include "Types/ScentBaitRules.h"
#include "World/ExcursionEncounterSubsystem.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationSystem.h"
#include "Navigation/PathFollowingComponent.h"

namespace ExplorationEnemyAI
{
	// A place noise this close to a point the enemy is already at (or
	// already investigating) points at the same place.
	static constexpr float SamePlaceRadius = 100.0f;

	// Acceptance of a chase move while a closed door or a wall stands
	// between the enemy and its target: well under any distance across a
	// door or a wall, and the catch happens at CatchDistance long before it
	// is reached.
	static constexpr float LineBlockedChaseAcceptanceRadius = 10.0f;

	// How close to a scent bait the walk to it ends, beyond the capsule
	// radius: the enemy stands over it to eat.
	static constexpr float BaitReachRadius = 40.0f;

	// Slack on top of BaitReachRadius and the capsule radius before a walk
	// that ended counts as not having reached the bait (a partial path).
	static constexpr float BaitReachTolerance = 60.0f;

	// A noise this close to whoever made it is their steps, and slower than this
	// they are not running.
	static constexpr float OwnStepRadius = 120.0f;
	static constexpr float RunningSpeed = 400.0f;

	// How far above or below somebody is still on the same floor.
	static constexpr float SameFloor = 200.0f;

	// How fast a strike pushes the enemy back.
	static constexpr float StaggerPushSpeed = 450.0f;
}

AExplorationEnemyController::AExplorationEnemyController()
{
	PrimaryActorTick.bCanEverTick = true;

	// AAIController already declares PerceptionComponent. This is the typed
	// handle to the same object, registered through SetPerceptionComponent;
	// always go through EnemyPerceptionComponent in this class.
	EnemyPerceptionComponent = CreateDefaultSubobject<UExplorationPerceptionComponent>(TEXT("ExplorationPerception"));

	SetPerceptionComponent(*EnemyPerceptionComponent);
}

void AExplorationEnemyController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	ControlledEnemy = Cast<AExplorationEnemyCharacter>(InPawn);

	if (!ControlledEnemy.IsValid())
	{
		UE_LOG(LogNevergone, Error,
			TEXT("[ExplorationEnemyController] %s possessed %s, which is not an AExplorationEnemyCharacter"),
			*GetNameSafe(this), *GetNameSafe(InPawn));

		return;
	}

	Definition = ControlledEnemy->GetDefinition();

	if (!Definition)
	{
		UE_LOG(LogNevergone, Error,
			TEXT("[ExplorationEnemyController] %s has no definition on %s; staying idle"),
			*GetNameSafe(this), *GetNameSafe(InPawn));

		return;
	}

	HomeRotation = InPawn->GetActorRotation();

	if (EnemyPerceptionComponent)
	{
		EnemyPerceptionComponent->InitializeFromDefinition(Definition);

		EnemyPerceptionComponent->OnSurvivorSensed.AddUObject(this, &AExplorationEnemyController::HandleSurvivorSensed);
		EnemyPerceptionComponent->OnSurvivorLost.AddUObject(this, &AExplorationEnemyController::HandleSurvivorLost);
		EnemyPerceptionComponent->OnPlaceNoiseHeard.AddUObject(this, &AExplorationEnemyController::HandlePlaceNoiseHeard);
		EnemyPerceptionComponent->OnScentBaitSensed.AddUObject(this, &AExplorationEnemyController::HandleScentBaitSensed);
	}

	// Placed pawns are possessed inside PostInitializeComponents, before any
	// BeginPlay: the pawn's home location is not set yet. Patrol starts on the
	// first tick instead.
	bPatrolStartPending = true;
}

void AExplorationEnemyController::OnUnPossess()
{
	if (EnemyPerceptionComponent)
	{
		EnemyPerceptionComponent->OnSurvivorSensed.RemoveAll(this);
		EnemyPerceptionComponent->OnSurvivorLost.RemoveAll(this);
		EnemyPerceptionComponent->OnPlaceNoiseHeard.RemoveAll(this);
		EnemyPerceptionComponent->OnScentBaitSensed.RemoveAll(this);
	}

	if (ControlledEnemy.IsValid())
	{
		ControlledEnemy->SetEating(false);
	}

	TargetBait = nullptr;
	IgnoredBaits.Reset();

	ControlledEnemy = nullptr;
	Definition = nullptr;
	ChaseTarget = nullptr;
	ConfirmTarget = nullptr;
	Suspicion.Reset();
	ForgetDoorKnock();

	bPatrolStartPending = false;
	bStateStartAfterDoorway = false;
	ShotForLater.Reset();
	DoorwayCrossing.Reset();
	CatchBlock = ECaptureLineBlock::None;
	CatchBlocker = nullptr;

	Super::OnUnPossess();
}

// ---------------------------------------------------------------------------
// State machine
// ---------------------------------------------------------------------------

void AExplorationEnemyController::EnterState(EExplorationEnemyState NewState)
{
	if (!ControlledEnemy.IsValid())
	{
		return;
	}

	const EExplorationEnemyState OldState = ControlledEnemy->GetBehaviorState();

	if (OldState == NewState)
	{
		return;
	}

	// Leaving the bait: the eat loop stops before the next state's signal.
	if (OldState == EExplorationEnemyState::Baited)
	{
		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExplorationEnemyController] %s leaves Baited (%s %s) for %s"),
			*GetNameSafe(ControlledEnemy.Get()), ControlledEnemy->IsEating() ? TEXT("eating") : TEXT("walking to"),
			*GetNameSafe(TargetBait.Get()), *UEnum::GetValueAsString(NewState));

		ControlledEnemy->SetEating(false);

		TargetBait = nullptr;

		bFacingStimulus = false;
	}

	// The character owns the state so the AnimInstance can read it without
	// knowing the controller exists.
	ControlledEnemy->SetBehaviorState(NewState);

	// A start still waiting for the doorway belonged to the previous state.
	bStateStartAfterDoorway = false;

	switch (NewState)
	{
	case EExplorationEnemyState::Patrol:
		Suspicion.Reset();
		TimeSinceLastContact = 0.0f;
		ForgetDoorKnock();

		// Giving up halfway through a door: across first, then back to the
		// post or the route.
		if (!DeferStateStartToDoorwayExit())
		{
			StartPatrol();
		}
		break;

	case EExplorationEnemyState::Suspicious:
		// Stand still: the turn towards the survivor is the whole beat.
		if (!DeferStateStartToDoorwayExit())
		{
			StopMovement();
		}
		break;

	case EExplorationEnemyState::Investigate:
		BeginInvestigation();
		break;

	case EExplorationEnemyState::Baited:
		BeginBait();
		break;

	case EExplorationEnemyState::Chase:
		TimeSinceLastContact = 0.0f;
		TimeSinceRepath = ChaseRepathInterval;
		CatchBlock = ECaptureLineBlock::None;
		CatchBlocker = nullptr;
		break;

	case EExplorationEnemyState::Catch:
	case EExplorationEnemyState::KnockedDown:
		// The capture places the body, wherever it stood.
		DoorwayCrossing.Reset();
		StopMovement();
		break;

	case EExplorationEnemyState::Staggered:
		// Struck halfway through a door, the body stands there with its move
		// paused and goes on across when it recovers: a move started from
		// inside a doorway can begin on either side.
		if (DoorwayCrossing.IsCrossing(*this))
		{
			bMovePausedByStagger = PauseMove(GetCurrentMoveRequestID());
		}
		else
		{
			StopMovement();
		}
		break;

	case EExplorationEnemyState::Dead:
		DoorwayCrossing.Reset();
		StopMovement();
		ChaseTarget = nullptr;
		ConfirmTarget = nullptr;
		ForgetDoorKnock();

		if (EnemyPerceptionComponent)
		{
			// Smell is the only sense that polls; the others only matter
			// through handlers, which ignore a dead enemy.
			EnemyPerceptionComponent->SetComponentTickEnabled(false);
		}
		break;

	default:
		break;
	}
}

void AExplorationEnemyController::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!ControlledEnemy.IsValid() || !Definition)
	{
		return;
	}

	// Frozen by a player capture. Delta time is zero, but a zero-time tick
	// could still report a catch or issue moves; nothing may run.
	if (CustomTimeDilation <= 0.0f)
	{
		return;
	}

	if (bPatrolStartPending)
	{
		bPatrolStartPending = false;

		EnterState(ControlledEnemy->StartsLying() ? EExplorationEnemyState::Lying : EExplorationEnemyState::Patrol);

		return;
	}

	switch (ControlledEnemy->GetBehaviorState())
	{
	case EExplorationEnemyState::Dead:
	case EExplorationEnemyState::Catch:
		// Dead never acts again; Catch waits for the capture sequence.
		return;

	case EExplorationEnemyState::KnockedDown:
		TickKnockdown(DeltaTime);
		return;

	case EExplorationEnemyState::Staggered:
		TickStagger(DeltaTime);
		return;

	case EExplorationEnemyState::Lying:
		TickLying(DeltaTime);
		return;

	default:
		break;
	}

	TickShotForLater();

	// A move that ended in a doorway walks out of it.
	DoorwayCrossing.Tick(*this);

	// Sight escalation is handled here rather than in the sensed handler, so a
	// survivor standing still in view still accumulates contact time: the
	// perception system stops firing events once the stimulus is stable.
	//
	// The survivor being confirmed is kept while it stays in view. Picking
	// the closest one every frame would restart the window each time two
	// survivors trade places, and the confirmation would never complete.
	// Once it is lost, a suspicious enemy moves to the other survivor in view
	// without resetting the confirmation: it belongs to the enemy.
	const EExplorationEnemyState StateBeforeSight = ControlledEnemy->GetBehaviorState();

	const bool bWasSuspicious = StateBeforeSight == EExplorationEnemyState::Suspicious;

	// Eating a bait, the enemy sees nothing: no contact builds up.
	const bool bCanSee = ScentBaitRules::CanSee(StateBeforeSight, ControlledEnemy->IsEating());

	AActor* Focus = bCanSee ? ConfirmTarget.Get() : nullptr;

	if (bCanSee && EnemyPerceptionComponent && (!Focus || !EnemyPerceptionComponent->HasSightOf(Focus)))
	{
		AActor* Sighted = EnemyPerceptionComponent->GetClosestSightedSurvivor();

		if (bWasSuspicious && Focus && !Sighted)
		{
			// A suspicious enemy keeps its target through a short loss of
			// sight. TickSuspicious decides when the loss is too long.
			Focus = nullptr;
		}
		else
		{
			if (Sighted != ConfirmTarget.Get())
			{
				if (bWasSuspicious && Sighted)
				{
					UE_LOG(LogNevergone, Verbose,
						TEXT("[ExplorationEnemyController] %s lost sight of %s and switches to %s; confirmation kept at %.2fs"),
						*GetNameSafe(ControlledEnemy.Get()), *GetNameSafe(ConfirmTarget.Get()), *GetNameSafe(Sighted),
						Suspicion.GetContactSeconds());

					Suspicion.SwitchTarget(Sighted->GetActorLocation());
				}
				else
				{
					Suspicion.RestartContact();
				}

				ConfirmTarget = Sighted;
			}

			Focus = Sighted;
		}
	}

	if (bWasSuspicious)
	{
		// The open window advances in TickSuspicious, which also confirms.
	}
	else if (Focus)
	{
		Suspicion.AddContact(DeltaTime, ReadExposure(Focus));

		if (Suspicion.GetContactSeconds() >= GetSecondsToConfirm(Focus) &&
			StateBeforeSight != EExplorationEnemyState::Chase &&
			StateBeforeSight != EExplorationEnemyState::Catch)
		{
			ChaseConfirmedTarget(Focus);
		}
		else if (StateBeforeSight == EExplorationEnemyState::Idle ||
			StateBeforeSight == EExplorationEnemyState::Patrol ||
			StateBeforeSight == EExplorationEnemyState::Investigate ||
			StateBeforeSight == EExplorationEnemyState::Baited)
		{
			// The confirmation window is open: stop and look. Decided here
			// rather than in the sight handler for the same reason as the
			// escalation: a survivor recruited while already in view fires
			// no new sight event.
			UE_LOG(LogNevergone, Log,
				TEXT("[ExplorationEnemyController] %s is suspicious of %s"),
				*GetNameSafe(ControlledEnemy.Get()), *GetNameSafe(Focus));

			Suspicion.Open(Focus->GetActorLocation());

			EnterState(EExplorationEnemyState::Suspicious);
		}
	}
	else
	{
		Suspicion.Reset();
	}

	// A state entered halfway through a door: it already changed, the body
	// finishes crossing first.
	if (bStateStartAfterDoorway)
	{
		if (DoorwayCrossing.IsCrossing(*this))
		{
			return;
		}

		bStateStartAfterDoorway = false;

		StartStateAfterDoorway();
	}

	TickDoorKnock(DeltaTime);

	switch (ControlledEnemy->GetBehaviorState())
	{
	case EExplorationEnemyState::Idle:
	case EExplorationEnemyState::Patrol:
		TickPatrol(DeltaTime);
		break;

	case EExplorationEnemyState::Suspicious:
		// A window opened this tick already counted this tick's contact.
		if (bWasSuspicious)
		{
			TickSuspicious(DeltaTime, Focus);
		}
		break;

	case EExplorationEnemyState::Investigate:
		TickInvestigate(DeltaTime);
		break;

	case EExplorationEnemyState::Chase:
		TickChase(DeltaTime);
		break;

	case EExplorationEnemyState::Baited:
		TickBaited(DeltaTime);
		break;

	default:
		break;
	}
}

// ---------------------------------------------------------------------------
// Patrol
// ---------------------------------------------------------------------------

void AExplorationEnemyController::StartPatrol()
{
	CurrentWaypointIndex = 0;
	WaitRemaining = 0.0f;
	ScanOffsetDegrees = 0.0f;
	ScanDirection = 1.0f;
	bReturningToPost = false;
	bRestoringHomeRotation = false;

	if (!ControlledEnemy.IsValid())
	{
		return;
	}

	switch (ControlledEnemy->GetEffectivePatrolMode())
	{
	case EExplorationPatrolMode::Route:
		AdvanceRoute();
		break;

	case EExplorationPatrolMode::Wander:
		PickWanderDestination();
		break;

	case EExplorationPatrolMode::Stationary:
	default:
	{
		StopMovement();

		// Back to the post it was placed at, facing the way it was placed:
		// a guard that gave up resumes guarding the same spot. On the first
		// patrol it is already there and both steps finish at once.
		bRestoringHomeRotation = true;

		const float DistanceFromPost =
			FVector::Dist2D(ControlledEnemy->GetActorLocation(), ControlledEnemy->GetHomeLocation());

		if (DistanceFromPost > MoveAcceptanceRadius)
		{
			if (MoveToLocation(ControlledEnemy->GetHomeLocation(), MoveAcceptanceRadius) == EPathFollowingRequestResult::Failed)
			{
				UE_LOG(LogNevergone, Warning,
					TEXT("[ExplorationEnemyController] %s could not path back to its post; guarding from where it stands"),
					*GetNameSafe(ControlledEnemy.Get()));
			}
			else
			{
				bReturningToPost = true;

				UE_LOG(LogNevergone, Verbose,
					TEXT("[ExplorationEnemyController] %s is returning to its post (%.0f away)"),
					*GetNameSafe(ControlledEnemy.Get()), DistanceFromPost);
			}
		}
		break;
	}
	}
}

void AExplorationEnemyController::TickPatrol(float DeltaTime)
{
	if (!ControlledEnemy.IsValid())
	{
		return;
	}

	const EExplorationPatrolMode Mode = ControlledEnemy->GetEffectivePatrolMode();

	if (Mode == EExplorationPatrolMode::Stationary)
	{
		TickStationaryScan(DeltaTime);

		return;
	}

	if (WaitRemaining > 0.0f)
	{
		WaitRemaining -= DeltaTime;

		return;
	}

	if (!HasReachedDestination())
	{
		return;
	}

	WaitRemaining = Definition ? Definition->WaitAtDestinationSeconds : 0.0f;

	if (Mode == EExplorationPatrolMode::Route)
	{
		const TArray<FExplorationRoundStop>& Round = ControlledEnemy->GetRound();

		// Its round may have been changed for a shorter one on the way.
		WaitRemaining = Round.IsValidIndex(CurrentWaypointIndex) ? Round[CurrentWaypointIndex].Seconds : 0.0f;

		AdvanceRoute();
	}
	else
	{
		PickWanderDestination();
	}
}

bool AExplorationEnemyController::UpdateReturnToPost(float DeltaTime)
{
	if (bReturningToPost)
	{
		if (!HasReachedDestination())
		{
			return false;
		}

		bReturningToPost = false;
	}

	if (bRestoringHomeRotation)
	{
		// A tight tolerance: the scan sweeps around HomeRotation and snaps
		// the rest of the way on its first frame, so the gap must not show.
		if (!TurnTowardsYaw(HomeRotation.Yaw, 0.5f, DeltaTime))
		{
			return false;
		}

		bRestoringHomeRotation = false;
	}

	return true;
}

void AExplorationEnemyController::TickStationaryScan(float DeltaTime)
{
	if (!Definition || !ControlledEnemy.IsValid())
	{
		return;
	}

	if (!UpdateReturnToPost(DeltaTime) || !Definition->bScanWhileStationary)
	{
		return;
	}

	if (WaitRemaining > 0.0f)
	{
		WaitRemaining -= DeltaTime;

		return;
	}

	const float Step = Definition->TurnRateDegrees * DeltaTime * ScanDirection;

	ScanOffsetDegrees += Step;

	// Pause at each end of the sweep. The pause is what gives the player a
	// readable rhythm to move against.
	if (FMath::Abs(ScanOffsetDegrees) >= Definition->ScanHalfAngleDegrees)
	{
		ScanOffsetDegrees = FMath::Clamp(ScanOffsetDegrees,
			-Definition->ScanHalfAngleDegrees, Definition->ScanHalfAngleDegrees);

		ScanDirection *= -1.0f;

		WaitRemaining = Definition->WaitAtDestinationSeconds;
	}

	FRotator ScanRotation = HomeRotation;

	ScanRotation.Yaw += ScanOffsetDegrees;

	ControlledEnemy->SetActorRotation(ScanRotation);
}

void AExplorationEnemyController::AdvanceRoute()
{
	if (!ControlledEnemy.IsValid())
	{
		return;
	}

	const TArray<FExplorationRoundStop>& Round = ControlledEnemy->GetRound();

	if (Round.IsEmpty())
	{
		return;
	}

	CurrentWaypointIndex = (CurrentWaypointIndex + 1) % Round.Num();

	if (MoveToLocation(Round[CurrentWaypointIndex].Where, MoveAcceptanceRadius) == EPathFollowingRequestResult::Failed)
	{
		UE_LOG(LogNevergone, Warning,
			TEXT("[ExplorationEnemyController] %s could not path to stop %d of its round. Is the NavMeshBoundsVolume covering it?"),
			*GetNameSafe(ControlledEnemy.Get()), CurrentWaypointIndex);
	}
}

void AExplorationEnemyController::PickWanderDestination()
{
	if (!ControlledEnemy.IsValid() || !Definition)
	{
		return;
	}

	if (!MoveToRandomReachablePoint(ControlledEnemy->GetHomeLocation(), Definition->WanderRadius))
	{
		UE_LOG(LogNevergone, Warning,
			TEXT("[ExplorationEnemyController] %s found no reachable wander point within %.0f of home. Is there a NavMesh here?"),
			*GetNameSafe(ControlledEnemy.Get()), Definition->WanderRadius);

		// Retry on the next pause instead of hammering the navigation system.
		WaitRemaining = 1.0f;
	}
}

bool AExplorationEnemyController::MoveToRandomReachablePoint(const FVector& Origin, float Radius)
{
	UNavigationSystemV1* NavSystem = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());

	if (!NavSystem)
	{
		return false;
	}

	FNavLocation Destination;

	if (!NavSystem->GetRandomReachablePointInRadius(Origin, Radius, Destination))
	{
		return false;
	}

	return MoveToLocation(Destination.Location, MoveAcceptanceRadius) != EPathFollowingRequestResult::Failed;
}

bool AExplorationEnemyController::HasReachedDestination() const
{
	const UPathFollowingComponent* PathFollowing = GetPathFollowingComponent();

	if (!PathFollowing)
	{
		return true;
	}

	return PathFollowing->GetStatus() == EPathFollowingStatus::Idle;
}

bool AExplorationEnemyController::TurnTowardsYaw(float TargetYaw, float ToleranceDegrees, float DeltaTime)
{
	AExplorationEnemyCharacter* Enemy = ControlledEnemy.Get();

	if (!Enemy || !Definition)
	{
		return true;
	}

	const FRotator CurrentRotation = Enemy->GetActorRotation();

	const float DeltaYaw = FMath::FindDeltaAngleDegrees(CurrentRotation.Yaw, TargetYaw);

	if (FMath::Abs(DeltaYaw) <= ToleranceDegrees)
	{
		return true;
	}

	// Same turn rate everywhere, so an enemy turns at one speed.
	const float Step = FMath::Min(Definition->TurnRateDegrees * DeltaTime, FMath::Abs(DeltaYaw));

	FRotator NewRotation = CurrentRotation;
	NewRotation.Yaw += FMath::Sign(DeltaYaw) * Step;

	Enemy->SetActorRotation(NewRotation);

	return false;
}

// ---------------------------------------------------------------------------
// Suspicious
// ---------------------------------------------------------------------------

float AExplorationEnemyController::GetSecondsToConfirm(const AActor* Target) const
{
	return Definition->TimeToConfirmSeconds * UExplorationModeComponent::GetAptitudeOf(Target).SightConfirm;
}

float AExplorationEnemyController::ReadExposure(const AActor* Target)
{
	const ACharacterBase* Survivor = Cast<ACharacterBase>(Target);

	// Out of view nothing is confirmed, so there is nothing to tell either.
	if (!Survivor)
	{
		return 1.0f;
	}

	const AExplorationEnemyCharacter* Enemy = ControlledEnemy.Get();

	const float Exposure = Enemy ? Survivor->GetSightExposure(Enemy->GetActorLocation()) : 1.0f;

	const float Pace = Enemy ? Definition->GetConfirmPace(FVector::Dist(Enemy->GetActorLocation(), Survivor->GetActorLocation()), Survivor->IsCrouched()) : 1.0f;

	const bool bSlowed = Exposure < 1.0f;

	if (bSlowed != bConfirmationSlowed)
	{
		bConfirmationSlowed = bSlowed;

		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExplorationEnemyController] %s confirmation factor on %s is now %.2f (%.2fs confirmed)"),
			*GetNameSafe(Enemy), *GetNameSafe(Target), Exposure, Suspicion.GetContactSeconds());
	}

	return Exposure * Pace;
}

void AExplorationEnemyController::TickSuspicious(float DeltaTime, AActor* Focus)
{
	AExplorationEnemyCharacter* Enemy = ControlledEnemy.Get();

	if (!Enemy || !Definition)
	{
		return;
	}

	const FVector FocusLocation = Focus ? Focus->GetActorLocation() : FVector::ZeroVector;

	const bool bHadHeldNoise = Suspicion.HasHeldNoise();

	const EExplorationSuspicionStep Step = Suspicion.Advance(Focus != nullptr, FocusLocation,
		DeltaTime, Definition->SuspicionSightLossToleranceSeconds, ReadExposure(Focus));

	switch (Step)
	{
	case EExplorationSuspicionStep::LostSight:
		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExplorationEnemyController] %s lost sight of %s while suspicious; tolerating up to %.2fs (confirmation paused at %.2fs)"),
			*GetNameSafe(Enemy), *GetNameSafe(ConfirmTarget.Get()),
			Definition->SuspicionSightLossToleranceSeconds, Suspicion.GetContactSeconds());
		break;

	case EExplorationSuspicionStep::Regained:
		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExplorationEnemyController] %s saw %s again within the tolerance; confirmation resumes at %.2fs%s"),
			*GetNameSafe(Enemy), *GetNameSafe(Focus), Suspicion.GetContactSeconds(),
			bHadHeldNoise ? TEXT(", the held noise is superseded") : TEXT(""));
		break;

	case EExplorationSuspicionStep::Expired:
	{
		// The window closed without a confirmation. Investigate goes to the
		// most recent stimulus, made current here.
		const bool bUsesHeldNoise = Suspicion.HasHeldNoise();

		const FVector Stimulus = Suspicion.ResolveStimulus();

		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExplorationEnemyController] %s left the tolerance: %s out of view for %.2fs"),
			*GetNameSafe(Enemy), *GetNameSafe(ConfirmTarget.Get()), Suspicion.GetSightLossSeconds());

		if (bUsesHeldNoise)
		{
			UE_LOG(LogNevergone, Verbose,
				TEXT("[ExplorationEnemyController] %s uses the held noise at %s"),
				*GetNameSafe(Enemy), *Stimulus.ToCompactString());
		}

		UE_LOG(LogNevergone, Log,
			TEXT("[ExplorationEnemyController] %s lost sight before confirming and is investigating the %s"),
			*GetNameSafe(Enemy), bUsesHeldNoise ? TEXT("held noise") : TEXT("last seen point"));

		if (EnemyPerceptionComponent)
		{
			EnemyPerceptionComponent->SetMostRecentStimulus(Stimulus);
		}

		ConfirmTarget = nullptr;

		Suspicion.Reset();

		EnterState(EExplorationEnemyState::Investigate);

		return;
	}

	default:
		break;
	}

	if (Focus && Suspicion.GetContactSeconds() >= GetSecondsToConfirm(Focus))
	{
		if (Suspicion.HasHeldNoise())
		{
			UE_LOG(LogNevergone, Verbose,
				TEXT("[ExplorationEnemyController] %s discards the held noise at %s"),
				*GetNameSafe(Enemy), *Suspicion.GetHeldNoiseLocation().ToCompactString());

			Suspicion.DiscardHeldNoise();
		}

		ChaseConfirmedTarget(Focus);

		return;
	}

	// Keeps tracking a survivor who moves while being watched, and faces the
	// last seen point while they are out of view.
	FVector ToLook = (Focus ? FocusLocation : Suspicion.GetLastSeenLocation()) - Enemy->GetActorLocation();
	ToLook.Z = 0.0f;

	if (!ToLook.IsNearlyZero())
	{
		TurnTowardsYaw(ToLook.Rotation().Yaw, 1.0f, DeltaTime);
	}
}

void AExplorationEnemyController::ChaseConfirmedTarget(AActor* Target)
{
	ChaseTarget = Target;

	UE_LOG(LogNevergone, Log,
		TEXT("[ExplorationEnemyController] %s confirmed %s and is chasing"),
		*GetNameSafe(ControlledEnemy.Get()), *GetNameSafe(Target));

	EnterState(EExplorationEnemyState::Chase);
}

// ---------------------------------------------------------------------------
// Investigate
//
// Two phases. Travel: walk to the last known location. Search: wander between
// random reachable points around it, pausing at each, until the search budget
// runs out. The budget starts on arrival, so a far-away noise does not eat
// the whole search in walking time.
// ---------------------------------------------------------------------------

void AExplorationEnemyController::BeginInvestigation()
{
	InvestigateElapsed = 0.0f;
	WaitRemaining = 0.0f;
	bInvestigateMoveIssued = false;
	bIsSearching = false;

	if (!DeferStateStartToDoorwayExit())
	{
		StopMovement();
	}

	// Face the stimulus before travelling to it. The eyes follow the body,
	// so turning in place is what lets the enemy spot a survivor who is
	// across the room rather than at the end of the path.
	bFacingStimulus = false;
	FaceStimulusElapsed = 0.0f;

	if (Definition && Definition->bFaceStimulusBeforeMoving &&
		EnemyPerceptionComponent && EnemyPerceptionComponent->HasLastKnownLocation())
	{
		FaceTarget = EnemyPerceptionComponent->GetLastKnownLocation();

		bFacingStimulus = true;
	}
}

bool AExplorationEnemyController::UpdateStimulusFacing(float DeltaTime)
{
	AExplorationEnemyCharacter* Enemy = ControlledEnemy.Get();

	if (!Enemy || !Definition)
	{
		bFacingStimulus = false;

		return true;
	}

	FaceStimulusElapsed += DeltaTime;

	FVector ToTarget = FaceTarget - Enemy->GetActorLocation();
	ToTarget.Z = 0.0f;

	const bool bOutOfTime = FaceStimulusElapsed >= Definition->FaceStimulusMaxSeconds;

	if (ToTarget.IsNearlyZero() || bOutOfTime)
	{
		bFacingStimulus = false;

		return true;
	}

	if (TurnTowardsYaw(ToTarget.Rotation().Yaw, Definition->FaceStimulusToleranceDegrees, DeltaTime))
	{
		bFacingStimulus = false;

		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExplorationEnemyController] %s is facing the stimulus after %.2fs"),
			*GetNameSafe(Enemy), FaceStimulusElapsed);

		return true;
	}

	return false;
}

void AExplorationEnemyController::TickInvestigate(float DeltaTime)
{
	if (!Definition || !EnemyPerceptionComponent || !ControlledEnemy.IsValid())
	{
		return;
	}

	// --- Facing ---

	// Nothing else runs until the enemy has turned: it is a beat of standing
	// still, and it is also the window in which it can see the survivor from
	// where it already is.
	if (bFacingStimulus && !UpdateStimulusFacing(DeltaTime))
	{
		return;
	}

	// --- Travel ---

	if (!bIsSearching)
	{
		if (!bInvestigateMoveIssued)
		{
			bInvestigateMoveIssued = true;

			SearchAnchor = EnemyPerceptionComponent->HasLastKnownLocation()
				? EnemyPerceptionComponent->GetLastKnownLocation()
				: ControlledEnemy->GetActorLocation();

			if (MoveToLocation(SearchAnchor, MoveAcceptanceRadius) == EPathFollowingRequestResult::Failed)
			{
				UE_LOG(LogNevergone, Warning,
					TEXT("[ExplorationEnemyController] %s could not path to the stimulus location; searching from where it stands"),
					*GetNameSafe(ControlledEnemy.Get()));

				SearchAnchor = ControlledEnemy->GetActorLocation();
			}

			return;
		}

		if (!HasReachedDestination())
		{
			return;
		}

		bIsSearching = true;

		// Stop at the spot first. This pause is the "looking around" beat.
		WaitRemaining = Definition->WaitAtDestinationSeconds;

		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExplorationEnemyController] %s reached the last known location and is searching"),
			*GetNameSafe(ControlledEnemy.Get()));
	}

	// --- Search ---

	// Knocking at a door on the way to a search point is not searching.
	if (!IsKnocking())
	{
		InvestigateElapsed += DeltaTime;
	}

	if (InvestigateElapsed >= Definition->InvestigateDurationSeconds)
	{
		EnemyPerceptionComponent->ForgetLastKnownLocation();

		UE_LOG(LogNevergone, Log,
			TEXT("[ExplorationEnemyController] %s gave up searching and is returning to patrol"),
			*GetNameSafe(ControlledEnemy.Get()));

		EnterState(EExplorationEnemyState::Patrol);

		return;
	}

	if (!HasReachedDestination())
	{
		return;
	}

	if (WaitRemaining > 0.0f)
	{
		WaitRemaining -= DeltaTime;

		return;
	}

	// Armed before the move and only consumed after the next arrival, so the
	// enemy stops briefly at every point it checks.
	WaitRemaining = Definition->WaitAtDestinationSeconds;

	MoveToRandomReachablePoint(SearchAnchor, Definition->SearchRadius);
}

// ---------------------------------------------------------------------------
// Baited
//
// Three phases. Walk: to the bait, sight working. Face: turn to it, as for a
// stimulus. Eat: blind and deaf until the bait is gone.
// ---------------------------------------------------------------------------

void AExplorationEnemyController::BeginBait()
{
	bBaitMoveIssued = false;
	bBaitMoveRetried = false;
	bFacingStimulus = false;
	FaceStimulusElapsed = 0.0f;

	if (!DeferStateStartToDoorwayExit())
	{
		StopMovement();
	}
}

void AExplorationEnemyController::TickBaited(float DeltaTime)
{
	AExplorationEnemyCharacter* Enemy = ControlledEnemy.Get();

	if (!Enemy || !Definition)
	{
		return;
	}

	AExcursionScentBait* Bait = TargetBait.Get();

	// Eaten up, or left too long on the ground before this enemy got there.
	if (!IsValid(Bait))
	{
		GiveUpBait(TEXT("the bait is gone"));

		return;
	}

	if (Enemy->IsEating())
	{
		return;
	}

	// --- Face ---

	if (bFacingStimulus)
	{
		if (UpdateStimulusFacing(DeltaTime))
		{
			StartEating();
		}

		return;
	}

	// --- Walk ---

	if (!bBaitMoveIssued)
	{
		bBaitMoveIssued = true;

		if (MoveToLocation(Bait->GetActorLocation(), ExplorationEnemyAI::BaitReachRadius) == EPathFollowingRequestResult::Failed)
		{
			GiveUpBait(TEXT("no path to the bait"), Bait);
		}

		return;
	}

	if (!HasReachedDestination())
	{
		return;
	}

	const float Distance = FVector::Dist2D(Enemy->GetActorLocation(), Bait->GetActorLocation());

	const float Reach = ExplorationEnemyAI::BaitReachRadius + Enemy->GetSimpleCollisionRadius() +
		ExplorationEnemyAI::BaitReachTolerance;

	if (Distance > Reach)
	{
		// Once more first: a walk that ended in a doorway walked on to the
		// link end, or another eater pushed this one aside.
		if (!bBaitMoveRetried)
		{
			bBaitMoveRetried = true;
			bBaitMoveIssued = false;

			UE_LOG(LogNevergone, Verbose,
				TEXT("[ExplorationEnemyController] %s stopped %.0f from %s; walking to it again"),
				*GetNameSafe(Enemy), Distance, *GetNameSafe(Bait));

			return;
		}

		GiveUpBait(*FString::Printf(TEXT("the walk ended %.0f from the bait twice"), Distance), Bait);

		return;
	}

	FaceTarget = Bait->GetActorLocation();
	FaceStimulusElapsed = 0.0f;
	bFacingStimulus = true;
}

void AExplorationEnemyController::StartEating()
{
	AExplorationEnemyCharacter* Enemy = ControlledEnemy.Get();

	AExcursionScentBait* Bait = TargetBait.Get();

	if (!Enemy || !IsValid(Bait))
	{
		return;
	}

	// Blind from now on: whatever sight was building up is dropped.
	ConfirmTarget = nullptr;
	Suspicion.Reset();

	Bait->NotifyEatingStarted(Enemy);

	Enemy->SetEating(true);

	UE_LOG(LogNevergone, Verbose,
		TEXT("[ExplorationEnemyController] %s starts eating %s; blind and deaf until it is gone"),
		*GetNameSafe(Enemy), *GetNameSafe(Bait));
}

void AExplorationEnemyController::GiveUpBait(const TCHAR* Reason, AExcursionScentBait* Ignore)
{
	if (Ignore)
	{
		for (auto It = IgnoredBaits.CreateIterator(); It; ++It)
		{
			if (!It->IsValid())
			{
				It.RemoveCurrent();
			}
		}

		IgnoredBaits.Add(Ignore);
	}

	UE_LOG(LogNevergone, Verbose,
		TEXT("[ExplorationEnemyController] %s gives up the bait %s: %s%s"),
		*GetNameSafe(ControlledEnemy.Get()), *GetNameSafe(TargetBait.Get()), Reason,
		Ignore ? TEXT("; it ignores that bait from now on") : TEXT(""));

	// Back to what it was doing, not to whatever it heard before the bait.
	if (EnemyPerceptionComponent)
	{
		EnemyPerceptionComponent->ForgetLastKnownLocation();
	}

	EnterState(EExplorationEnemyState::Patrol);
}

// ---------------------------------------------------------------------------
// Chase
// ---------------------------------------------------------------------------

void AExplorationEnemyController::TickChase(float DeltaTime)
{
	if (!ControlledEnemy.IsValid() || !Definition)
	{
		return;
	}

	AActor* Target = ChaseTarget.Get();

	// A target stops counting when it is destroyed or is no longer a body
	// enemies hunt (the player took another survivor).
	if (!IsValid(Target) || !AExcursionSurvivorNPC::IsSurvivorBody(Target))
	{
		UE_LOG(LogNevergone, Log,
			TEXT("[ExplorationEnemyController] %s has no valid chase target (%s); returning to patrol"),
			*GetNameSafe(ControlledEnemy.Get()), *GetNameSafe(Target));

		EnterState(EExplorationEnemyState::Patrol);

		return;
	}

	// A closed door or a wall between them holds the capture, however close
	// they stand. It also changes the chase move below.
	const AActor* LineBlocker = nullptr;

	const ECaptureLineBlock LineBlock = CaptureLine::FindBlock(ControlledEnemy.Get(), Target, LineBlocker);

	const bool bWithinCatchDistance = ControlledEnemy->IsWithinCatchDistance(Target);

	const ECaptureLineBlock HeldBlock = bWithinCatchDistance ? LineBlock : ECaptureLineBlock::None;

	const AActor* HeldBlocker = bWithinCatchDistance ? LineBlocker : nullptr;

	if (HeldBlock != CatchBlock || HeldBlocker != CatchBlocker.Get())
	{
		if (HeldBlock == ECaptureLineBlock::ClosedDoor)
		{
			const ADoor* Door = Cast<ADoor>(HeldBlocker);

			UE_LOG(LogNevergone, Verbose,
				TEXT("[ExplorationEnemyController] %s cannot catch %s through %s (%s); it goes through the door first"),
				*GetNameSafe(ControlledEnemy.Get()), *GetNameSafe(Target), *GetNameSafe(Door),
				Door ? *UEnum::GetValueAsString(Door->GetState()) : TEXT("?"));
		}
		else if (HeldBlock == ECaptureLineBlock::Scenery)
		{
			UE_LOG(LogNevergone, Verbose,
				TEXT("[ExplorationEnemyController] %s cannot catch %s through %s (scenery); it goes around"),
				*GetNameSafe(ControlledEnemy.Get()), *GetNameSafe(Target), *GetNameSafe(HeldBlocker));
		}

		CatchBlock = HeldBlock;
		CatchBlocker = HeldBlocker;
	}

	if (CaptureRules::CanCatch(bWithinCatchDistance, LineBlock))
	{
		UExcursionEncounterSubsystem* Encounter = UExcursionEncounterSubsystem::Get(this);

		ACharacter* Victim = Cast<ACharacter>(Target);

		if (Encounter && Victim && Encounter->ReportCatch(ControlledEnemy.Get(), Victim))
		{
			UE_LOG(LogNevergone, Log,
				TEXT("[ExplorationEnemyController] %s caught %s"),
				*GetNameSafe(ControlledEnemy.Get()), *GetNameSafe(Target));

			EnterState(EExplorationEnemyState::Catch);
		}

		// Refused (the victim is already in a capture): stay on it and try
		// again next frame.
		return;
	}

	const bool bHasContact = EnemyPerceptionComponent && EnemyPerceptionComponent->HasContactWith(Target);

	if (bHasContact)
	{
		TimeSinceLastContact = 0.0f;
	}
	else
	{
		TimeSinceLastContact += DeltaTime;
	}

	// Grace window: contact is gone, but for a short while the enemy still
	// knows where the survivor really is. The remembered location keeps
	// following the live position, so when the window closes the trail points
	// around the corner the survivor took, not at the door they left through.
	const bool bInTrackingGrace =
		!bHasContact && TimeSinceLastContact <= Definition->TrackingGraceSeconds;

	const bool bIsTracking = bHasContact || bInTrackingGrace;

	if (bInTrackingGrace && EnemyPerceptionComponent)
	{
		EnemyPerceptionComponent->SetLastKnownLocation(Target, Target->GetActorLocation());
	}

	if (!bIsTracking)
	{
		// Arriving at the last known location with nothing sensed means the
		// trail is cold: search now instead of standing on the spot for the
		// rest of the memory window. The guard waits for the grace window plus
		// one repath, so the move toward the final remembered location has
		// been issued before an Idle path is read as "arrived".
		const bool bReachedLastKnown =
			TimeSinceLastContact > Definition->TrackingGraceSeconds + ChaseRepathInterval &&
			HasReachedDestination();

		if (bReachedLastKnown || TimeSinceLastContact >= Definition->MemorySeconds)
		{
			UE_LOG(LogNevergone, Log,
				TEXT("[ExplorationEnemyController] %s lost the survivor and is searching the last known location"),
				*GetNameSafe(ControlledEnemy.Get()));

			EnterState(EExplorationEnemyState::Investigate);

			return;
		}
	}

	const bool bRepathDue = TimeSinceRepath < ChaseRepathInterval &&
		TimeSinceRepath + DeltaTime >= ChaseRepathInterval;

	TimeSinceRepath += DeltaTime;

	// Not while crossing a doorway: the repath runs as soon as the enemy is
	// out of it. An enemy paused at a closed door is still at the link
	// start, on the navmesh, and may change its route.
	if (DoorwayCrossing.IsCrossing(*this))
	{
		if (bRepathDue)
		{
			UE_LOG(LogNevergone, Verbose,
				TEXT("[ExplorationEnemyController] %s chase repath postponed while crossing a doorway"),
				*GetNameSafe(ControlledEnemy.Get()));
		}
	}
	else if (TimeSinceRepath >= ChaseRepathInterval)
	{
		TimeSinceRepath = 0.0f;

		// While tracking, chase the live actor. Once the window closes, run to
		// the last remembered location instead of following through walls.
		if (bIsTracking && LineBlock != ECaptureLineBlock::None)
		{
			// The target's own spot, with no overlap: the usual reach test is
			// a straight distance and, close to the door or the wall, would
			// call the move done on this side of it. The path has to run
			// through the door or around the wall.
			MoveToActor(Target, ExplorationEnemyAI::LineBlockedChaseAcceptanceRadius, /*bStopOnOverlap=*/false);
		}
		else if (bIsTracking)
		{
			MoveToActor(Target, ControlledEnemy->GetCatchDistance() * 0.5f);
		}
		else if (EnemyPerceptionComponent)
		{
			FVector TargetLastKnown;

			if (EnemyPerceptionComponent->GetLastKnownLocationOf(Target, TargetLastKnown))
			{
				MoveToLocation(TargetLastKnown, MoveAcceptanceRadius);
			}
		}
	}
}

// ---------------------------------------------------------------------------
// Doors
// ---------------------------------------------------------------------------

void AExplorationEnemyController::HandleDoorBarred(ADoor* Door)
{
	if (!ControlledEnemy.IsValid() || !Door)
	{
		return;
	}

	// Every new move that reaches the same door comes back here (a chase
	// repath): the knocking carries on. Coming back to a door knocked at
	// earlier carries on from there too.
	KnockDoor = Door;

	// Doors that opened or broke since are done with.
	for (auto It = DoorKnocks.CreateIterator(); It; ++It)
	{
		const ADoor* Knocked = It.Key().Get();

		if (!Knocked || Knocked->GetState() == EDoorState::Open || Knocked->GetState() == EDoorState::Broken)
		{
			It.RemoveCurrent();
		}
	}

	DoorKnocks.FindOrAdd(Door);
}

void AExplorationEnemyController::TickDoorKnock(float DeltaTime)
{
	ADoor* Door = KnockDoor.Get();

	if (!Door || !Definition || !ControlledEnemy.IsValid())
	{
		return;
	}

	// Unlatched, let go, opened, or broken by somebody else: nothing left to
	// knock at. Only a door that stays closed keeps the knocking done.
	if (!Door->CanBeBroken())
	{
		if (Door->GetState() != EDoorState::Closed)
		{
			DoorKnocks.Remove(Door);
		}

		KnockDoor = nullptr;

		return;
	}

	// Away from the door for now (moving elsewhere, or between two move
	// requests that both end here): the knocking so far is kept.
	if (!IsKnocking())
	{
		return;
	}

	FDoorKnock& Knock = DoorKnocks.FindOrAdd(Door);

	if (!Knock.HasStarted())
	{
		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExplorationEnemyController] %s starts knocking at %s (breaks it after %.1fs)"),
			*GetNameSafe(ControlledEnemy.Get()), *GetNameSafe(Door), Door->GetBreakSeconds());
	}

	const FDoorKnock::FStep Step = Knock.Advance(DeltaTime, Definition->KnockIntervalSeconds, Door->GetBreakSeconds());

	if (Step.bKnock)
	{
		ControlledEnemy->AnnounceDoorSignal(EExplorationEnemySignalMoment::DoorKnock, Door);
	}

	if (Step.bBreak)
	{
		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExplorationEnemyController] %s breaks %s after %.1fs of knocking"),
			*GetNameSafe(ControlledEnemy.Get()), *GetNameSafe(Door), Knock.GetElapsedSeconds());

		DoorKnocks.Remove(Door);

		KnockDoor = nullptr;

		// The door lets every agent waiting at it walk on.
		if (Door->TryBreak(ControlledEnemy.Get()))
		{
			ControlledEnemy->AnnounceDoorSignal(EExplorationEnemySignalMoment::DoorBreak, Door);
		}
	}
}

bool AExplorationEnemyController::IsKnocking() const
{
	const ADoor* Door = KnockDoor.Get();

	return Door && Door->CanBeBroken() && Door->IsAgentWaiting(GetPathFollowingComponent());
}

void AExplorationEnemyController::ForgetDoorKnock()
{
	KnockDoor = nullptr;

	DoorKnocks.Reset();
}

void AExplorationEnemyController::HandleDoorCrossing(ADoor* Door, const FVector& Exit)
{
	DoorwayCrossing.HandleDoorCrossing(Door, Exit);
}

void AExplorationEnemyController::OnMoveCompleted(FAIRequestID RequestID, const FPathFollowingResult& Result)
{
	Super::OnMoveCompleted(RequestID, Result);

	DoorwayCrossing.HandleMoveCompleted(*this, RequestID, Result);
}

bool AExplorationEnemyController::DoesStateWaitForDoorway(EExplorationEnemyState State)
{
	switch (State)
	{
	case EExplorationEnemyState::Idle:
	case EExplorationEnemyState::Patrol:
	case EExplorationEnemyState::Suspicious:
	case EExplorationEnemyState::Investigate:
	case EExplorationEnemyState::Baited:
		return true;

	default:
		return false;
	}
}

bool AExplorationEnemyController::DeferStateStartToDoorwayExit()
{
	if (bStateStartAfterDoorway)
	{
		return true;
	}

	if (!ControlledEnemy.IsValid() ||
		!DoesStateWaitForDoorway(ControlledEnemy->GetBehaviorState()) ||
		!DoorwayCrossing.IsCrossing(*this))
	{
		return false;
	}

	bStateStartAfterDoorway = true;

	UE_LOG(LogNevergone, Verbose,
		TEXT("[ExplorationEnemyController] %s enters %s halfway through a doorway; it starts once out of it"),
		*GetNameSafe(ControlledEnemy.Get()), *UEnum::GetValueAsString(ControlledEnemy->GetBehaviorState()));

	return true;
}

void AExplorationEnemyController::StartStateAfterDoorway()
{
	if (!ControlledEnemy.IsValid())
	{
		return;
	}

	UE_LOG(LogNevergone, Verbose,
		TEXT("[ExplorationEnemyController] %s is out of the doorway and starts %s"),
		*GetNameSafe(ControlledEnemy.Get()), *UEnum::GetValueAsString(ControlledEnemy->GetBehaviorState()));

	if (ControlledEnemy->GetBehaviorState() == EExplorationEnemyState::Patrol)
	{
		StartPatrol();
	}
	else
	{
		StopMovement();
	}
}

// ---------------------------------------------------------------------------
// Capture callbacks
// ---------------------------------------------------------------------------

void AExplorationEnemyController::BeginKnockdown(float Seconds, AActor* ChaseTargetAfter)
{
	KnockdownLeft = Seconds;

	KnockdownChaseTarget = ChaseTargetAfter;

	UE_LOG(LogNevergone, Log,
		TEXT("[ExplorationEnemyController] %s knocked down for %.1fs"),
		*GetNameSafe(ControlledEnemy.Get()), Seconds);

	EnterState(EExplorationEnemyState::KnockedDown);
}

void AExplorationEnemyController::TickKnockdown(float DeltaTime)
{
	KnockdownLeft -= DeltaTime;

	if (KnockdownLeft > 0.0f)
	{
		return;
	}

	AActor* Target = KnockdownChaseTarget.Get();

	KnockdownChaseTarget = nullptr;

	if (IsValid(Target) && AExcursionSurvivorNPC::IsSurvivorBody(Target))
	{
		UE_LOG(LogNevergone, Log,
			TEXT("[ExplorationEnemyController] %s got up and is chasing %s again"),
			*GetNameSafe(ControlledEnemy.Get()), *GetNameSafe(Target));

		// Entering Chase resets the contact timer, so the tracking grace
		// window opens as if contact had just been lost.
		ChaseTarget = Target;

		EnterState(EExplorationEnemyState::Chase);

		return;
	}

	EnterState(EExplorationEnemyState::Patrol);
}

// ---------------------------------------------------------------------------
// Strike
// ---------------------------------------------------------------------------

bool AExplorationEnemyController::CanBeStaggered() const
{
	return ControlledEnemy.IsValid() && CanStateBeStaggered(ControlledEnemy->GetBehaviorState());
}

bool AExplorationEnemyController::CanStateBeStaggered(EExplorationEnemyState State)
{
	return State != EExplorationEnemyState::Catch &&
		State != EExplorationEnemyState::KnockedDown &&
		State != EExplorationEnemyState::Lying &&
		State != EExplorationEnemyState::Dead;
}

void AExplorationEnemyController::Stagger(float Seconds, const FVector& Push, AActor* Striker)
{
	if (!CanBeStaggered())
	{
		return;
	}

	// Struck again while stunned, the time starts over.
	StaggerLeft = Seconds;

	StaggerChaseTarget = Striker;

	EnterState(EExplorationEnemyState::Staggered);

	StaggerPushLeft = bMovePausedByStagger ? FVector::ZeroVector : FindStaggerPush(Push);

	UAnimMontage* Montage = Definition ? Definition->StaggerMontage.Get() : nullptr;

	if (Montage)
	{
		ControlledEnemy->PlayAnimMontage(Montage);
	}

	UE_LOG(LogNevergone, Verbose,
		TEXT("[ExplorationEnemyController] %s staggered by %s for %.1fs, pushed %.0f cm%s"),
		*GetNameSafe(ControlledEnemy.Get()), *GetNameSafe(Striker), Seconds, StaggerPushLeft.Size(),
		bMovePausedByStagger ? TEXT(" (in a doorway)") : TEXT(""));
}

FVector AExplorationEnemyController::FindStaggerPush(const FVector& Push) const
{
	const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());

	const FVector Feet = ControlledEnemy->GetNavAgentLocation();

	FNavLocation Start;

	if (!Nav || !Nav->ProjectPointToNavigation(Feet, Start))
	{
		return FVector::ZeroVector;
	}

	// The navmesh ends at walls and at every doorway, open or closed, so a
	// push kept on it goes through none and leaves nobody inside one.
	FVector End = Start.Location + Push;

	FVector Edge;

	if (UNavigationSystemV1::NavigationRaycast(GetWorld(), Start.Location, End, Edge))
	{
		End = Edge;
	}

	return FVector(End.X - Feet.X, End.Y - Feet.Y, 0.0f);
}

void AExplorationEnemyController::TickStagger(float DeltaTime)
{
	if (!StaggerPushLeft.IsNearlyZero())
	{
		const FVector Step = StaggerPushLeft.GetClampedToMaxSize(ExplorationEnemyAI::StaggerPushSpeed * DeltaTime);

		StaggerPushLeft -= Step;

		FHitResult Hit;

		ControlledEnemy->AddActorWorldOffset(Step, /*bSweep=*/true, &Hit);

		if (Hit.bBlockingHit)
		{
			StaggerPushLeft = FVector::ZeroVector;
		}
	}

	StaggerLeft -= DeltaTime;

	if (StaggerLeft > 0.0f)
	{
		return;
	}

	StaggerPushLeft = FVector::ZeroVector;

	// Before the next state, which waits for the doorway to be crossed.
	if (bMovePausedByStagger)
	{
		bMovePausedByStagger = false;

		DoorwayCrossing.Resume(*this);
	}

	AActor* Target = StaggerChaseTarget.Get();

	StaggerChaseTarget = nullptr;

	if (IsValid(Target) && AExcursionSurvivorNPC::IsSurvivorBody(Target))
	{
		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExplorationEnemyController] %s recovered and chases %s"),
			*GetNameSafe(ControlledEnemy.Get()), *GetNameSafe(Target));

		ChaseTarget = Target;

		EnterState(EExplorationEnemyState::Chase);

		return;
	}

	EnterState(EExplorationEnemyState::Patrol);
}

// ---------------------------------------------------------------------------
// Lying
// ---------------------------------------------------------------------------

void AExplorationEnemyController::WakeUp(const FVector& Where, const AActor* Who)
{
	if (RiseLeft > 0.0f)
	{
		return;
	}

	RiseLeft = ControlledEnemy->Rise();

	// Where it goes once up.
	if (EnemyPerceptionComponent)
	{
		EnemyPerceptionComponent->SetMostRecentStimulus(Where);
	}

	UE_LOG(LogNevergone, Log, TEXT("[ExplorationEnemyController] %s was lying and gets up, because of %s"),
		*GetNameSafe(ControlledEnemy.Get()), *GetNameSafe(Who));
}

void AExplorationEnemyController::TickLying(float DeltaTime)
{
	if (RiseLeft > 0.0f)
	{
		RiseLeft -= DeltaTime;

		if (RiseLeft <= 0.0f)
		{
			EnterState(EExplorationEnemyState::Investigate);
		}

		return;
	}

	const FVector There = ControlledEnemy->GetLyingLocation();

	for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
	{
		if (It->bIsCrouched || !AExcursionSurvivorNPC::IsSurvivorBody(*It) || FMath::Abs(It->GetActorLocation().Z - There.Z) > ExplorationEnemyAI::SameFloor
			|| FVector::Dist2D(It->GetActorLocation(), There) > ControlledEnemy->GetLying().WakeDistance)
		{
			continue;
		}

		// Not through a wall.
		FCollisionQueryParams Params(SCENE_QUERY_STAT(ExplorationLying), false, ControlledEnemy.Get());
		Params.AddIgnoredActor(*It);

		if (!GetWorld()->LineTraceTestByObjectType(There, FVector(It->GetActorLocation().X, It->GetActorLocation().Y, There.Z), FCollisionObjectQueryParams(ECC_WorldStatic), Params))
		{
			WakeUp(It->GetActorLocation(), *It);
			return;
		}
	}
}

void AExplorationEnemyController::TakePost()
{
	if (!ControlledEnemy.IsValid())
	{
		return;
	}

	StopMovement();

	HomeRotation = ControlledEnemy->GetActorRotation();

	ControlledEnemy->SetPost(ControlledEnemy->GetActorLocation());

	if (ControlledEnemy->GetBehaviorState() == EExplorationEnemyState::Patrol)
	{
		StartPatrol();
	}
}

void AExplorationEnemyController::Kill()
{
	UE_LOG(LogNevergone, Log,
		TEXT("[ExplorationEnemyController] %s was killed"),
		*GetNameSafe(ControlledEnemy.Get()));

	EnterState(EExplorationEnemyState::Dead);
}

void AExplorationEnemyController::HearShot(const FVector& At, AActor* Source)
{
	if (!ControlledEnemy.IsValid() || !Definition)
	{
		return;
	}

	// Just possessed: what it would begin with, first.
	if (bPatrolStartPending)
	{
		bPatrolStartPending = false;

		EnterState(ControlledEnemy->StartsLying() ? EExplorationEnemyState::Lying : EExplorationEnemyState::Patrol);
	}

	if (ControlledEnemy->GetBehaviorState() == EExplorationEnemyState::Baited)
	{
		GiveUpBait(TEXT("a shot"), TargetBait.Get());
	}

	// Already getting up, for an older one.
	if (RiseLeft > 0.0f && EnemyPerceptionComponent)
	{
		EnemyPerceptionComponent->SetMostRecentStimulus(At);

		return;
	}

	HandlePlaceNoiseHeard(Source, At);

	const EExplorationEnemyState State = ControlledEnemy->GetBehaviorState();

	// On the floor, struck or eating: once it can.
	if (!CanReactToNoise() && State != EExplorationEnemyState::Suspicious && State != EExplorationEnemyState::Lying)
	{
		ShotForLater = At;
	}
}

void AExplorationEnemyController::TickShotForLater()
{
	if (!ShotForLater.IsSet() || !ControlledEnemy.IsValid())
	{
		return;
	}

	const EExplorationEnemyState State = ControlledEnemy->GetBehaviorState();

	// Whoever it hunts is worth more than where somebody fired.
	if (State == EExplorationEnemyState::Chase || State == EExplorationEnemyState::Dead)
	{
		ShotForLater.Reset();
	}
	else if (CanReactToNoise())
	{
		const FVector At = ShotForLater.GetValue();

		ShotForLater.Reset();

		HandlePlaceNoiseHeard(nullptr, At);
	}
}

void AExplorationEnemyController::FinishFeeding()
{
	ChaseTarget = nullptr;

	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);

	FVector PlayerLastKnown;

	if (Player && EnemyPerceptionComponent &&
		EnemyPerceptionComponent->GetLastKnownLocationOf(Player, PlayerLastKnown))
	{
		// Makes that point the current stimulus, which is what Investigate
		// walks to.
		EnemyPerceptionComponent->SetLastKnownLocation(Player, PlayerLastKnown);

		UE_LOG(LogNevergone, Log,
			TEXT("[ExplorationEnemyController] %s finished feeding and goes where it last sensed %s"),
			*GetNameSafe(ControlledEnemy.Get()), *GetNameSafe(Player));

		EnterState(EExplorationEnemyState::Investigate);

		return;
	}

	UE_LOG(LogNevergone, Log,
		TEXT("[ExplorationEnemyController] %s finished feeding and never sensed the player; returning to patrol"),
		*GetNameSafe(ControlledEnemy.Get()));

	EnterState(EExplorationEnemyState::Patrol);
}

// ---------------------------------------------------------------------------
// Perception handlers
// ---------------------------------------------------------------------------

void AExplorationEnemyController::HandleSurvivorSensed(AActor* Survivor, const FVector& StimulusLocation,
	EExplorationSenseChannel Channel)
{
	if (!ControlledEnemy.IsValid() || !IsValid(Survivor))
	{
		return;
	}

	const EExplorationEnemyState CurrentState = ControlledEnemy->GetBehaviorState();

	// Busy with a capture, on the ground, stunned, or dead: nothing sensed
	// matters.
	if (CurrentState == EExplorationEnemyState::Catch ||
		CurrentState == EExplorationEnemyState::KnockedDown ||
		CurrentState == EExplorationEnemyState::Staggered ||
		CurrentState == EExplorationEnemyState::Dead)
	{
		return;
	}

	if (CurrentState == EExplorationEnemyState::Lying)
	{
		// Steps are not enough, short of running: it would be up long before it
		// was seen. What somebody throws, or knocks over, is.
		if (Channel == EExplorationSenseChannel::Hearing
			&& (Survivor->GetVelocity().Size2D() > ExplorationEnemyAI::RunningSpeed || FVector::Dist2D(StimulusLocation, Survivor->GetActorLocation()) > ExplorationEnemyAI::OwnStepRadius))
		{
			WakeUp(StimulusLocation, Survivor);
		}

		return;
	}

	switch (Channel)
	{
	case EExplorationSenseChannel::Smell:
		// A chase keeps its target: smelling someone else on the way does
		// not turn the enemy around.
		if (CurrentState == EExplorationEnemyState::Chase && ChaseTarget.IsValid())
		{
			break;
		}

		// Already close enough to touch. No confirmation window.
		ChaseTarget = Survivor;
		EnterState(EExplorationEnemyState::Chase);
		break;

	case EExplorationSenseChannel::Hearing:
		if (CurrentState == EExplorationEnemyState::Suspicious)
		{
			HoldNoise(StimulusLocation, Survivor);

			break;
		}

		ReactToNoise();
		break;

	case EExplorationSenseChannel::Sight:
		// Suspicion and escalation are both decided in Tick, which sees a
		// survivor standing still in view too.
		break;

	default:
		break;
	}
}

void AExplorationEnemyController::HandleSurvivorLost(AActor* Survivor)
{
	// Chase handles its own memory countdown; nothing to do here beyond
	// letting the last known location stand.
	UE_LOG(LogNevergone, Verbose,
		TEXT("[ExplorationEnemyController] %s lost direct contact with %s"),
		*GetNameSafe(ControlledEnemy.Get()), *GetNameSafe(Survivor));
}

void AExplorationEnemyController::HandlePlaceNoiseHeard(AActor* Source, const FVector& NoiseLocation)
{
	if (!ControlledEnemy.IsValid())
	{
		return;
	}

	if (ControlledEnemy->GetBehaviorState() == EExplorationEnemyState::Suspicious)
	{
		HoldNoise(NoiseLocation, Source);

		return;
	}

	if (ControlledEnemy->GetBehaviorState() == EExplorationEnemyState::Lying)
	{
		WakeUp(NoiseLocation, Source);

		return;
	}

	if (!CanReactToNoise())
	{
		return;
	}

	// Already where the noise points: another enemy knocking at the door
	// this one knocks at, or a place it is already investigating (a knock
	// repeats every few seconds). Restarting would stop and turn it on
	// every knock; the search time is refreshed instead.
	if (IsKnocking() && FVector::Dist(NoiseLocation, KnockDoor->GetNoiseLocation()) <= ExplorationEnemyAI::SamePlaceRadius)
	{
		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExplorationEnemyController] %s ignores the place noise of %s: it is knocking at that door"),
			*GetNameSafe(ControlledEnemy.Get()), *GetNameSafe(Source));

		return;
	}

	if (ControlledEnemy->GetBehaviorState() == EExplorationEnemyState::Investigate &&
		EnemyPerceptionComponent && EnemyPerceptionComponent->HasLastKnownLocation() &&
		FVector::Dist(NoiseLocation, EnemyPerceptionComponent->GetLastKnownLocation()) <= ExplorationEnemyAI::SamePlaceRadius)
	{
		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExplorationEnemyController] %s hears %s again where it is investigating; search time refreshed"),
			*GetNameSafe(ControlledEnemy.Get()), *GetNameSafe(Source));

		InvestigateElapsed = 0.0f;

		return;
	}

	UE_LOG(LogNevergone, Log,
		TEXT("[ExplorationEnemyController] %s heard a place noise from %s and is investigating %s"),
		*GetNameSafe(ControlledEnemy.Get()), *GetNameSafe(Source), *NoiseLocation.ToCompactString());

	// Recorded only now: an enemy that ignores the noise keeps its own trail.
	if (EnemyPerceptionComponent)
	{
		EnemyPerceptionComponent->SetMostRecentStimulus(NoiseLocation);
	}

	ReactToNoise();
}

void AExplorationEnemyController::HandleScentBaitSensed(AExcursionScentBait* Bait)
{
	// Frozen by a player capture: the smell poll still runs at zero time.
	if (!ControlledEnemy.IsValid() || !IsValid(Bait) || CustomTimeDilation <= 0.0f)
	{
		return;
	}

	if (!ScentBaitRules::CanBeBaited(ControlledEnemy->GetBehaviorState()) || IgnoredBaits.Contains(Bait))
	{
		return;
	}

	UE_LOG(LogNevergone, Verbose,
		TEXT("[ExplorationEnemyController] %s smells %s while in %s and goes to it"),
		*GetNameSafe(ControlledEnemy.Get()), *GetNameSafe(Bait),
		*UEnum::GetValueAsString(ControlledEnemy->GetBehaviorState()));

	TargetBait = Bait;

	EnterState(EExplorationEnemyState::Baited);
}

bool AExplorationEnemyController::CanReactToNoise() const
{
	if (!ControlledEnemy.IsValid())
	{
		return false;
	}

	// A suspicious enemy holds the noise instead (HoldNoise).
	return ScentBaitRules::CanReactToNoise(ControlledEnemy->GetBehaviorState());
}

void AExplorationEnemyController::HoldNoise(const FVector& NoiseLocation, const AActor* Source)
{
	UE_LOG(LogNevergone, Verbose,
		TEXT("[ExplorationEnemyController] %s is suspicious and holds the noise of %s at %s%s"),
		*GetNameSafe(ControlledEnemy.Get()), *GetNameSafe(Source), *NoiseLocation.ToCompactString(),
		Suspicion.HasHeldNoise() ? TEXT(", replacing an older one") : TEXT(""));

	Suspicion.HoldNoise(NoiseLocation);
}

void AExplorationEnemyController::ReactToNoise()
{
	if (!CanReactToNoise())
	{
		return;
	}

	if (ControlledEnemy->GetBehaviorState() == EExplorationEnemyState::Investigate)
	{
		// A new noise mid-search re-targets the investigation to it.
		BeginInvestigation();
	}
	else
	{
		EnterState(EExplorationEnemyState::Investigate);
	}
}