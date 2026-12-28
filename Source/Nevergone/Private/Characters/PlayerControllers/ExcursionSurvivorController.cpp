// Copyright Xyzto Works

#include "Characters/PlayerControllers/ExcursionSurvivorController.h"

#include "Nevergone.h"
#include "ActorComponents/ExcursionCoverComponent.h"
#include "ActorComponents/ExplorationModeComponent.h"
#include "Actors/Door.h"
#include "Characters/ExcursionSurvivorNPC.h"
#include "EngineTools/NavReach.h"
#include "Interfaces/FollowerOperable.h"
#include "Types/FollowerOrderTypes.h"

#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Navigation/PathFollowingComponent.h"

namespace
{
	// How near the spot the walk to a cover ends.
	constexpr float HideAcceptanceRadius = 15.0f;

	// How far the cover can be from the body once there.
	constexpr float CoverEntryReach = 140.0f;

	// From here to a cover it was sent to, it walks.
	constexpr float CoverSlowDistance = 250.0f;

	// A cover this close to one it could not get into is the same one.
	constexpr float HideFailedRadius = 60.0f;
}

AExcursionSurvivorController::AExcursionSurvivorController()
{
	PrimaryActorTick.bCanEverTick = true;
}

void AExcursionSurvivorController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	ControlledSurvivor = Cast<AExcursionSurvivorNPC>(InPawn);

	if (!ControlledSurvivor.IsValid())
	{
		UE_LOG(LogNevergone, Error,
			TEXT("[ExcursionSurvivorController] %s possessed %s, which is not an AExcursionSurvivorNPC"),
			*GetNameSafe(this), *GetNameSafe(InPawn));

		return;
	}

	SurvivorMode = InPawn->FindComponentByClass<UExplorationModeComponent>();

	if (!SurvivorMode.IsValid())
	{
		UE_LOG(LogNevergone, Error,
			TEXT("[ExcursionSurvivorController] %s has no UExplorationModeComponent; it will follow but never sprint"),
			*GetNameSafe(InPawn));
	}

	ControlledSurvivor->OnSurvivorStateChanged.AddUObject(this, &AExcursionSurvivorController::HandleSurvivorStateChanged);
	ControlledSurvivor->OnOrderGiven.AddUObject(this, &AExcursionSurvivorController::HandleOrderGiven);

	UE_LOG(LogNevergone, Log,
		TEXT("[ExcursionSurvivorController] %s possessed"),
		*GetNameSafe(InPawn));
}

void AExcursionSurvivorController::OnUnPossess()
{
	if (ControlledSurvivor.IsValid())
	{
		ControlledSurvivor->OnSurvivorStateChanged.RemoveAll(this);
		ControlledSurvivor->OnOrderGiven.RemoveAll(this);

		StopHiding();
	}

	bWaitsInCover = false;

	ClearOrder();

	StopMovement();

	bStopAfterNavLink = false;
	DoorwayCrossing.Reset();

	ControlledSurvivor = nullptr;
	SurvivorMode = nullptr;
	CachedLeader = nullptr;
	LeaderMode = nullptr;

	Super::OnUnPossess();
}

void AExcursionSurvivorController::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// Frozen by a player capture: no moves, no stance copies.
	if (CustomTimeDilation <= 0.0f)
	{
		return;
	}

	DoorwayCrossing.Tick(*this);

	// Told to wait halfway through a door: it stops once across.
	if (bStopAfterNavLink && !IsCrossingDoorway())
	{
		bStopAfterNavLink = false;

		StopMovement();

		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExcursionSurvivorController] %s is off the nav link and stops"),
			*GetNameSafe(GetPawn()));
	}

	if (!ControlledSurvivor.IsValid())
	{
		return;
	}

	if (ControlledSurvivor->GetSurvivorState() == EExcursionSurvivorState::Ordered)
	{
		TickOrder();

		return;
	}

	if (ControlledSurvivor->GetSurvivorState() != EExcursionSurvivorState::Following)
	{
		const UExcursionCoverComponent* Cover = ControlledSurvivor->GetCoverComponent();

		// What it hid behind fell over or moved.
		if (bWaitsInCover && !(Cover && Cover->IsInCover()))
		{
			bWaitsInCover = false;

			ApplyStance(true, false);
		}

		return;
	}

	ACharacter* Leader = GetLeader();

	if (!Leader)
	{
		// No player pawn this frame, e.g. mid possession swap. Never in a
		// doorway: the next path could start on the wrong side of it.
		if (!IsCrossingDoorway())
		{
			StopMovement();
		}

		return;
	}

	if (Leader != CachedLeader.Get())
	{
		RefreshLeader(Leader);
	}

	if (TickHide(DeltaTime, *Leader))
	{
		return;
	}

	TickFollow(Leader);

	TickMimic(DeltaTime, Leader);
}

