// Copyright Xyzto Works

#include "Characters/PlayerControllers/ExcursionSurvivorController.h"

#include "Nevergone.h"
#include "ActorComponents/ExcursionCoverComponent.h"
#include "ActorComponents/ExplorationModeComponent.h"
#include "Actors/Door.h"
#include "Characters/ExcursionSurvivorNPC.h"
#include "Characters/ExplorationEnemyCharacter.h"
#include "EngineTools/NavReach.h"
#include "Interfaces/FollowerOperable.h"
#include "Interfaces/Interactable.h"
#include "Types/FollowerOrderTypes.h"
#include "World/DialogueSubsystem.h"

#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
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

	// The player walks against it when what they push is this close to where it is
	// (the cosine between the two).
	constexpr float YieldFacing = 0.5f;

	// Pushed out of a cover, it goes back with the player this far from it.
	constexpr float YieldBackDistance = 150.0f;

	// How far aside there has to be room for a body to step.
	constexpr float YieldAside = 90.0f;

	// Pushed no more, it still leaves a doorway, for no longer than this.
	constexpr float YieldMostSeconds = 4.0f;

	// The eyes of somebody who looks over what they hide behind, from the floor.
	constexpr float FoundEyes = 160.0f;

	// How often it looks for the player.
	constexpr float FoundLookSeconds = 0.25f;

	// This near it is found without being seen: it hears who is beside it.
	constexpr float FoundTouch = 220.0f;

	// Farther than this nobody talks.
	constexpr float FoundTalk = 260.0f;

	// It does not come out with one of them alarmed this near.
	constexpr float FoundCalm = 1500.0f;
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
	bYielding = false;
	YieldedCover = FFollowerOrder();
	FoundPhase = EFoundPhase::Hidden;

	PassThrough(nullptr);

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

	if (!ControlledSurvivor.IsValid() || TickYield(DeltaTime))
	{
		return;
	}

	if (ControlledSurvivor->GetSurvivorState() == EExcursionSurvivorState::Unrecruited)
	{
		TickFound(DeltaTime);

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

		// Pushed out of the cover it waited in: back to it, once the player has
		// gone from there.
		const ACharacter* Near = GetLeader();

		if (YieldedCover.TakesCover() && (!Near || FVector::Dist2D(Near->GetActorLocation(), YieldedCover.Location) > YieldBackDistance))
		{
			const FFollowerOrder Back = YieldedCover;

			ControlledSurvivor->GiveOrder(Back);

			return;
		}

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
	YieldedCover = FFollowerOrder();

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
		PassThrough(nullptr);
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
// Yield
// ---------------------------------------------------------------------------

bool AExcursionSurvivorController::TickYield(float DeltaTime)
{
	ACharacter* Leader = GetLeader();
	AExcursionSurvivorNPC* Survivor = ControlledSurvivor.Get();

	const float Touch = Leader ? Leader->GetSimpleCollisionRadius() + Survivor->GetSimpleCollisionRadius() : 0.0f;

	if (PassingThrough.IsValid() && (PassingThrough.Get() != Leader || FVector::Dist2D(Leader->GetActorLocation(), Survivor->GetActorLocation()) > Touch + 5.0f))
	{
		PassThrough(nullptr);
	}

	// Whoever holds a door shut is where they were asked to be.
	if (!Leader || Survivor->GetSurvivorState() == EExcursionSurvivorState::Dead || Survivor->IsHoldingDoor())
	{
		bYielding = false;

		return false;
	}

	const FVector To = Survivor->GetActorLocation() - Leader->GetActorLocation();
	const FVector Push = Leader->GetLastMovementInputVector().GetSafeNormal2D();

	const bool bPushed = !Push.IsZero() && To.Size2D() < Touch + YieldGap && FMath::Abs(To.Z) < 100.0 && FVector::DotProduct(Push, To.GetSafeNormal2D()) > YieldFacing;

	if (bPushed)
	{
		YieldLeft = YieldSeconds;
		YieldPush = Push;
	}
	else
	{
		YieldLeft -= DeltaTime;
	}

	if (!bYielding)
	{
		if (!bPushed)
		{
			return false;
		}

		bYielding = true;
		YieldTime = 0.0f;
		YieldStuck = 0.0f;

		const UExcursionCoverComponent* Cover = Survivor->GetCoverComponent();
		const bool bLeavesCover = Cover && Cover->IsInCover();

		if (bLeavesCover && Survivor->GetSurvivorState() == EExcursionSurvivorState::Waiting)
		{
			YieldedCover = FFollowerOrder();
			YieldedCover.Location = Survivor->GetNavAgentLocation();
			YieldedCover.CoverDirection = -Cover->GetCoverNormal();
		}

		// Whatever it was walking to begins again afterwards.
		StopHiding();

		// It does not get up in sight of whoever it was hiding from.
		if (bLeavesCover)
		{
			ApplyStance(true, false);
		}

		bWaitsInCover = false;

		bStopAfterNavLink = false;
		DoorwayCrossing.Reset();
		StopMovement();

		UE_LOG(LogNevergone, Verbose, TEXT("[ExcursionSurvivorController] %s gets out of the way of %s"), *GetNameSafe(Survivor), *GetNameSafe(Leader));
	}

	YieldTime = bPushed ? 0.0f : YieldTime + DeltaTime;

	// Never left standing in a doorway.
	if (YieldLeft <= 0.0f && (YieldTime > YieldMostSeconds || !IsInAnyDoorway()))
	{
		bYielding = false;

		if (OrderPhase == EOrderPhase::Moving)
		{
			OrderPhase = EOrderPhase::Pending;
			OrderMoveRequest = FAIRequestID::InvalidRequest;
			bOrderMoveSucceeded = false;
		}

		// Nothing else would let go of the sprint while it waits.
		ApplyStance(Survivor->bIsCrouched, false);

		return false;
	}

	ApplyStance(Survivor->bIsCrouched, !Survivor->bIsCrouched && LeaderMode.IsValid() && LeaderMode->IsSprinting());

	Survivor->AddMovementInput(PickYieldWay(*Leader));

	// Nowhere to go, for either of them.
	YieldStuck = bPushed && Leader->GetVelocity().Size2D() < 40.0 ? YieldStuck + DeltaTime : 0.0f;

	if (YieldStuck > YieldStuckSeconds && !PassingThrough.IsValid())
	{
		UE_LOG(LogNevergone, Verbose, TEXT("[ExcursionSurvivorController] %s has nowhere to go: %s goes through"), *GetNameSafe(Survivor), *GetNameSafe(Leader));

		PassThrough(Leader);
	}

	return true;
}

FVector AExcursionSurvivorController::PickYieldWay(const ACharacter& Leader) const
{
	const APawn* Survivor = GetPawn();
	const FVector At = Survivor->GetActorLocation();

	const UCapsuleComponent* Capsule = ControlledSurvivor->GetCapsuleComponent();

	// A little off the floor and off what it already touches.
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius() - 3.0f, Capsule->GetScaledCapsuleHalfHeight() - 12.0f);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(SurvivorYield), false, Survivor);
	Params.AddIgnoredActor(&Leader);

	const auto Room = [&](const FVector& Way, float Far)
	{
		FHitResult Hit;

		return GetWorld()->SweepSingleByChannel(Hit, At, At + Way * Far, FQuat::Identity, ECC_Pawn, Shape, Params) ? Hit.Distance : Far;
	};

	// To the side it is already on.
	const FVector Right(-YieldPush.Y, YieldPush.X, 0.0);
	const FVector Side = FVector::DotProduct(At - Leader.GetActorLocation(), Right) < 0.0 ? -Right : Right;

	if (!IsInAnyDoorway())
	{
		for (const FVector& Way : { Side, -Side })
		{
			if (Room(Way, YieldAside) >= YieldAside)
			{
				// Not straight aside: whoever comes is still moving.
				return (Way + YieldPush * 0.35f).GetSafeNormal2D();
			}
		}
	}

	FVector Best = YieldPush;
	float Most = -1.0f;

	for (const float Turn : { 0.0f, 35.0f, -35.0f, 70.0f, -70.0f })
	{
		const FVector Way = YieldPush.RotateAngleAxis(Turn, FVector::UpVector);

		// What is straighter counts for more.
		const float Free = Room(Way, 120.0f) - FMath::Abs(Turn) * 0.5f;

		if (Free > Most)
		{
			Most = Free;
			Best = Way;
		}
	}

	return Best;
}