// ---------------------------------------------------------------------------
// State
// ---------------------------------------------------------------------------

void AExcursionSurvivorController::HandleSurvivorStateChanged(AExcursionSurvivorNPC* Survivor,
	EExcursionSurvivorState NewState)
{
	// A stop still waiting for the nav link belonged to the previous state.
	bStopAfterNavLink = false;

	if (NewState != EExcursionSurvivorState::Waiting)
	{
		bWaitsInCover = false;

		StopHiding();
	}
	// Told to wait while hidden, it waits there, as when it was sent to a
	// cover.
	else if (HidePhase == EHidePhase::InCover)
	{
		HidePhase = EHidePhase::None;

		bWaitsInCover = true;
	}
	else if (HidePhase != EHidePhase::None)
	{
		StopHiding();
	}

	// Any other state drops the order. Its walk must not go on either: a
	// follower called back would first finish the walk it was sent on.
	if (NewState != EExcursionSurvivorState::Ordered && OrderPhase != EOrderPhase::None)
	{
		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExcursionSurvivorController] %s order cancelled"),
			*GetNameSafe(Survivor));

		ClearOrder();

		StopOutsideDoorway();
	}

	switch (NewState)
	{
	case EExcursionSurvivorState::Following:
		// Start from the stance the follower already has, so the first copy
		// of the leader's stance also waits for the reaction delay.
		bTargetCrouched = Survivor->bIsCrouched;
		bTargetSprinting = false;
		StanceDelayLeft = 0.0f;
		break;

	case EExcursionSurvivorState::Waiting:
		// Hold position in whatever stance the follower is in. A crouched
		// follower left behind a counter stays hidden behind it. Halfway
		// through a door, it finishes crossing first.
		StopOutsideDoorway();

		ApplyStance(Survivor->bIsCrouched, false);
		StanceDelayLeft = 0.0f;
		break;

	case EExcursionSurvivorState::Dead:
		DoorwayCrossing.Reset();
		StopMovement();
		break;

	default:
		break;
	}
}

void AExcursionSurvivorController::StopOutsideDoorway()
{
	if (!IsCrossingDoorway())
	{
		StopMovement();

		return;
	}

	bStopAfterNavLink = true;

	UE_LOG(LogNevergone, Verbose,
		TEXT("[ExcursionSurvivorController] %s stop postponed until it is off the nav link"),
		*GetNameSafe(GetPawn()));
}

// ---------------------------------------------------------------------------
// Orders
// ---------------------------------------------------------------------------

void AExcursionSurvivorController::HandleOrderGiven(AExcursionSurvivorNPC* Survivor, const FFollowerOrder& Order)
{
	if (OrderPhase != EOrderPhase::None)
	{
		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExcursionSurvivorController] %s order cancelled by a new one"),
			*GetNameSafe(Survivor));
	}

	ClearOrder();

	// Told from behind a cover: it comes out first.
	StopHiding();

	// A stop still waiting for the nav link would end the new walk: an order
	// replacing another does not change the state.
	bStopAfterNavLink = false;

	CurrentOrder = Order;
	OrderPhase = EOrderPhase::Pending;

	UE_LOG(LogNevergone, Verbose,
		TEXT("[ExcursionSurvivorController] %s ordered to %s (crouched %d, sprinting %d)"),
		*GetNameSafe(Survivor),
		Order.bOperate ? *GetNameSafe(Order.OperableActor.Get()) : *Order.Location.ToCompactString(),
		Order.bCrouched ? 1 : 0, Order.bSprinting ? 1 : 0);
}

void AExcursionSurvivorController::TickOrder()
{
	// Ordered with no order to carry out: it was lost with a possession.
	if (OrderPhase == EOrderPhase::None)
	{
		AbandonOrder(TEXT("the order was lost"));

		return;
	}

	const float Left = FVector::Dist2D(ControlledSurvivor->GetActorLocation(), CurrentOrder.Location);

	// It slows down before a cover: running into one makes noise, or knocks
	// it over.
	ApplyStance(CurrentOrder.bCrouched, CurrentOrder.bSprinting && !(CurrentOrder.TakesCover() && Left < CoverSlowDistance));

	// Halfway through a door: neither a new walk nor the arrival counts yet.
	if (IsCrossingDoorway())
	{
		return;
	}

	if (OrderPhase == EOrderPhase::Pending)
	{
		OrderPhase = EOrderPhase::Moving;

		if (!StartOrderMove())
		{
			AbandonOrder(TEXT("no way there"));
		}

		return;
	}

	// Walking, or paused at a door that will not open: the follower waits
	// there until somebody opens it or it is told something else.
	if (GetMoveStatus() != EPathFollowingStatus::Idle)
	{
		return;
	}

	// A cover within reach is as good as reached.
	if (bOrderMoveSucceeded || (CurrentOrder.TakesCover() && Left < CoverEntryReach))
	{
		CompleteOrder();
	}
	else
	{
		AbandonOrder(TEXT("the walk was cut short"));
	}
}

bool AExcursionSurvivorController::StartOrderMove()
{
	FVector Goal = CurrentOrder.Location;

	if (CurrentOrder.bOperate)
	{
		const IFollowerOperable* Operable = Cast<IFollowerOperable>(CurrentOrder.OperableActor.Get());

		// Asked again here: a follower told while crossing a door comes out
		// on the other side of it.
		if (!Operable || !Operable->CanFollowerOperate(GetPawn()) || !Operable->GetFollowerUsePoint(GetPawn(), Goal))
		{
			return false;
		}
	}

	const EPathFollowingRequestResult::Type Result = MoveToLocation(Goal, OrderAcceptanceRadius,
		/*bStopOnOverlap=*/false,
		/*bUsePathfinding=*/true,
		/*bProjectDestinationToNavigation=*/true,
		/*bCanStrafe=*/false,
		/*FilterClass=*/nullptr,
		/*bAllowPartialPath=*/false);

	switch (Result)
	{
	case EPathFollowingRequestResult::AlreadyAtGoal:
		bOrderMoveSucceeded = true;
		return true;

	case EPathFollowingRequestResult::RequestSuccessful:
		OrderMoveRequest = GetCurrentMoveRequestID();
		return true;

	case EPathFollowingRequestResult::Failed:
	default:
		return false;
	}
}

void AExcursionSurvivorController::CompleteOrder()
{
	AExcursionSurvivorNPC* Survivor = ControlledSurvivor.Get();

	if (CurrentOrder.bOperate)
	{
		IFollowerOperable* Operable = Cast<IFollowerOperable>(CurrentOrder.OperableActor.Get());

		// It may have changed on the way: broken down, for a door.
		if (!Operable || !Operable->CanFollowerOperate(Survivor))
		{
			AbandonOrder(TEXT("it can no longer be used"));

			return;
		}

		Operable->OperateAsFollower(Survivor, CurrentOrder.Action);
	}
	else if (CurrentOrder.TakesCover())
	{
		UExcursionCoverComponent* Cover = Survivor->GetCoverComponent();

		// Taken by somebody or moved meanwhile: crouched beside it is the next
		// best thing.
		if (Cover && Cover->TryEnterCover(CurrentOrder.CoverDirection, CoverEntryReach))
		{
			bWaitsInCover = true;
		}
		else
		{
			ApplyStance(true, false);
		}
	}

	UE_LOG(LogNevergone, Verbose,
		TEXT("[ExcursionSurvivorController] %s order done (%s)"),
		*GetNameSafe(Survivor),
		CurrentOrder.bOperate ? *GetNameSafe(CurrentOrder.OperableActor.Get()) : TEXT("at the point"));

	EndOrder();
}

void AExcursionSurvivorController::AbandonOrder(const TCHAR* Reason)
{
	UE_LOG(LogNevergone, Verbose,
		TEXT("[ExcursionSurvivorController] %s gives up its order: %s"),
		*GetNameSafe(GetPawn()), Reason);

	EndOrder();
}

void AExcursionSurvivorController::EndOrder()
{
	// Asked while the order is still here to say what it was.
	const bool bFollow = ShouldFollowNow();

	ClearOrder();

	if (ControlledSurvivor.IsValid())
	{
		ControlledSurvivor->FinishOrder(bFollow);
	}
}