bool AExcursionSurvivorController::IsInAnyDoorway() const
{
	for (TActorIterator<ADoor> It(GetWorld()); It; ++It)
	{
		// One that is shut is a wall.
		if ((It->GetState() == EDoorState::Open || It->GetState() == EDoorState::Broken) && It->IsInDoorway(GetPawn()))
		{
			return true;
		}
	}

	return false;
}

void AExcursionSurvivorController::PassThrough(ACharacter* Other)
{
	ACharacter* Before = PassingThrough.Get();
	ACharacter* Survivor = ControlledSurvivor.Get();

	for (ACharacter* Each : { Before, Other })
	{
		if (Each && Survivor)
		{
			Each->GetCapsuleComponent()->IgnoreActorWhenMoving(Survivor, Each == Other);
			Survivor->GetCapsuleComponent()->IgnoreActorWhenMoving(Each, Each == Other);
		}
	}

	PassingThrough = Other;
}

// ---------------------------------------------------------------------------
// Found
// ---------------------------------------------------------------------------

void AExcursionSurvivorController::TickFound(float DeltaTime)
{
	ACharacter* Leader = GetLeader();

	if (!Leader)
	{
		return;
	}

	const FVector To = Leader->GetActorLocation() - ControlledSurvivor->GetActorLocation();
	const float Far = To.Size2D();

	if (FoundPhase == EFoundPhase::Hidden)
	{
		ApplyStance(true, false);

		FoundLookLeft -= DeltaTime;

		if (FoundLookLeft > 0.0f)
		{
			return;
		}

		FoundLookLeft = FoundLookSeconds;

		if (Far < FoundDistance && Sees(*Leader) && IsCalmAround())
		{
			FoundPhase = EFoundPhase::Coming;
			FoundLookLeft = 0.0f;

			ApplyStance(false, false);

			UE_LOG(LogNevergone, Log, TEXT("[ExcursionSurvivorController] %s comes out to %s"), *GetNameSafe(GetPawn()), *GetNameSafe(Leader));
		}

		return;
	}

	// Gone, or hunted before they spoke: it does not walk into a chase.
	if (Far > LostDistance || (FoundPhase == EFoundPhase::Coming && !IsCalmAround()))
	{
		StopOutsideDoorway();

		FoundPhase = EFoundPhase::Hidden;

		return;
	}

	if (FoundPhase == EFoundPhase::Spoke)
	{
		return;
	}

	const bool bSees = Sees(*Leader);

	// Near enough too where the walk ended short, with something between them.
	const bool bNear = Far < SpeakDistance + 20.0f || (Far < FoundTalk && GetMoveStatus() == EPathFollowingStatus::Idle);

	if (!bNear || !bSees)
	{
		FoundLookLeft -= DeltaTime;

		if (FoundLookLeft <= 0.0f && GetMoveStatus() == EPathFollowingStatus::Idle)
		{
			FoundLookLeft = FoundLookSeconds;

			MoveToActor(Leader, SpeakDistance, /*bStopOnOverlap=*/false, /*bUsePathfinding=*/true, /*bCanStrafe=*/false, /*FilterClass=*/nullptr, /*bAllowPartialPath=*/false);
		}

		return;
	}

	if (IsCrossingDoorway())
	{
		return;
	}

	StopMovement();

	ControlledSurvivor->SetActorRotation(FRotator(0.0, To.Rotation().Yaw, 0.0));

	// Nobody is spoken to while hiding from something, nor in the middle of
	// another conversation.
	const ACharacterBase* Body = Cast<ACharacterBase>(Leader);
	const UExcursionCoverComponent* Cover = Body ? Body->GetCoverComponent() : nullptr;
	const UDialogueSubsystem* Dialogue = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDialogueSubsystem>() : nullptr;

	if ((Cover && Cover->IsInCover()) || (Dialogue && Dialogue->IsDialogueActive()))
	{
		return;
	}

	IInteractable::Execute_Interact(ControlledSurvivor.Get(), Leader);
}