bool AExcursionSurvivorController::ShouldFollowNow() const
{
	const ACharacter* Leader = GetLeader();

	TArray<FollowerOrderRules::FDoorOnWay> DoorsOnWay;

	// An order to wait needs no path, and holding a door is one. With no whole path to the player (a key
	// door between them), the doors of the part it does get to still count:
	// the follower goes as far as it can.
	if (Leader && CurrentOrder.Action != EFollowerAction::None && CurrentOrder.Action != EFollowerAction::HoldDoor)
	{
		for (const FDoorOnPath& Found : ADoor::FindShutDoorsOnPath(GetPawn(), Leader->GetNavAgentLocation(), /*bAllowPartial=*/true))
		{
			FollowerOrderRules::FDoorOnWay Door;
			Door.bOrderDoor = Found.Door == CurrentOrder.OperableActor.Get();
			Door.bLatched = Found.Door->IsLatched();
			Door.bOnLatchSide = Found.bOnLatchSide;

			DoorsOnWay.Add(Door);

			const FollowerOrderRules::EStayReason Reason = FollowerOrderRules::ResolveStayReason(CurrentOrder.Action, Door);

			if (Reason != FollowerOrderRules::EStayReason::None)
			{
				UE_LOG(LogNevergone, Verbose,
					TEXT("[ExcursionSurvivorController] %s stays: the way to %s goes through %s, %s"),
					*GetNameSafe(GetPawn()), *GetNameSafe(Leader), *GetNameSafe(Found.Door),
					Reason == FollowerOrderRules::EStayReason::Latch
						? TEXT("latched on its side")
						: TEXT("the order's door, shut"));
			}
		}
	}

	return FollowerOrderRules::ShouldFollowAfterOrder(CurrentOrder.Action, DoorsOnWay);
}

void AExcursionSurvivorController::ClearOrder()
{
	CurrentOrder = FFollowerOrder();
	OrderPhase = EOrderPhase::None;
	OrderMoveRequest = FAIRequestID::InvalidRequest;
	bOrderMoveSucceeded = false;
}

void AExcursionSurvivorController::RefreshLeader(ACharacter* Leader)
{
	// A running move targets the previous leader. Halfway through a door,
	// it stops once across.
	if (CachedLeader.IsValid())
	{
		StopOutsideDoorway();
	}

	CachedLeader = Leader;

	LeaderMode = Leader->FindComponentByClass<UExplorationModeComponent>();

	UE_LOG(LogNevergone, Log,
		TEXT("[ExcursionSurvivorController] %s now follows %s"),
		*GetNameSafe(GetPawn()), *GetNameSafe(Leader));
}

ACharacter* AExcursionSurvivorController::GetLeader() const
{
	return Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
}

// ---------------------------------------------------------------------------
// Hide
// ---------------------------------------------------------------------------

bool AExcursionSurvivorController::TickHide(float DeltaTime, const ACharacter& Leader)
{
	const ACharacterBase* LeaderBody = Cast<ACharacterBase>(&Leader);

	const UExcursionCoverComponent* LeaderCover = LeaderBody ? LeaderBody->GetCoverComponent() : nullptr;

	const bool bWanted = LeaderCover && LeaderCover->IsInCover();

	const bool bHiding = HidePhase != EHidePhase::None;

	HideReaction = bWanted == bHiding ? 0.0f : HideReaction + DeltaTime;

	// Never stops nor turns back halfway through a door.
	if (IsCrossingDoorway())
	{
		return bHiding;
	}

	if (bWanted != bHiding)
	{
		if (HideReaction < MimicDelaySeconds)
		{
			return bHiding;
		}

		HideReaction = 0.0f;

		if (bWanted)
		{
			StopMovement();

			HidePhase = EHidePhase::InTheOpen;

			TryHide(Leader);
		}
		else
		{
			StopHiding();
		}

		return bWanted;
	}

	if (!bHiding)
	{
		return false;
	}

	UExcursionCoverComponent* Cover = ControlledSurvivor->GetCoverComponent();

	// The player moved on along other covers, or this one fell over.
	const bool bLeftBehind = FVector::Dist2D(ControlledSurvivor->GetActorLocation(), Leader.GetActorLocation()) > HideLeaveDistance;

	if (HidePhase == EHidePhase::InCover)
	{
		if (!bLeftBehind && Cover && Cover->IsInCover())
		{
			return true;
		}

		if (Cover)
		{
			Cover->ExitCover(ECoverExitReason::Called);
		}

		HidePhase = EHidePhase::InTheOpen;
		HideRetryLeft = 0.0f;
	}

	if (HidePhase == EHidePhase::Moving)
	{
		const EPathFollowingStatus::Type Walk = GetMoveStatus();

		HideHeldUp = Walk == EPathFollowingStatus::Paused ? HideHeldUp + DeltaTime : 0.0f;

		if (Walk == EPathFollowingStatus::Idle || HideHeldUp > HideRetrySeconds)
		{
			if (Cover && FVector::Dist2D(ControlledSurvivor->GetActorLocation(), HideStand) < CoverEntryReach &&
				Cover->TryEnterCover(HideToward, CoverEntryReach))
			{
				HidePhase = EHidePhase::InCover;

				return true;
			}

			// Blocked, or behind a door that does not open: not that one again.
			HideFailed.Add(HideStand);

			StopMovement();

			HidePhase = EHidePhase::InTheOpen;
			HideRetryLeft = 0.0f;
		}
	}

	if (HidePhase == EHidePhase::InTheOpen)
	{
		HideRetryLeft -= DeltaTime;

		if (HideRetryLeft <= 0.0f)
		{
			TryHide(Leader);
		}
	}

	if (HidePhase == EHidePhase::InTheOpen)
	{
		// Nowhere to hide and too far: it catches up first, low if the player
		// is.
		if (bLeftBehind)
		{
			return false;
		}

		ApplyStance(true, false);
	}
	else if (HidePhase == EHidePhase::Moving)
	{
		// Low, if that is what the player's cover asks for. Never at a run: the
		// noise of the entry would be the follower's fault.
		ApplyStance(Leader.bIsCrouched, false);
	}

	return true;
}