void AExcursionSurvivorController::HandleSpokenTo()
{
	StopOutsideDoorway();
	ApplyStance(false, false);

	FoundPhase = EFoundPhase::Spoke;
}

bool AExcursionSurvivorController::Sees(const ACharacter& Leader) const
{
	const APawn* Survivor = GetPawn();

	const float Floor = Survivor->GetActorLocation().Z - Survivor->GetSimpleCollisionHalfHeight();
	const FVector Eyes(Survivor->GetActorLocation().X, Survivor->GetActorLocation().Y, Floor + FoundEyes);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(SurvivorFound), false, Survivor);
	Params.AddIgnoredActor(&Leader);

	// Beside it, over whatever is between them; and never through a wall.
	const FVector Head = Leader.GetActorLocation() + FVector(0.0, 0.0, FVector::Dist2D(Eyes, Leader.GetActorLocation()) < FoundTouch ? FoundEyes - Leader.GetSimpleCollisionHalfHeight() : Leader.GetSimpleCollisionHalfHeight() - 15.0f);

	return !GetWorld()->LineTraceTestByChannel(Eyes, Head, ECC_Visibility, Params);
}

bool AExcursionSurvivorController::IsCalmAround() const
{
	for (TActorIterator<AExplorationEnemyCharacter> It(GetWorld()); It; ++It)
	{
		const EExplorationEnemyState State = It->GetBehaviorState();

		if (State != EExplorationEnemyState::Idle && State != EExplorationEnemyState::Patrol && State != EExplorationEnemyState::Lying && State != EExplorationEnemyState::Dead
			&& FVector::Dist(It->GetActorLocation(), GetPawn()->GetActorLocation()) < FoundCalm)
		{
			return false;
		}
	}

	return true;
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