bool AExcursionSurvivorController::TryHide(const ACharacter& Leader)
{
	HideRetryLeft = HideRetrySeconds;
	HideHeldUp = 0.0f;

	if (PickHidingSpot(Leader) && MoveToLocation(HideStand, HideAcceptanceRadius, /*bStopOnOverlap=*/false,
		/*bUsePathfinding=*/true, /*bProjectDestinationToNavigation=*/true, /*bCanStrafe=*/false,
		/*FilterClass=*/nullptr, /*bAllowPartialPath=*/false) != EPathFollowingRequestResult::Failed)
	{
		HidePhase = EHidePhase::Moving;
	}

	UE_LOG(LogNevergone, Verbose,
		TEXT("[ExcursionSurvivorController] %s hides with %s: %s"),
		*GetNameSafe(GetPawn()), *GetNameSafe(&Leader),
		HidePhase == EHidePhase::Moving ? *HideStand.ToCompactString() : TEXT("no cover near"));

	return HidePhase == EHidePhase::Moving;
}

bool AExcursionSurvivorController::PickHidingSpot(const ACharacter& Leader)
{
	const AExcursionSurvivorNPC* Survivor = ControlledSurvivor.Get();

	const UExcursionCoverComponent* Cover = Survivor->GetCoverComponent();

	if (!Cover)
	{
		return false;
	}

	TArray<FCoverSpot> Found;

	Cover->FindSpotsAround(Survivor->GetActorLocation(), HideSearchRadius, Found);

	Cover->FindSpotsAround(Leader.GetActorLocation(), HideSearchRadius, Found);

	const FVector LeaderNormal = CastChecked<ACharacterBase>(&Leader)->GetCoverComponent()->GetCoverNormal();

	TArray<FollowerOrderRules::FHidingSpot> Spots;

	for (FCoverSpot& Each : Found)
	{
		FollowerOrderRules::FHidingSpot& Spot = Spots.AddDefaulted_GetRef();

		FVector OnNav;

		if (NevergoneNav::ProjectToNavMesh(Survivor, Each.Stand, FVector(60.0, 60.0, 100.0), OnNav))
		{
			Spot.PathLength = NevergoneNav::GetPathLength(Survivor, OnNav);

			// Where the walk ends.
			Each.Stand = OnNav;
		}

		Spot.bRuledOut = Survivor->IsPlaceTaken(Each.Stand) || HideFailed.ContainsByPredicate([&Each](const FVector& Failed)
		{
			return FVector::Dist2D(Failed, Each.Stand) < HideFailedRadius;
		});

		Spot.DistanceToLeader = FVector::Dist2D(Each.Stand, Leader.GetActorLocation());
		Spot.LeaderFacing = FVector::DotProduct(-Each.Toward, LeaderNormal);
	}

	const int32 Picked = FollowerOrderRules::PickHidingSpot(Spots, HideMaxWalk, HideMinLeaderDistance, HideMaxLeaderDistance);

	if (Picked == INDEX_NONE)
	{
		return false;
	}

	HideStand = Found[Picked].Stand;
	HideToward = Found[Picked].Toward;

	return true;
}

void AExcursionSurvivorController::StopHiding()
{
	const bool bWalking = HidePhase == EHidePhase::Moving;

	HidePhase = EHidePhase::None;

	HideReaction = 0.0f;
	HideHeldUp = 0.0f;
	HideFailed.Reset();

	if (UExcursionCoverComponent* Cover = ControlledSurvivor.IsValid() ? ControlledSurvivor->GetCoverComponent() : nullptr)
	{
		Cover->ExitCover(ECoverExitReason::Called);
	}

	if (bWalking)
	{
		StopOutsideDoorway();
	}
}

// ---------------------------------------------------------------------------
// Follow
// ---------------------------------------------------------------------------

void AExcursionSurvivorController::TickFollow(ACharacter* Leader)
{
	const APawn* Follower = GetPawn();

	if (!Follower)
	{
		return;
	}

	// A running move already tracks the leader: a move to an actor repaths
	// as its goal moves, and ends on its own at StopDistance.
	if (GetMoveStatus() != EPathFollowingStatus::Idle)
	{
		return;
	}

	const float Distance = FVector::Dist(Follower->GetActorLocation(), Leader->GetActorLocation());

	if (Distance <= ResumeDistance)
	{
		return;
	}

	// bStopOnOverlap off: with it on, the acceptance radius grows by both
	// capsules and the follower would stop almost at ResumeDistance,
	// starting and stopping on every step.
	const EPathFollowingRequestResult::Type Result = MoveToActor(Leader, StopDistance, false);

	if (Result == EPathFollowingRequestResult::Failed)
	{
		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExcursionSurvivorController] %s could not path to %s (distance %.0f)"),
			*GetNameSafe(Follower), *GetNameSafe(Leader), Distance);
	}
}

// ---------------------------------------------------------------------------
// Doorways
// ---------------------------------------------------------------------------

void AExcursionSurvivorController::HandleDoorCrossing(ADoor* Door, const FVector& Exit)
{
	DoorwayCrossing.HandleDoorCrossing(Door, Exit);
}

void AExcursionSurvivorController::OnMoveCompleted(FAIRequestID RequestID, const FPathFollowingResult& Result)
{
	Super::OnMoveCompleted(RequestID, Result);

	if (OrderMoveRequest.IsValid() && RequestID == OrderMoveRequest)
	{
		bOrderMoveSucceeded = Result.IsSuccess();
	}

	DoorwayCrossing.HandleMoveCompleted(*this, RequestID, Result);
}

bool AExcursionSurvivorController::IsCrossingDoorway() const
{
	return DoorwayCrossing.IsCrossing(*this);
}

// ---------------------------------------------------------------------------
// Mimic
// ---------------------------------------------------------------------------

void AExcursionSurvivorController::TickMimic(float DeltaTime, const ACharacter* Leader)
{
	const bool bLeaderCrouched = Leader->bIsCrouched;

	const bool bLeaderSprinting = LeaderMode.IsValid() && LeaderMode->IsSprinting();

	if (bLeaderCrouched != bTargetCrouched || bLeaderSprinting != bTargetSprinting)
	{
		bTargetCrouched = bLeaderCrouched;
		bTargetSprinting = bLeaderSprinting;

		StanceDelayLeft = MimicDelaySeconds;

		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExcursionSurvivorController] %s saw the leader change stance: crouched %d, sprinting %d"),
			*GetNameSafe(GetPawn()), bTargetCrouched ? 1 : 0, bTargetSprinting ? 1 : 0);
	}

	// Until the delay runs out the follower keeps the previous stance.
	if (StanceDelayLeft > 0.0f)
	{
		StanceDelayLeft -= DeltaTime;

		return;
	}

	ApplyStance(bTargetCrouched, bTargetSprinting);
}

void AExcursionSurvivorController::ApplyStance(bool bCrouched, bool bSprinting)
{
	AExcursionSurvivorNPC* Survivor = ControlledSurvivor.Get();

	if (!Survivor)
	{
		return;
	}

	if (bCrouched && !Survivor->bIsCrouched)
	{
		Survivor->Crouch();
	}
	else if (!bCrouched && Survivor->bIsCrouched)
	{
		Survivor->UnCrouch();
	}

	// Sprint goes through the same door as player input, so the follower's
	// own stamina decides whether it actually sprints, and runs out and
	// pants on its own.
	if (UExplorationModeComponent* Mode = SurvivorMode.Get())
	{
		if (bSprinting)
		{
			Mode->Input_SprintPressed();
		}
		else
		{
			Mode->Input_SprintReleased();
		}
	}
}
