// Copyright Xyzto Works

#include "ActorComponents/ExcursionCoverComponent.h"

#include "Nevergone.h"
#include "NevergoneCharacter.h"
#include "Actors/Door.h"
#include "Actors/ExcursionThrowable.h"
#include "Actors/KnockableProp.h"
#include "ActorComponents/CoverSpotComponent.h"
#include "ActorComponents/ExplorationModeComponent.h"
#include "Audio/AudioSubsystem.h"
#include "Characters/CharacterBase.h"
#include "Data/NoiseDefinition.h"
#include "World/ExcursionNoiseSubsystem.h"

#include "Components/CapsuleComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/SpringArmComponent.h"

namespace
{
	// What the detection looks at, by object type: no channel of its own and
	// never the visibility channel. Pawns are not among them. A PhysicsBody
	// (a knockable prop) only counts with a UCoverSpotComponent saying so.
	FCollisionObjectQueryParams MakeCoverObjectParams()
	{
		FCollisionObjectQueryParams Params;

		Params.AddObjectTypesToQuery(ECC_WorldStatic);
		Params.AddObjectTypesToQuery(ECC_WorldDynamic);
		Params.AddObjectTypesToQuery(ECC_PhysicsBody);

		return Params;
	}

	FVector Flat(const FVector& V)
	{
		return FVector(V.X, V.Y, 0.0);
	}

	// The spacing of the lines that look for the edge of the cover. Each edge
	// found is then narrowed down by halves.
	constexpr float EdgeScanStep = 10.0f;

	constexpr int32 EdgeRefineSteps = 3;

	// How far the survivor's centre can be past the edge and still lean on the
	// cover: it brakes there.
	constexpr float EdgeMaxOvershoot = 30.0f;

	// How far past the surface the space beyond an edge must be open.
	constexpr float EdgeOpenDepth = 60.0f;

	// How far inside the top of low cover its height is measured.
	constexpr float TopProbeInset = 8.0f;

	// The same, for a cover thinner than that: a board, a fence.
	constexpr float ThinTopProbeInset = 2.0f;

	// Half the distance between the shoulders enemies look for.
	constexpr float SightHalfShoulders = 15.0f;

	// The points of a hidden body, below the height known to hide it.
	constexpr float HiddenHeadDrop = 5.0f;

	constexpr float HiddenShoulderDrop = 10.0f;

	// The least a slide slows down to near an edge, 0 to 1.
	constexpr float EdgeLeastSlide = 0.15f;

	// How far out of place the body must be to walk back inside the edges, and
	// how hard it does at most.
	constexpr float EdgeSettleTolerance = 3.0f;

	constexpr float EdgeSettleInput = 0.6f;

	// Just inside its edge, a barrel or a column has fallen back from the face the
	// survivor leans on by more than this; a flat piece, rounded corners and all,
	// has not.
	constexpr float CurveProbeInset = 3.0f;

	constexpr float CurveMinDepth = 8.0f;

	// The clearance of the camera, fitted next to a wall: how many sizes are
	// tried, and how far off the wall the one that fits stays.
	constexpr int32 ClearanceSteps = 4;

	constexpr float ClearanceMargin = 2.0f;

	// How finely the least lift over a low wall is looked for, by halves.
	constexpr int32 LiftSteps = 5;

	// How much a held stick may turn and still be the same one, in degrees.
	constexpr float SameStickAngle = 30.0f;

	// The turn left, in degrees, below which the view is at the cover.
	constexpr float LookReachedAngle = 1.0f;

	// A turn of the view past this, in degrees, can make a stick held into the
	// cover point away from it.
	constexpr float ExitBlockTurn = 45.0f;

	// Where along low cover its top is measured, for the camera.
	constexpr float TopProbeSpots[] = { 0.0f, -40.0f, 40.0f, -60.0f, 60.0f };

	// A change of the top smaller than this is not worth a log line.
	constexpr float TopLogStep = 5.0f;

	// How far below the head the shoulder is in a peek past an edge.
	constexpr float PeekShoulderDrop = 15.0f;
}

UExcursionCoverComponent::UExcursionCoverComponent()
{
	// Ticks only while there is something to do: input out of cover, or the
	// cover and its camera.
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UExcursionCoverComponent::BeginPlay()
{
	Super::BeginPlay();

	if (ACharacter* Character = GetCharacter())
	{
		Character->OnCharacterMovementUpdated.AddDynamic(this, &UExcursionCoverComponent::HandleMovementUpdated);
		Character->ReceiveControllerChangedDelegate.AddDynamic(this, &UExcursionCoverComponent::HandleControllerChanged);
	}

	// The first tick finds out whether the camera has a shoulder offset to keep
	// out of the walls, and turns the tick off when there is nothing to do.
	SetComponentTickEnabled(true);
}

void UExcursionCoverComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ExitCover(ECoverExitReason::Forced);

	if (ACharacter* Character = GetCharacter())
	{
		Character->OnCharacterMovementUpdated.RemoveDynamic(this, &UExcursionCoverComponent::HandleMovementUpdated);
		Character->ReceiveControllerChangedDelegate.RemoveDynamic(this, &UExcursionCoverComponent::HandleControllerChanged);
	}

	ReleaseCameraBlocks();

	RestoreCameraNow();

	Super::EndPlay(EndPlayReason);
}

ACharacter* UExcursionCoverComponent::GetCharacter() const
{
	return Cast<ACharacter>(GetOwner());
}

float UExcursionCoverComponent::GetSlideAxis() const
{
	const ACharacter* Character = GetCharacter();

	const UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;

	// Walking to another cover is not a slide along this one.
	if (!bInCover || bSwitching || !Movement)
	{
		return 0.0f;
	}

	return CoverRules::SlideAxisFromVelocity(Character->GetVelocity(), Contact.Normal, Movement->GetMaxSpeed());
}

// ---------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------

FVector UExcursionCoverComponent::ToWorldMove(float Right, float Forward) const
{
	const ACharacter* Character = GetCharacter();

	const AController* Controller = Character ? Character->GetController() : nullptr;

	if (!Controller)
	{
		return FVector::ZeroVector;
	}

	// The same calculation as ANevergoneCharacter::DoMove.
	const FRotator YawRotation(0.0, bInCover && HeldStickYaw.IsSet() ? HeldStickYaw.GetValue() : Controller->GetControlRotation().Yaw, 0.0);

	const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);

	const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

	return ForwardDirection * Forward + RightDirection * Right;
}

bool UExcursionCoverComponent::HandleMoveInput(float Right, float Forward)
{
	LastStick = FVector2D(Right, Forward);

	if (HeldStickYaw.IsSet() && !CoverRules::IsSameStick(HeldStick, LastStick, SameStickAngle))
	{
		HeldStickYaw.Reset();
	}

	const FVector Move = ToWorldMove(Right, Forward);

	// The move input only arrives with the axis away from zero, so the tick
	// reads this frame's one and forgets it.
	bMoveInputThisFrame = true;

	if (!bInCover)
	{
		PendingMove = Move;

		if (!IsComponentTickEnabled())
		{
			SetComponentTickEnabled(true);
		}

		return false;
	}

	return HandleCoverMove(Move);
}

bool UExcursionCoverComponent::HandleCoverMove(const FVector& Move)
{
	ACharacter* Character = GetCharacter();

	if (!Character)
	{
		return false;
	}

	if (Flat(Move).Size() < MinStickMagnitude)
	{
		ResetPush();

		return true;
	}

	const bool bWantsOut = CoverRules::ShouldExitByStick(Move, Contact.Normal, ExitStickThreshold);

	// Read by the view as it is now, and not away from the cover: from here on
	// the player means what it does.
	if (!bWantsOut && !HeldStickYaw.IsSet())
	{
		bStickExitBlocked = false;
	}

	if (bWantsOut && !bStickExitBlocked)
	{
		// The survivor walks away on this same frame: the input is not taken.
		ExitCover(ECoverExitReason::Stick);

		return false;
	}

	if (bSwitching)
	{
		return true;
	}

	// Peeking holds the survivor in place.
	if (IsPeeking())
	{
		ResetPush();

		return true;
	}

	const float Axis = CoverRules::SlideAxis(Move, Contact.Normal);

	if (FMath::Abs(Axis) < SlideDeadZone)
	{
		ResetPush();

		return true;
	}

	PushedSide = Axis > 0.0f ? 1.0f : -1.0f;

	const FVector Direction = CoverRules::SlideTangent(Contact.Normal) * PushedSide;

	// The body stops before an edge, while all of it is still in the cover.
	const float Share = CoverRules::SlideShare(GetRoomToward(PushedSide), EdgeSlowDistance, EdgeLeastSlide);

	const bool bCanSlide = Share > 0.0f && CanSlideToward(Direction);

	const float DeltaTime = GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.0f;

	// Stopped at the edge and still pushing on: that is what switches.
	PushElapsed = CoverRules::AccumulatePush(PushElapsed, !bCanSlide, DeltaTime);

	if (bCanSlide)
	{
		// Through the movement component, so the walls stop the body and the
		// speed is the one of the stance: crouch speed behind low cover,
		// walking speed behind high.
		Character->AddMovementInput(Direction, FMath::Abs(Axis) * Share);
	}
	else if (CoverRules::HasPushedLongEnough(PushElapsed, SwitchPushSeconds))
	{
		ResetPush();

		TrySwitch(Direction);
	}

	return true;
}

// ---------------------------------------------------------------------------
// Tick
// ---------------------------------------------------------------------------

void UExcursionCoverComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const bool bHadInput = bMoveInputThisFrame;

	bMoveInputThisFrame = false;

	if (bInCover)
	{
		TickInCover(DeltaTime, bHadInput);
	}
	else
	{
		TickEntry(DeltaTime, bHadInput);
	}

	UpdateCamera(DeltaTime);

	if (!bInCover && !bCameraActive && !bHadInput)
	{
		SetComponentTickEnabled(false);
	}
}

void UExcursionCoverComponent::TickEntry(float DeltaTime, bool bHadInput)
{
	ACharacter* Character = GetCharacter();

	ACharacterBase* Base = Cast<ACharacterBase>(Character);

	if (!bHadInput || !Character || !Base || !Base->IsInExplorationMode() || !CanTakeCover())
	{
		ResetPush();

		return;
	}

	const FVector Move = PendingMove;

	// What falls does so whatever kind of cover it would make, and on contact,
	// with no push to wait for.
	if (TryKnockOver(Move))
	{
		ResetPush();

		return;
	}

	// The stick must be held, and the survivor pressed against something:
	// walking by a wall is not entering.
	if (Flat(Move).Size() < MinStickMagnitude)
	{
		ResetPush();

		return;
	}

	const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();

	// An angled push meets the surface farther along the stick than straight on.
	const float Reach = (Capsule->GetScaledCapsuleRadius() + EntryReachMargin) / MinPushDot;

	FCoverContact Found;

	EProbeFail Why = EProbeFail::None;

	const bool bFound = ProbeSurface(Character->GetActorLocation(), Move, Reach, EProbeChecks::Entry, Found, &Why);

	if (Why == EProbeFail::Moving && !bMovingLogged)
	{
		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExcursionCoverComponent] %s takes no cover: what it pushes against is still moving"),
			*GetNameSafe(GetOwner()));
	}

	bMovingLogged = Why == EProbeFail::Moving;

	if (!bFound
		|| !CoverRules::IsPushingIntoSurface(Move, Found.Normal, MinPushDot)
		|| !CoverRules::IsPressedAgainst(CoverRules::SpeedIntoSurface(Character->GetVelocity(), Found.Normal), EntryMaxSpeed))
	{
		ResetPush();

		return;
	}

	// The time keeps running along a wall made of several pieces, and when the
	// push slides from one surface to another: only the log notes the change.
	if (Found.Component != PushComponent)
	{
		PushComponent = Found.Component;

		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExcursionCoverComponent] %s pushes against %s: %s cover"),
			*GetNameSafe(GetOwner()), *GetNameSafe(Found.Actor.Get()), CoverRules::HeightName(Found.Height));
	}

	PushElapsed = CoverRules::AccumulatePush(PushElapsed, true, DeltaTime);

	if (CoverRules::HasPushedLongEnough(PushElapsed, EnterPushSeconds))
	{
		EnterContact(Found);
	}
}

void UExcursionCoverComponent::TickInCover(float DeltaTime, bool bHadInput)
{
	ACharacter* Character = GetCharacter();

	ACharacterBase* Base = Cast<ACharacterBase>(Character);

	if (!Character)
	{
		ExitCover(ECoverExitReason::Forced);

		return;
	}

	// The player may have gone to another body.
	UpdateCoverMix();

	// The mode ended under our feet (another person taken, death).
	if (Base && !Base->IsInExplorationMode())
	{
		ExitCover(ECoverExitReason::ModeEnded);

		return;
	}

	// Whatever the survivor leans on is gone.
	if (!Contact.Actor.IsValid() || !Contact.Component.IsValid())
	{
		ExitCover(ECoverExitReason::Forced);

		return;
	}

	// The surface was pushed away, turned or went soft: nothing to lean on.
	if (HasSurfaceChanged())
	{
		ExitCover(ECoverExitReason::SurfaceMoved);

		return;
	}

	// The edge push counts only while the stick is held: let go and it starts over.
	if (!bHadInput && !bSwitching)
	{
		ResetPush();
	}

	if (bSwitching)
	{
		TickSwitch(DeltaTime);

		// The switch may have ended in a failure that left the cover.
		if (!bInCover)
		{
			return;
		}
	}

	if (!bSwitching)
	{
		UpdateEdges();

		SettleInsideEdges();

		TickPeek(DeltaTime);
	}

	// Back to the cover: it faces away from the surface.
	const double TargetYaw = Contact.Normal.Rotation().Yaw;

	const double NewYaw = FMath::FixedTurn(Character->GetActorRotation().Yaw, TargetYaw, FacingTurnRate * DeltaTime);

	Character->SetActorRotation(FRotator(0.0, NewYaw, 0.0));

	UpdateLook(DeltaTime, bHadInput);
}

// ---------------------------------------------------------------------------
// Enter and exit
// ---------------------------------------------------------------------------

bool UExcursionCoverComponent::TryEnterCover(const FVector& TowardDirection, float MaxDistance)
{
	ACharacter* Character = GetCharacter();

	ACharacterBase* Base = Cast<ACharacterBase>(Character);

	if (bInCover || !Character || !Base || !Base->IsInExplorationMode() || !CanTakeCover())
	{
		return false;
	}

	const float Reach = MaxDistance > 0.0f
		? MaxDistance
		: Character->GetCapsuleComponent()->GetScaledCapsuleRadius() + EntryReachMargin;

	if (TryKnockOver(TowardDirection))
	{
		return false;
	}

	FCoverContact Found;

	if (!ProbeSurface(Character->GetActorLocation(), TowardDirection, Reach, EProbeChecks::Entry, Found))
	{
		return false;
	}

	EnterContact(Found);

	return true;
}

bool UExcursionCoverComponent::FindSpotToward(const FVector& Origin, const FVector& Direction, float Reach,
	FCoverSpot& OutSpot) const
{
	const ACharacter* Character = GetCharacter();

	FCoverContact Found;

	if (!Character || !ProbeSurface(Origin, Direction, Reach, EProbeChecks::Spot, Found))
	{
		return false;
	}

	const FVector Stand = Found.Point
		+ Found.Normal * (Character->GetCapsuleComponent()->GetScaledCapsuleRadius() + SwitchStandOff);

	// The probe checked the surface, not where the body would be.
	if (IsInAnyDoorway(Stand, DoorwayMargin))
	{
		return false;
	}

	OutSpot.Stand = FVector(Stand.X, Stand.Y, GetFloorZ());
	OutSpot.Toward = -Found.Normal;

	return true;
}

void UExcursionCoverComponent::FindSpotsAround(const FVector& Center, float Radius, TArray<FCoverSpot>& OutSpots) const
{
	for (int32 Ray = 0; Ray < SwitchProbeRays; ++Ray)
	{
		const FVector Direction = FRotator(0.0f, 360.0f * Ray / SwitchProbeRays, 0.0f).Vector();

		FCoverSpot Spot;

		if (FindSpotToward(Center, Direction, Radius, Spot))
		{
			OutSpots.Add(Spot);
		}
	}
}

void UExcursionCoverComponent::HandleControllerChanged(APawn* Pawn, AController* OldController, AController* NewController)
{
	// The player's camera may be this body's from now on, or no longer.
	SetComponentTickEnabled(true);
}

void UExcursionCoverComponent::HandleMovementUpdated(float DeltaSeconds, FVector OldLocation, FVector OldVelocity)
{
	const ACharacter* Character = GetCharacter();

	if (!Character || !GetWorld())
	{
		return;
	}

	// The one before the update too: the surface may have stopped the body in it.
	ArrivalLog.Add(static_cast<float>(FMath::Max(OldVelocity.Size2D(), Character->GetVelocity().Size2D())),
		GetWorld()->GetTimeSeconds());
}

float UExcursionCoverComponent::GetArrivalSpeed() const
{
	const UWorld* World = GetWorld();

	const ACharacter* Character = GetCharacter();

	if (!World || !Character)
	{
		return 0.0f;
	}

	// The push takes a while, with the body already stopped.
	return FMath::Max(static_cast<float>(Character->GetVelocity().Size2D()),
		ArrivalLog.GetPeak(World->GetTimeSeconds(), PushElapsed + ArrivalMemorySeconds));
}

AKnockableProp* UExcursionCoverComponent::FindBumpedProp(const FVector& Direction) const
{
	// A little thinner than the body, which may already touch it.
	constexpr float Skin = 2.0f;

	const ACharacter* Character = GetCharacter();

	const UWorld* World = GetWorld();

	const FVector Heading = Flat(Direction).GetSafeNormal();

	if (!Character || !World || Heading.IsNearlyZero())
	{
		return nullptr;
	}

	const FVector Location = Character->GetActorLocation();

	const FVector Start(Location.X, Location.Y, GetFloorZ() + CrouchedHideHeight);

	const float Radius = Character->GetCapsuleComponent()->GetScaledCapsuleRadius() - Skin;

	TArray<FHitResult> Hits;

	World->SweepMultiByObjectType(Hits, Start, Start + Heading * (EntryReachMargin + Skin), FQuat::Identity,
		MakeCoverObjectParams(), FCollisionShape::MakeSphere(Radius),
		FCollisionQueryParams(SCENE_QUERY_STAT(CoverBump), false, Character));

	for (const FHitResult& Hit : Hits)
	{
		AKnockableProp* Prop = Cast<AKnockableProp>(Hit.GetActor());

		if (Prop && !Hit.bStartPenetrating && ClassifyHit(Hit) == EHitRole::Cover && !IsSurfaceMoving(Hit.GetComponent())
			&& CoverRules::IsPushingIntoSurface(Heading, Flat(Hit.Normal).GetSafeNormal(), MinPushDot))
		{
			return Prop;
		}
	}

	return nullptr;
}

bool UExcursionCoverComponent::TryKnockOver(const FVector& Direction)
{
	const ACharacter* Character = GetCharacter();

	const float ArrivalSpeed = GetArrivalSpeed();

	if (!Character || CoverRules::ResolveEntry(ArrivalSpeed, NoisyEntrySpeed, true) != ECoverEntry::Knocks)
	{
		return false;
	}

	AKnockableProp* Prop = FindBumpedProp(Direction);

	if (!Prop)
	{
		return false;
	}

	LastEntry = ECoverEntry::Knocks;

	UE_LOG(LogNevergone, Verbose,
		TEXT("[ExcursionCoverComponent] %s arrived at %.0f cm/s: %s falls, no cover"),
		*GetNameSafe(GetOwner()), ArrivalSpeed, *GetNameSafe(Prop));

	Prop->KnockByRunner(Cast<APawn>(GetOwner()), ArrivalSpeed);

	return true;
}

void UExcursionCoverComponent::EnterContact(const FCoverContact& Found)
{
	const float ArrivalSpeed = GetArrivalSpeed();

	LastEntry = CoverRules::ResolveEntry(ArrivalSpeed, NoisyEntrySpeed, false);

	UE_LOG(LogNevergone, Verbose,
		TEXT("[ExcursionCoverComponent] %s arrived at %.0f cm/s (noisy from %.0f): %s entry"),
		*GetNameSafe(GetOwner()), ArrivalSpeed, NoisyEntrySpeed,
		LastEntry == ECoverEntry::Noisy ? TEXT("noisy") : TEXT("silent"));

	EnterCover(Found);

	if (LastEntry == ECoverEntry::Noisy)
	{
		EmitEntryNoise();
	}
}

void UExcursionCoverComponent::EmitEntryNoise() const
{
	if (!CoverEntryNoise)
	{
		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExcursionCoverComponent] %s has no cover entry noise"),
			*GetNameSafe(GetOwner()));

		return;
	}

	// The cover is the noise's source: it does not muffle it for an enemy on
	// the other side.
	if (UExcursionNoiseSubsystem* Noise = UExcursionNoiseSubsystem::Get(this))
	{
		Noise->EmitNoise(CoverEntryNoise, Contact.Point, GetOwner(), nullptr, Contact.Actor.Get());

		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExcursionCoverComponent] %s emitted entry noise %s against %s"),
			*GetNameSafe(GetOwner()), *GetNameSafe(CoverEntryNoise), *GetNameSafe(Contact.Actor.Get()));
	}
}

void UExcursionCoverComponent::UpdateCoverMix()
{
	const bool bWanted = bInCover && IsPlayerCharacter();

	if (bCoverMixOn == bWanted)
	{
		return;
	}

	const UGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;

	UAudioSubsystem* Audio = GameInstance ? GameInstance->GetSubsystem<UAudioSubsystem>() : nullptr;

	bCoverMixOn = bWanted;

	if (Audio)
	{
		Audio->SetCoverMixActive(bWanted, this);

		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExcursionCoverComponent] %s cover mix %s"),
			*GetNameSafe(GetOwner()),
			Audio->IsCoverMixActive() ? TEXT("on") : bWanted ? TEXT("not available") : TEXT("off"));
	}
}

void UExcursionCoverComponent::EnterCover(const FCoverContact& NewContact)
{
	ACharacter* Character = GetCharacter();

	if (bInCover || !Character)
	{
		return;
	}

	bWasCrouchedBeforeCover = Character->bIsCrouched;

	bInCover = true;

	bSwitching = false;

	PushedSide = 0.0f;

	HeldStickYaw.Reset();

	Contact = NewContact;

	AnchorSurface();

	CameraSide = 0.0f;

	HiddenTopZ.Reset();

	UpdateEdges();

	ResetPush();

	// Running into cover is allowed, but the run ends there.
	if (UExplorationModeComponent* Mode = Character->FindComponentByClass<UExplorationModeComponent>())
	{
		Mode->EndSprint();
	}

	ApplyPosture(Contact.Height);

	if (ACharacterBase* Base = Cast<ACharacterBase>(Character))
	{
		Base->SetFacingClaim(EFacingSource::Cover, true);
	}

	BlockCameraWith(Contact.Component.Get());

	SetComponentTickEnabled(true);

	UE_LOG(LogNevergone, Verbose,
		TEXT("[ExcursionCoverComponent] %s entered %s cover on %s"),
		*GetNameSafe(GetOwner()), CoverRules::HeightName(Contact.Height), *GetNameSafe(Contact.Actor.Get()));

	UpdateCoverMix();
}

void UExcursionCoverComponent::ExitCover(ECoverExitReason Reason)
{
	if (!bInCover)
	{
		return;
	}

	EndPeek();

	const ECoverHeight Left = Contact.Height;

	bInCover = false;

	bSwitching = false;

	HeldStickYaw.Reset();

	bStickExitBlocked = false;

	ResetPush();

	ReleaseCameraBlocks();

	ACharacter* Character = GetCharacter();

	if (ACharacterBase* Base = Cast<ACharacterBase>(Character))
	{
		Base->SetFacingClaim(EFacingSource::Cover, false);
	}

	// Behind low cover the stance was the cover's: it goes back to the one
	// from before. The camera blends out on the next ticks. A jump out of it
	// stands up: a crouched survivor cannot jump.
	if (Left == ECoverHeight::Low && Character)
	{
		if (bWasCrouchedBeforeCover && Reason != ECoverExitReason::Jump)
		{
			Character->Crouch();
		}
		else
		{
			Character->UnCrouch();
		}
	}

	UE_LOG(LogNevergone, Verbose,
		TEXT("[ExcursionCoverComponent] %s left %s cover on %s: %s"),
		*GetNameSafe(GetOwner()), CoverRules::HeightName(Left), *GetNameSafe(Contact.Actor.Get()),
		CoverRules::ExitReasonName(Reason));

	Contact = FCoverContact();

	UpdateCoverMix();
}

void UExcursionCoverComponent::SetStanceAfterCover(bool bCrouched)
{
	if (bInCover)
	{
		bWasCrouchedBeforeCover = bCrouched;
	}
}

bool UExcursionCoverComponent::CanTakeCover() const
{
	const ACharacter* Character = GetCharacter();

	const UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;

	if (!Movement || !Movement->IsMovingOnGround())
	{
		return false;
	}

	// The follower has no exploration mode of its own to ask.
	const UExplorationModeComponent* Mode = Character->FindComponentByClass<UExplorationModeComponent>();

	return !Mode || Mode->AllowsCover();
}

void UExcursionCoverComponent::ApplyPosture(ECoverHeight Height)
{
	ACharacter* Character = GetCharacter();

	if (!Character)
	{
		return;
	}

	if (Height == ECoverHeight::Low)
	{
		Character->Crouch();
	}
	else if (Height == ECoverHeight::High)
	{
		Character->UnCrouch();
	}
}

void UExcursionCoverComponent::ResetPush()
{
	PushElapsed = 0.0f;

	PushComponent.Reset();
}

void UExcursionCoverComponent::AnchorSurface()
{
	AnchorComponent = Contact.Component;

	if (const UPrimitiveComponent* Surface = Contact.Component.Get())
	{
		AnchorTransform = Surface->GetComponentTransform();
	}
}

bool UExcursionCoverComponent::HasSurfaceChanged() const
{
	const UPrimitiveComponent* Surface = Contact.Component.Get();

	// Not anchored to what Contact leans on: nothing to compare with.
	if (!Surface || AnchorComponent != Contact.Component)
	{
		return false;
	}

	const FTransform Current = Surface->GetComponentTransform();

	// Solid for a pawn, as it had to be to count as cover in the first place.
	// The leaf of a door says it itself: a broken one is solid and no cover.
	const ADoor* Door = Cast<ADoor>(Contact.Actor.Get());

	const bool bStillCover = Door
		? Door->IsLeafCover()
		: Surface->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block;

	if (!Surface->IsQueryCollisionEnabled() || !bStillCover)
	{
		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExcursionCoverComponent] %s: %s on %s is no longer cover"),
			*GetNameSafe(GetOwner()), *GetNameSafe(Surface), *GetNameSafe(Contact.Actor.Get()));

		return true;
	}

	if (CoverRules::HasSurfaceMoved(AnchorTransform, Current, SurfaceMoveTolerance, SurfaceTurnTolerance))
	{
		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExcursionCoverComponent] %s: %s on %s moved %.1f cm and turned %.1f deg (tolerance %.1f cm, %.1f deg)"),
			*GetNameSafe(GetOwner()), *GetNameSafe(Surface), *GetNameSafe(Contact.Actor.Get()),
			FVector::Dist(AnchorTransform.GetLocation(), Current.GetLocation()),
			FMath::RadiansToDegrees(AnchorTransform.GetRotation().AngularDistance(Current.GetRotation())),
			SurfaceMoveTolerance, SurfaceTurnTolerance);

		return true;
	}

	return false;
}

// ---------------------------------------------------------------------------
// Edges and slits
// ---------------------------------------------------------------------------

FVector UExcursionCoverComponent::GetSurfaceAtBody() const
{
	const ACharacter* Character = GetCharacter();

	if (!Character)
	{
		return Contact.Point;
	}

	const FVector Tangent = CoverRules::SlideTangent(Contact.Normal);

	const FVector Surface = Contact.Point
		+ Tangent * FVector::DotProduct(Flat(Character->GetActorLocation() - Contact.Point), Tangent);

	return FVector(Surface.X, Surface.Y, GetFloorZ());
}

float UExcursionCoverComponent::FindEdge(float Side) const
{
	const ACharacter* Character = GetCharacter();

	if (!Character)
	{
		return CoverRules::NoEdge;
	}

	const FVector Along = CoverRules::SlideTangent(Contact.Normal) * Side;

	const FVector Surface = GetSurfaceAtBody();

	// The height that makes this cover what it is. A forced height may not be
	// there in the geometry: the crouched one always is.
	const float Height = Contact.Height == ECoverHeight::High
		&& BlocksAtHeight(Contact.Point, Contact.Normal, StandingHideHeight) ? StandingHideHeight : CrouchedHideHeight;

	const auto IsCovered = [&](float Distance)
	{
		return BlocksAtHeight(Surface + Along * Distance, Contact.Normal, Height);
	};

	float Range = CameraEdgeDistance + CameraEdgeHysteresis;

	// Against another wall the cover ends in a corner, which is no edge.
	const FVector Body = Character->GetActorLocation();

	const FVector Start(Body.X, Body.Y, GetFloorZ() + Height);

	FHitResult Wall;

	if (FindFirstOnLine(Start, Start + Along * (Range + EdgeClearance), &Wall) != EHitRole::Ignore)
	{
		Range = FMath::Min(Range, Wall.Distance - EdgeClearance);
	}

	// From the survivor on, or from the nearest covered point when it stopped a
	// little past an edge.
	float Distance = 0.0f;

	if (!IsCovered(0.0f))
	{
		Distance = -EdgeMaxOvershoot;

		while (Distance <= EdgeMaxOvershoot && !IsCovered(Distance))
		{
			Distance += EdgeScanStep;
		}

		if (Distance > EdgeMaxOvershoot)
		{
			return CoverRules::NoEdge;
		}
	}

	// Where the cover stopped, while the scan is past it.
	TOptional<float> Edge;

	for (; Distance <= Range; Distance += EdgeScanStep)
	{
		if (IsCovered(Distance))
		{
			Edge.Reset();

			continue;
		}

		float From = Distance;

		if (!Edge.IsSet())
		{
			float Covered = Distance - EdgeScanStep;

			for (int32 Refine = 0; Refine < EdgeRefineSteps; ++Refine)
			{
				const float Middle = (Covered + From) * 0.5f;

				(IsCovered(Middle) ? Covered : From) = Middle;
			}

			Edge = From;
		}

		// Something solid past it (a closed door, the far side of a slit): the
		// cover goes on for all that matters here, unless the space opens up
		// before more of it comes (a thin post by the edge).
		const FVector Beyond = Surface + Along * (From + EdgeClearance) + FVector(0.0, 0.0, Height);

		if (FindFirstOnLine(Beyond + Contact.Normal * ProbeStandoff, Beyond - Contact.Normal * EdgeOpenDepth)
			== EHitRole::Ignore)
		{
			return Edge.GetValue();
		}
	}

	return CoverRules::NoEdge;
}

void UExcursionCoverComponent::UpdateEdges()
{
	RightEdge = FindEdge(1.0f);

	LeftEdge = FindEdge(-1.0f);

	CameraSide = CoverRules::CameraSide(RightEdge, LeftEdge, CameraEdgeDistance, CameraSide, CameraEdgeHysteresis);

	SlitOffset.Reset();

	const ACharacter* Character = GetCharacter();

	const UCoverSpotComponent* Spot = UCoverSpotComponent::Find(Contact.Actor.Get());

	if (!Character || !Spot || Spot->GetSlits().IsEmpty())
	{
		return;
	}

	TArray<FVector> Points;
	TArray<float> HalfWidths;

	for (const FCoverSlit& Slit : Spot->GetSlits())
	{
		Points.Add(Spot->GetSlitLocation(Slit));

		HalfWidths.Add(Slit.Width * 0.5f);
	}

	float Offset = 0.0f;

	const int32 Picked = CoverRules::PickSlit(Character->GetActorLocation(), CoverRules::SlideTangent(Contact.Normal),
		Points, HalfWidths, SlitReach, SlitDepth, Offset);

	if (Picked != INDEX_NONE)
	{
		SlitOffset = Offset;

		SlitHalfWidth = HalfWidths[Picked];
	}
}

// ---------------------------------------------------------------------------
// Peek
// ---------------------------------------------------------------------------

bool UExcursionCoverComponent::BeginPeek()
{
	// A tap can follow another before the first has run out.
	if (!bInCover || bSwitching || (IsPeeking() && PeekPhase != ECoverPeekPhase::Quick))
	{
		return false;
	}

	UpdateEdges();

	const FCoverPeekSpot Spot = CoverRules::ResolvePeek(Contact.Height, RightEdge, LeftEdge, PeekEdgeReach, SlitOffset,
		PushedSide);

	if (Spot.Type == ECoverPeekType::None)
	{
		return false;
	}

	EndPeek();

	Peek = Spot;

	PeekElapsed = 0.0f;

	PeekReleasedAt.Reset();

	PeekPhase = ECoverPeekPhase::Pressed;

	// Nothing to measure: low cover never reaches the standing height.
	PeekTopZ = Spot.Type == ECoverPeekType::Over ? FindCoverTop().Get(GetFloorZ() + StandingHideHeight) : 0.0f;

	ResetPush();

	UE_LOG(LogNevergone, Verbose,
		TEXT("[ExcursionCoverComponent] %s starts to peek on %s: %s, side %+.0f"),
		*GetNameSafe(GetOwner()), *GetNameSafe(Contact.Actor.Get()), CoverRules::PeekTypeName(Peek.Type), Peek.Side);

	if (Peek.Type == ECoverPeekType::Slit)
	{
		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExcursionCoverComponent] %s uses the slit of %s, %.0f cm along the cover"),
			*GetNameSafe(GetOwner()), *GetNameSafe(Contact.Actor.Get()), SlitOffset.Get(0.0f));
	}

	return true;
}

void UExcursionCoverComponent::ReleasePeek()
{
	if (!IsPeeking() || PeekReleasedAt.IsSet())
	{
		return;
	}

	PeekReleasedAt = PeekElapsed;

	const ECoverPeekPhase Next = CoverRules::PeekPhase(PeekElapsed, PeekReleasedAt, PeekTapSeconds, QuickPeekSeconds);

	if (Next == ECoverPeekPhase::Done)
	{
		EndPeek();
	}
	else
	{
		PeekPhase = Next;
	}
}

void UExcursionCoverComponent::EndPeek()
{
	if (!IsPeeking())
	{
		return;
	}

	UE_LOG(LogNevergone, Verbose,
		TEXT("[ExcursionCoverComponent] %s ends the peek: %s, side %+.0f, %s for %.2fs"),
		*GetNameSafe(GetOwner()), CoverRules::PeekTypeName(Peek.Type), Peek.Side,
		PeekPhase == ECoverPeekPhase::Held ? TEXT("held") : TEXT("tap"), PeekElapsed);

	PeekPhase = ECoverPeekPhase::Done;

	Peek = FCoverPeekSpot();

	bPeekExposed = false;

	PeekReleasedAt.Reset();
}

void UExcursionCoverComponent::TickPeek(float DeltaTime)
{
	if (!IsPeeking())
	{
		return;
	}

	PeekElapsed += DeltaTime;

	const ECoverPeekPhase Next = CoverRules::PeekPhase(PeekElapsed, PeekReleasedAt, PeekTapSeconds, QuickPeekSeconds);

	// The opening may close meanwhile: a door shut past the edge.
	const bool bEdgeGone = Peek.Type == ECoverPeekType::Edge
		&& (Peek.Side > 0.0f ? RightEdge : LeftEdge) == CoverRules::NoEdge;

	if (Next == ECoverPeekPhase::Done || bEdgeGone)
	{
		EndPeek();

		return;
	}

	PeekPhase = Next;
}

TOptional<float> UExcursionCoverComponent::FindCoverTop(float Along) const
{
	// Standing a little past an edge, the cover is to the side.
	const FVector Surface = GetSurfaceAtBody()
		+ CoverRules::SlideTangent(Contact.Normal) * (Along + CoverRules::HiddenShift(RightEdge - Along, LeftEdge + Along, TopProbeInset));

	for (const float Inset : { TopProbeInset, ThinTopProbeInset })
	{
		const FVector Inside = Surface - Contact.Normal * Inset;

		FHitResult Top;

		if (FindFirstOnLine(Inside + FVector(0.0, 0.0, StandingHideHeight), Inside + FVector(0.0, 0.0, CrouchedHideHeight), &Top)
			!= EHitRole::Ignore)
		{
			return static_cast<float>(Top.ImpactPoint.Z);
		}
	}

	return TOptional<float>();
}

bool UExcursionCoverComponent::CanThrowFromPeek() const
{
	return IsPeekHeld() && Peek.Type != ECoverPeekType::Slit;
}

bool UExcursionCoverComponent::GetPeekThrowOrigin(FVector& OutOrigin) const
{
	const ACharacter* Character = GetCharacter();

	const UWorld* World = GetWorld();

	if (!Character || !World || !CanThrowFromPeek())
	{
		return false;
	}

	// What the thrown object itself would hit on the way: its channel, its size
	// and no pawns.
	FCollisionQueryParams Params(SCENE_QUERY_STAT(CoverPeekThrow), false, Character);

	FCollisionResponseParams Responses;
	Responses.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);

	const auto Reach = [&](const FVector& From, const FVector& To)
	{
		FHitResult Hit;

		return World->SweepSingleByChannel(Hit, From, To, FQuat::Identity, ECC_WorldDynamic,
			FCollisionShape::MakeSphere(AExcursionThrowable::FlightRadius), Params, Responses) ? Hit.Location : To;
	};

	const FVector Body = Character->GetActorLocation();

	const FVector Surface = GetSurfaceAtBody();

	if (Peek.Type == ECoverPeekType::Over)
	{
		// Up first, then to the surface: straight there would cross the edge of
		// the top.
		const FVector Above(Body.X, Body.Y, PeekTopZ + PeekThrowOut);

		const FVector Risen = Reach(Body, Above);

		OutOrigin = Reach(Risen, FVector(Surface.X, Surface.Y, Risen.Z));

		return true;
	}

	const double Z = GetFloorZ() + PeekThrowHeight;

	const FVector Past = Surface + CoverRules::SlideTangent(Contact.Normal)
		* (Peek.Side * ((Peek.Side > 0.0f ? RightEdge : LeftEdge) + PeekThrowOut));

	// Aside first, then to the surface: straight there would cross the corner.
	const FVector Aside = Past + Contact.Normal * FVector::DotProduct(Body - Surface, Contact.Normal);

	const FVector Out = Reach(FVector(Body.X, Body.Y, Z), FVector(Aside.X, Aside.Y, Z));

	OutOrigin = Reach(Out, Out + Flat(Past - Aside));

	return true;
}

void UExcursionCoverComponent::NotifyPeekThrow(const FVector& Origin) const
{
	UE_LOG(LogNevergone, Verbose,
		TEXT("[ExcursionCoverComponent] %s throws from the peek (%s, side %+.0f) at %s"),
		*GetNameSafe(GetOwner()), CoverRules::PeekTypeName(Peek.Type), Peek.Side, *Origin.ToCompactString());
}

// ---------------------------------------------------------------------------
// Sight
// ---------------------------------------------------------------------------

bool UExcursionCoverComponent::GetSightPoints(TArray<FVector, TInlineAllocator<4>>& OutPoints) const
{
	OutPoints.Reset();

	// Walking to another cover the body is in the open.
	if (!bInCover || bSwitching)
	{
		return false;
	}

	const FVector Right = CoverRules::SlideTangent(Contact.Normal);

	const FVector Body = GetSurfaceAtBody() + Contact.Normal * SightDepth;

	const auto At = [](const FVector& Base, double Height) { return Base + FVector(0.0, 0.0, Height); };

	// Hidden, the body stays inside the edges, and off the slit too: it hides
	// what it is next to.
	float HiddenRight = RightEdge;

	float HiddenLeft = LeftEdge;

	if (SlitOffset.IsSet())
	{
		if (SlitOffset.GetValue() >= 0.0f)
		{
			HiddenRight = FMath::Min(HiddenRight, SlitOffset.GetValue() - SlitHalfWidth);
		}
		else
		{
			HiddenLeft = FMath::Min(HiddenLeft, -SlitOffset.GetValue() - SlitHalfWidth);
		}
	}

	const FVector Hidden = Body + Right * CoverRules::HiddenShift(HiddenRight, HiddenLeft, HiddenInset);

	const float HideHeight = Contact.Height == ECoverHeight::High ? StandingHideHeight : CrouchedHideHeight;

	OutPoints.Add(At(Hidden, HideHeight - HiddenHeadDrop));

	switch (GetPeekType())
	{
	case ECoverPeekType::Edge:
	{
		const FVector Out = Right * Peek.Side;

		const float Edge = Peek.Side > 0.0f ? RightEdge : LeftEdge;

		// The other shoulder stays behind.
		OutPoints.Add(At(Hidden - Out * SightHalfShoulders, HideHeight - HiddenShoulderDrop));

		OutPoints.Add(At(Body + Out * (Edge + PeekHeadOut), StandingHideHeight));

		OutPoints.Add(At(Body + Out * (Edge + PeekShoulderOut), StandingHideHeight - PeekShoulderDrop));

		break;
	}

	case ECoverPeekType::Over:
		OutPoints.Add(At(Hidden, HideHeight - HiddenShoulderDrop));

		OutPoints.Add(FVector(Body.X, Body.Y, PeekTopZ + PeekHeadOut));

		OutPoints.Add(FVector(Body.X, Body.Y, PeekTopZ + PeekShoulderOut) + Right * SightHalfShoulders);

		break;

	default:
		OutPoints.Add(At(Hidden + Right * SightHalfShoulders, HideHeight - HiddenShoulderDrop));

		OutPoints.Add(At(Hidden - Right * SightHalfShoulders, HideHeight - HiddenShoulderDrop));

		break;
	}

	return true;
}

float UExcursionCoverComponent::GetSightExposure(const FVector& Viewer) const
{
	if (!bInCover || !IsPeeking() || bPeekExposed || !CoverRules::IsAcrossCover(Viewer, Contact.Point, Contact.Normal))
	{
		return 1.0f;
	}

	return CoverRules::PeekExposure(Peek.Type, IsPeekHeld() ? PeekElapsed - PeekTapSeconds : 0.0f, MinPeekExposure,
		PeekExposureGrowSeconds);
}

// ---------------------------------------------------------------------------
// Slide and switch
// ---------------------------------------------------------------------------

float UExcursionCoverComponent::GetRoomToward(float Side) const
{
	const float Edge = Side > 0.0f ? RightEdge : LeftEdge;

	const float Room = Edge - EdgeBodyInset;

	// Far from it there is nothing to tell yet.
	if (Edge == CoverRules::NoEdge || Room > EdgeSlowDistance)
	{
		return Room;
	}

	return CurvesAway(Side, Edge) ? CoverRules::NoEdge : Room;
}

bool UExcursionCoverComponent::CurvesAway(float Side, float Edge) const
{
	if (Edge <= CurveProbeInset)
	{
		return false;
	}

	const FVector Beside = GetSurfaceAtBody()
		+ CoverRules::SlideTangent(Contact.Normal) * (Side * (Edge - CurveProbeInset));

	const FVector Start(Beside.X + Contact.Normal.X * ProbeStandoff, Beside.Y + Contact.Normal.Y * ProbeStandoff,
		GetFloorZ() + CrouchedHideHeight);

	FHitResult Hit;

	return FindFirstOnLine(Start, Start - Contact.Normal * (ProbeStandoff + ProbeDepth), &Hit) != EHitRole::Ignore
		&& Hit.GetComponent() == Contact.Component.Get()
		&& Hit.Distance - ProbeStandoff > CurveMinDepth;
}

void UExcursionCoverComponent::SettleInsideEdges()
{
	ACharacter* Character = GetCharacter();

	if (!Character || IsPeeking())
	{
		return;
	}

	const float RoomRight = GetRoomToward(1.0f);

	const float RoomLeft = GetRoomToward(-1.0f);

	// In a piece narrower than the body, the middle of it.
	const float Shift = CoverRules::HiddenShift(RoomRight, RoomLeft, 0.0f);

	if (FMath::Abs(Shift) > EdgeSettleTolerance)
	{
		Character->AddMovementInput(CoverRules::SlideTangent(Contact.Normal) * FMath::Sign(Shift),
			FMath::Min(CoverRules::SlideShare(FMath::Abs(Shift), EdgeSlowDistance, EdgeLeastSlide), EdgeSettleInput));
	}
}

bool UExcursionCoverComponent::CanSlideToward(const FVector& Direction)
{
	const ACharacter* Character = GetCharacter();

	if (!Character)
	{
		return false;
	}

	// One step ahead, looking back at the cover: the same surface at the
	// same height means it goes on. The size and the doorway were settled on
	// entering; here only the edge matters.
	const FVector Ahead = Character->GetActorLocation() + Direction * EdgeLookahead;

	const float Reach = Character->GetCapsuleComponent()->GetScaledCapsuleRadius() + EntryReachMargin;

	FCoverContact Found;

	if (!ProbeSurface(Ahead, -Contact.Normal, Reach, EProbeChecks::None, Found)
		|| Found.Height != Contact.Height
		|| FVector::DotProduct(Found.Normal, Contact.Normal) < SameSurfaceDot)
	{
		return false;
	}

	// Another piece of the same cover (a wall in several parts): the camera
	// follows it, and the normal turns with a wall that curves.
	const bool bOtherPiece = Found.Component != Contact.Component;

	if (bOtherPiece)
	{
		ReleaseCameraBlocks();

		BlockCameraWith(Found.Component.Get());
	}

	// Round a curve the view follows the cover: so does what a held stick means.
	if (HeldStickYaw.IsSet())
	{
		HeldStickYaw = static_cast<float>(HeldStickYaw.GetValue()
			+ FMath::FindDeltaAngleDegrees(Contact.Normal.Rotation().Yaw, Found.Normal.Rotation().Yaw));
	}

	Contact = Found;

	// Sliding along the same piece keeps the anchor: that is how a prop pushed
	// along is told from one that stays.
	if (bOtherPiece)
	{
		AnchorSurface();
	}

	return true;
}

void UExcursionCoverComponent::TrySwitch(const FVector& Direction)
{
	const ACharacter* Character = GetCharacter();

	if (!Character || SwitchProbeRays < 1)
	{
		return;
	}

	const FVector Location = Character->GetActorLocation();

	const float StandOff = Character->GetCapsuleComponent()->GetScaledCapsuleRadius() + SwitchStandOff;

	TArray<FCoverContact> Candidates;
	TArray<FVector> Points;
	TArray<FVector> Normals;

	int32 Found = 0;
	int32 TooNear = 0;
	int32 InDoorway = 0;

	// What the probes that found nothing ran into, by EProbeFail.
	int32 Failed[static_cast<int32>(EProbeFail::Count)] = {};

	const auto Consider = [&](const FCoverContact& Candidate)
	{
		++Found;

		// The piece the survivor leans on does not count, unless it is a far
		// part of the same mesh past a gap (a wall with a doorway cut in it).
		if (Candidate.Component == Contact.Component
			&& FVector::DotProduct(Flat(Candidate.Point - Location), Direction) < SwitchSameCoverMinDistance)
		{
			++TooNear;

			return;
		}

		// Where the survivor would stand against it: not in the opening itself.
		const FVector Stand = Candidate.Point + Candidate.Normal * StandOff;

		if (IsInAnyDoorway(Stand, 0.0f))
		{
			++InDoorway;

			return;
		}

		Candidates.Add(Candidate);

		Points.Add(Stand);

		Normals.Add(Candidate.Normal);
	};

	// Around the survivor, for any cover that is near in that direction.
	for (int32 Ray = 0; Ray < SwitchProbeRays; ++Ray)
	{
		const double Angle = 2.0 * PI * Ray / SwitchProbeRays;

		FCoverContact Candidate;

		EProbeFail Why = EProbeFail::None;

		if (ProbeSurface(Location, FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0), SwitchRadius,
			EProbeChecks::Switch, Candidate, &Why))
		{
			Consider(Candidate);
		}
		else
		{
			++Failed[static_cast<int32>(Why)];
		}
	}

	// Along the way, looking back at the wall: the one that goes on past a gap
	// or an open door, however short a piece of it there is.
	// A switch ends within SwitchArriveRadius of the stand point, so the wall
	// may be that much farther than at the start of a slide.
	const float Reach = Character->GetCapsuleComponent()->GetScaledCapsuleRadius() + EntryReachMargin
		+ SwitchArriveRadius;

	for (float Along = SwitchForwardStep; Along <= SwitchRadius; Along += SwitchForwardStep)
	{
		FCoverContact Candidate;

		EProbeFail Why = EProbeFail::None;

		if (ProbeSurface(Location + Direction * Along, -Contact.Normal, Reach, EProbeChecks::Switch, Candidate, &Why))
		{
			Consider(Candidate);
		}
		else
		{
			++Failed[static_cast<int32>(Why)];
		}
	}

	const int32 Picked = CoverRules::PickAdjacent(Location, Direction, Points, Normals, Contact.Normal,
		SwitchRadius, SwitchMinDot, SwitchSameFacingDot);

	if (Picked == INDEX_NONE)
	{
		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExcursionCoverComponent] %s found no cover to switch to from %s: %d probes hit, %d on the same piece too near, %d in a doorway, %d left; refused: %d nothing, %d not cover, %d steep, %d no height, %d too narrow, %d doorway, %d moving; at %s, normal %s, going %s"),
			*GetNameSafe(GetOwner()), *GetNameSafe(Contact.Actor.Get()), Found, TooNear, InDoorway, Candidates.Num(),
			Failed[static_cast<int32>(EProbeFail::NoSurface)], Failed[static_cast<int32>(EProbeFail::Blocked)],
			Failed[static_cast<int32>(EProbeFail::Steep)], Failed[static_cast<int32>(EProbeFail::NoHeight)],
			Failed[static_cast<int32>(EProbeFail::TooNarrow)], Failed[static_cast<int32>(EProbeFail::Doorway)],
			Failed[static_cast<int32>(EProbeFail::Moving)],
			*Location.ToCompactString(), *Contact.Normal.ToCompactString(), *Direction.ToCompactString());

		return;
	}

	bSwitching = true;

	SwitchTarget = Candidates[Picked];

	SwitchStandPoint = Points[Picked];

	if (const UPrimitiveComponent* Surface = SwitchTarget.Component.Get())
	{
		SwitchTargetTransform = Surface->GetComponentTransform();
	}

	SwitchElapsed = 0.0f;

	UE_LOG(LogNevergone, Verbose,
		TEXT("[ExcursionCoverComponent] %s switches from %s to %s cover on %s"),
		*GetNameSafe(GetOwner()), *GetNameSafe(Contact.Actor.Get()), CoverRules::HeightName(SwitchTarget.Height),
		*GetNameSafe(SwitchTarget.Actor.Get()));
}

void UExcursionCoverComponent::TickSwitch(float DeltaTime)
{
	ACharacter* Character = GetCharacter();

	if (!Character)
	{
		return;
	}

	SwitchElapsed += DeltaTime;

	const FVector ToTarget = Flat(SwitchStandPoint - Character->GetActorLocation());

	UPrimitiveComponent* Target = SwitchTarget.Component.Get();

	// Knocked over on the way: it falls, or lies somewhere else.
	const bool bTargetFell = Target && Target->IsSimulatingPhysics()
		&& (IsSurfaceMoving(Target) || CoverRules::HasSurfaceMoved(SwitchTargetTransform, Target->GetComponentTransform(),
			SurfaceMoveTolerance, SurfaceTurnTolerance));

	if (!Target || bTargetFell || SwitchElapsed >= SwitchTimeoutSeconds)
	{
		// Could not get there: back to the edge, still in the same cover.
		bSwitching = false;

		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExcursionCoverComponent] %s gave up switching to %s"),
			*GetNameSafe(GetOwner()), *GetNameSafe(SwitchTarget.Actor.Get()));

		return;
	}

	if (ToTarget.Size() > SwitchArriveRadius)
	{
		Character->AddMovementInput(ToTarget.GetSafeNormal(), 1.0f);

		return;
	}

	// Arrived: the stance is now the new cover's.
	ReleaseCameraBlocks();

	Contact = SwitchTarget;

	AnchorSurface();

	bSwitching = false;

	CameraSide = 0.0f;

	HiddenTopZ.Reset();

	UpdateEdges();

	ApplyPosture(Contact.Height);

	BlockCameraWith(Contact.Component.Get());

	UE_LOG(LogNevergone, Verbose,
		TEXT("[ExcursionCoverComponent] %s switched to %s cover on %s"),
		*GetNameSafe(GetOwner()), CoverRules::HeightName(Contact.Height), *GetNameSafe(Contact.Actor.Get()));
}

// ---------------------------------------------------------------------------
// Detection
// ---------------------------------------------------------------------------

float UExcursionCoverComponent::GetFloorZ() const
{
	const ACharacter* Character = GetCharacter();

	return Character
		? static_cast<float>(Character->GetActorLocation().Z - Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight())
		: 0.0f;
}

UExcursionCoverComponent::EHitRole UExcursionCoverComponent::ClassifyHit(const FHitResult& Hit) const
{
	const AActor* Actor = Hit.GetActor();

	const UPrimitiveComponent* Component = Hit.GetComponent();

	if (!Actor || !Component)
	{
		return EHitRole::Ignore;
	}

	const UCoverSpotComponent* Spot = UCoverSpotComponent::Find(Actor);

	// Of a door, only the solid leaf of an open one is cover, from behind. Any other leaf,
	// and what seals the doorway, is a surface that is not. The interaction
	// volume around it is nothing at all.
	if (const ADoor* Door = Cast<ADoor>(Actor))
	{
		if (Door->IsLeaf(Component))
		{
			const bool bCover = Door->IsLeafCover() && !(Spot && Spot->IsExcluded())
				&& !Door->IsFacingDoorway(Hit.ImpactPoint, Hit.ImpactNormal);

			return bCover ? EHitRole::Cover : EHitRole::Blocked;
		}

		return Component->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block ? EHitRole::Blocked : EHitRole::Ignore;
	}

	if (Spot && Spot->IsExcluded())
	{
		return EHitRole::Blocked;
	}

	// A component that does not block pawns (a trigger, an interaction box, a
	// device) is not a surface at all: it neither is cover nor hides anything,
	// even on an actor that carries a UCoverSpotComponent.
	const bool bBlocksPawn = Component->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block;

	if (!bBlocksPawn)
	{
		return EHitRole::Ignore;
	}

	if (!CoverRules::IsCoverCandidate(bBlocksPawn, Component->GetCollisionObjectType() == ECC_PhysicsBody,
		Spot && Spot->CountsAsCover()))
	{
		return EHitRole::Ignore;
	}

	return EHitRole::Cover;
}

UExcursionCoverComponent::EHitRole UExcursionCoverComponent::FindFirstOnLine(const FVector& Start,
	const FVector& End, FHitResult* OutHit) const
{
	const UWorld* World = GetWorld();

	if (!World)
	{
		return EHitRole::Ignore;
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(CoverHeightProbe), false, GetOwner());

	TArray<FHitResult> Hits;

	World->LineTraceMultiByObjectType(Hits, Start, End, MakeCoverObjectParams(), Params);

	Hits.Sort([](const FHitResult& A, const FHitResult& B) { return A.Time < B.Time; });

	// The first thing that matters decides: a door in front of a wall hides it.
	for (const FHitResult& Hit : Hits)
	{
		const EHitRole Role = ClassifyHit(Hit);

		if (Role != EHitRole::Ignore)
		{
			if (OutHit)
			{
				*OutHit = Hit;
			}

			return Role;
		}
	}

	return EHitRole::Ignore;
}

bool UExcursionCoverComponent::LineHitsCover(const FVector& Start, const FVector& End) const
{
	return FindFirstOnLine(Start, End) == EHitRole::Cover;
}

bool UExcursionCoverComponent::BlocksAtHeight(const FVector& Point, const FVector& Normal, float Height) const
{
	const double Z = GetFloorZ() + Height;

	const FVector Start(Point.X + Normal.X * ProbeStandoff, Point.Y + Normal.Y * ProbeStandoff, Z);

	const FVector End(Point.X - Normal.X * ProbeDepth, Point.Y - Normal.Y * ProbeDepth, Z);

	return LineHitsCover(Start, End);
}

bool UExcursionCoverComponent::IsInAnyDoorway(const FVector& Location, float Margin) const
{
	const UWorld* World = GetWorld();

	if (!World)
	{
		return false;
	}

	for (TActorIterator<ADoor> It(World); It; ++It)
	{
		if (It->IsPointInDoorway(Location, Margin))
		{
			return true;
		}
	}

	return false;
}

bool UExcursionCoverComponent::IsSurfaceMoving(UPrimitiveComponent* Component) const
{
	return Component && Component->IsSimulatingPhysics()
		&& (Component->GetPhysicsLinearVelocity().Size() > SettledMaxSpeed
			|| Component->GetPhysicsAngularVelocityInDegrees().Size() > SettledMaxTurnRate);
}

bool UExcursionCoverComponent::ProbeSurface(const FVector& Origin, const FVector& Direction, float Reach,
	EProbeChecks Checks, FCoverContact& OutContact, EProbeFail* OutFail) const
{
	const auto Fail = [OutFail](EProbeFail Why)
	{
		if (OutFail)
		{
			*OutFail = Why;
		}

		return false;
	};

	const ACharacter* Character = GetCharacter();

	const UWorld* World = GetWorld();

	const FVector Heading = Flat(Direction).GetSafeNormal();

	if (!Character || !World || Heading.IsNearlyZero())
	{
		return false;
	}

	// The sweep goes at the crouched hiding height: every cover, low or high,
	// is there, and nothing under it (a step, a pickup) is cover.
	const FVector Start(Origin.X, Origin.Y, GetFloorZ() + CrouchedHideHeight);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(CoverProbe), false, Character);

	TArray<FHitResult> Hits;

	World->SweepMultiByObjectType(Hits, Start, Start + Heading * Reach, FQuat::Identity, MakeCoverObjectParams(),
		FCollisionShape::MakeSphere(SweepRadius), Params);

	Hits.Sort([](const FHitResult& A, const FHitResult& B) { return A.Time < B.Time; });

	const FHitResult* Surface = nullptr;

	bool bBlocked = false;

	for (const FHitResult& Hit : Hits)
	{
		if (Hit.bStartPenetrating)
		{
			continue;
		}

		const EHitRole Role = ClassifyHit(Hit);

		if (Role == EHitRole::Ignore)
		{
			continue;
		}

		// The first surface decides: one that is not cover hides what is behind.
		if (Role == EHitRole::Cover)
		{
			Surface = &Hit;
		}
		else
		{
			bBlocked = true;
		}

		break;
	}

	if (!Surface)
	{
		return Fail(bBlocked ? EProbeFail::Blocked : EProbeFail::NoSurface);
	}

	if (IsSurfaceMoving(Surface->GetComponent()))
	{
		return Fail(EProbeFail::Moving);
	}

	if (!CoverRules::IsSurfaceUsable(Surface->ImpactNormal, MaxSurfaceNormalZ))
	{
		return Fail(EProbeFail::Steep);
	}

	const FVector Normal = Flat(Surface->ImpactNormal).GetSafeNormal();

	if (Normal.IsNearlyZero())
	{
		return Fail(EProbeFail::Steep);
	}

	const FVector Point = Surface->ImpactPoint;

	const ECoverHeight Detected = CoverRules::ClassifyHeight(
		BlocksAtHeight(Point, Normal, StandingHideHeight),
		BlocksAtHeight(Point, Normal, CrouchedHideHeight));

	const UCoverSpotComponent* Spot = UCoverSpotComponent::Find(Surface->GetActor());

	const ECoverHeight Height = CoverRules::ResolveHeight(Detected,
		Spot ? Spot->GetHeightOverride() : ECoverHeightOverride::Automatic,
		Spot && Spot->IsExcluded());

	bool bBigEnough = true;

	bool bInDoorway = false;

	if (Checks != EProbeChecks::None)
	{
		// Wide enough to each side of the contact point, at the height every
		// cover reaches.
		const FVector Tangent = CoverRules::SlideTangent(Normal);

		// The leaf of a door is narrow, and half of it is by the wall: a body's
		// width is enough there.
		const ADoor* Door = Cast<ADoor>(Surface->GetActor());

		const float Width = Checks == EProbeChecks::Switch || Door ? SwitchMinCoverWidth : MinCoverWidth;

		const FVector HalfWidth = Tangent * (Width * 0.5f);

		// Centred on the part of the surface next to the survivor, not on where
		// the sweep happened to hit: an angled push lands off to one side.
		const FVector Center = Point + Tangent * FVector::DotProduct(Flat(Origin - Point), Tangent);

		bBigEnough = BlocksAtHeight(Center + HalfWidth, Normal, CrouchedHideHeight)
			&& BlocksAtHeight(Center - HalfWidth, Normal, CrouchedHideHeight);

		// Nobody stops in a doorway: neither the surface nor the survivor can be
		// in one. A switch leaves it to the caller: the survivor stands in cover
		// next to the doorway, and the wall just past it is still wall. An open
		// leaf always hangs at the side of its doorway: there it is where the
		// survivor stands, against it, that must not be in it.
		if (Checks == EProbeChecks::Entry || Checks == EProbeChecks::Spot)
		{
			bInDoorway = Door
				? IsInAnyDoorway(Point + Normal * Character->GetCapsuleComponent()->GetScaledCapsuleRadius(), 0.0f)
				: IsInAnyDoorway(Point, DoorwayMargin) ||
					(Checks == EProbeChecks::Entry && IsInAnyDoorway(Origin, DoorwayMargin));
		}
	}

	if (!CoverRules::CanEnter(Height, true, bBigEnough, bInDoorway))
	{
		return Fail(Height == ECoverHeight::None ? EProbeFail::NoHeight
			: !bBigEnough ? EProbeFail::TooNarrow : EProbeFail::Doorway);
	}

	OutContact.Actor = Surface->GetActor();
	OutContact.Component = Surface->GetComponent();
	OutContact.Point = Point;
	OutContact.Normal = Normal;
	OutContact.Height = Height;

	return true;
}

// ---------------------------------------------------------------------------
// Camera
// ---------------------------------------------------------------------------

bool UExcursionCoverComponent::IsPlayerCharacter() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());

	return Pawn && Pawn->IsPlayerControlled();
}

USpringArmComponent* UExcursionCoverComponent::GetBoom() const
{
	const ANevergoneCharacter* Character = Cast<ANevergoneCharacter>(GetOwner());

	return Character ? Character->GetCameraBoom() : nullptr;
}

void UExcursionCoverComponent::BeginCamera(const USpringArmComponent& Boom)
{
	// What the camera was before: what the blend-out goes back to.
	BaseSocketOffset = Boom.SocketOffset;

	BaseTargetOffset = Boom.TargetOffset;

	CoverCameraWeight = 0.0f;

	StanceLift = 0.0f;

	ShoulderFraction = 1.0f;

	HeightFraction = 1.0f;

	PivotFraction = 1.0f;

	SideFraction = 1.0f;

	WallLift = 0.0f;

	bShoulderClamped = false;

	bCameraActive = true;
}

void UExcursionCoverComponent::UpdateCamera(float DeltaTime)
{
	USpringArmComponent* Boom = IsPlayerCharacter() ? GetBoom() : nullptr;

	if (!Boom)
	{
		// Not the player's any more (or no boom): hand the offset back.
		RestoreCameraNow();

		return;
	}

	if (!bCameraActive)
	{
		// Out of cover the camera is ours only while the boom has a shoulder
		// offset of its own to keep out of the walls.
		if (!bInCover && Boom->SocketOffset.IsNearlyZero())
		{
			return;
		}

		BeginCamera(*Boom);
	}

	if (bInCover)
	{
		if (!bSwitching && Contact.Height == ECoverHeight::Low)
		{
			// The usual one around: something standing on the furniture must not
			// raise the camera over the rest of it, nor a dent bring it down.
			TArray<float, TInlineAllocator<8>> Tops;

			for (const float Along : TopProbeSpots)
			{
				if (const TOptional<float> Top = FindCoverTop(Along); Top.IsSet())
				{
					Tops.Add(Top.GetValue());
				}
			}

			if (const TOptional<float> Top = CoverRules::Median(Tops); Top.IsSet())
			{
				if (!HiddenTopZ.IsSet() || FMath::Abs(Top.GetValue() - HiddenTopZ.GetValue()) > TopLogStep)
				{
					UE_LOG(LogNevergone, Verbose,
						TEXT("[ExcursionCoverComponent] %s hides the camera %.0f cm under a top %.0f cm above the floor"),
						*GetNameSafe(GetOwner()), LowCameraBelowTop, Top.GetValue() - GetFloorZ());
				}

				HiddenTopZ = Top;
			}
		}

		const FVector Wanted = GetWantedCoverShift(*Boom);

		CoverShift = CoverCameraWeight > 0.0f
			? FMath::VInterpTo(CoverShift, Wanted, DeltaTime, CameraBlendSpeed) : Wanted;
	}

	CoverCameraWeight = FMath::FInterpTo(CoverCameraWeight, bInCover ? 1.0f : 0.0f, DeltaTime, CameraBlendSpeed);

	// The arm hangs from a point that may be to one side of the body and turns
	// with it. In cover the camera is centred on the body itself, whose axis is
	// also the one place sure to be out of the walls.
	FVector ToBodyAxis = GetOwner()->GetActorLocation() - Boom->GetComponentLocation();

	ToBodyAxis.Z = 0.0;

	const FRotator View = Boom->GetTargetRotation();

	const FVector BaseShoulder = View.RotateVector(BaseSocketOffset + FVector(0.0, ExtraShoulder, 0.0));

	if (!bInCover
		&& CoverCameraWeight * (ToBodyAxis.Size() + FVector::Dist(CoverShift, BaseShoulder)) <= CameraSnapTolerance)
	{
		CoverCameraWeight = 0.0f;
	}

	StanceLift = FMath::FInterpTo(StanceLift, 0.0f, DeltaTime, CameraBlendSpeed);

	Boom->TargetOffset = BaseTargetOffset + ToBodyAxis * CoverCameraWeight + FVector(0.0, 0.0, StanceLift);

	// The camera's own height and side are two things: a wall beside the body
	// takes the side, never the height. The pivot itself goes up, inside the
	// body, and only the side is left to keep out of the walls.
	const float OwnWeight = 1.0f - CoverCameraWeight;

	const FVector OwnSide = Flat(BaseShoulder);

	float OwnFree = 1.0f;

	if (OwnWeight > 0.0f)
	{
		FVector Pivot = Boom->GetComponentLocation() + Boom->TargetOffset;

		// The arm may hang beside the body.
		const FVector Aside = ToBodyAxis * -OwnWeight;

		const FVector Axis = Pivot - Aside;

		HeightFraction = CoverRules::NextShoulderFraction(HeightFraction,
			BaseShoulder.Z > 0.0 ? SweepCamera(*Boom, Axis, Axis + FVector(0.0, 0.0, BaseShoulder.Z), Boom->ProbeSize) : 1.0f,
			DeltaTime, ShoulderRecoverSpeed);

		Pivot.Z += BaseShoulder.Z * HeightFraction;

		// Up at once, or the wall would push the camera in first; down slowly.
		const float Lift = FindLowWallLift(*Boom, Pivot, OwnSide);

		WallLift = Lift > WallLift ? Lift : FMath::FInterpTo(WallLift, Lift, DeltaTime, CameraBlendSpeed);

		Pivot.Z += WallLift;

		// A wall on that side would have it inside: then it comes in towards the
		// body, as far as it takes.
		PivotFraction = CoverRules::NextShoulderFraction(PivotFraction,
			SweepCamera(*Boom, Pivot - Aside, Pivot, Boom->ProbeSize + ClearanceMargin), DeltaTime, ShoulderRecoverSpeed);

		Pivot -= Aside * (1.0f - PivotFraction);

		Boom->TargetOffset -= Aside * (1.0f - PivotFraction);

		// The room it likes to have is given up little by little: how much of it
		// fits changes from one spot to the next. The wall itself is not waited for.
		SideFraction = FMath::FInterpConstantTo(SideFraction, FindFreeSideFraction(*Boom, Pivot, OwnSide), DeltaTime, ShoulderRecoverSpeed);

		SideFraction = FMath::Min(SideFraction, SweepCamera(*Boom, Pivot, Pivot + OwnSide, Boom->ProbeSize));

		OwnFree = SideFraction;

		Boom->TargetOffset.Z += (BaseShoulder.Z * HeightFraction + WallLift) * OwnWeight;
	}

	// The arm length stays what it is: only the shoulder moves.
	FVector Shoulder = FMath::Lerp(OwnSide, CoverShift, CoverCameraWeight);

	// Down is inside the body: the pivot goes there itself. Swept next to the
	// furniture it would catch on whatever sticks out of it, at a different
	// height at every spot.
	if (CoverCameraWeight > 0.0f && Shoulder.Z < 0.0)
	{
		const double Room = FMath::Max(Boom->GetComponentLocation().Z + Boom->TargetOffset.Z - GetFloorZ() - Boom->ProbeSize, 0.0);

		Boom->TargetOffset.Z += FMath::Max(Shoulder.Z, -Room);

		Shoulder.Z = 0.0;
	}

	// While blending in, the shoulder from before may still point into the wall:
	// it goes along it instead, or it would catch on the wall halfway.
	if (bInCover)
	{
		Shoulder -= Contact.Normal * FMath::Min(FVector::DotProduct(Shoulder, Contact.Normal), 0.0);
	}

	// Leaving the cover beside the wall must not take the shoulder at once: what
	// is free of each blends with the rest.
	float Free = OwnFree;

	if (CoverCameraWeight > 0.0f)
	{
		Free = FMath::Lerp(Free, FindFreeShoulderFraction(*Boom, Shoulder), CoverCameraWeight);
	}

	// What the walls leave of the shoulder: less is taken at once, more slowly.
	ShoulderFraction = CoverRules::NextShoulderFraction(ShoulderFraction, Free, DeltaTime, ShoulderRecoverSpeed);

	Boom->SocketOffset = View.UnrotateVector(Shoulder * ShoulderFraction);

	const bool bClamped = ShoulderFraction < 1.0f - UE_KINDA_SMALL_NUMBER;

	if (bClamped != bShoulderClamped)
	{
		bShoulderClamped = bClamped;

		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExcursionCoverComponent] %s camera shoulder %s: %.0f%% of the offset"),
			*GetNameSafe(GetOwner()), bClamped ? TEXT("cut short by a wall") : TEXT("free again"),
			ShoulderFraction * 100.0f);
	}

	// Nothing of its own left to keep: the boom goes back as it was.
	if (!bInCover && BaseSocketOffset.IsNearlyZero() && CoverCameraWeight <= 0.0f && StanceLift == 0.0f
		&& !bClamped)
	{
		RestoreCameraNow();
	}
}

void UExcursionCoverComponent::NotifyHalfHeightChanged(float ScaledChange)
{
	USpringArmComponent* Boom = GetBoom();

	if (!Boom || !bCameraActive || (!bInCover && CoverCameraWeight <= 0.0f))
	{
		return;
	}

	// The body's centre has just moved by this much: the camera stays where it
	// was, this very frame, and gets there on the next ones.
	StanceLift -= ScaledChange;

	Boom->TargetOffset.Z -= ScaledChange;
}

void UExcursionCoverComponent::UpdateLook(float DeltaTime, bool bHadInput)
{
	if (!bHadInput)
	{
		HeldStickYaw.Reset();

		bStickExitBlocked = false;
	}

	const ACharacter* Character = GetCharacter();

	AController* Controller = Character ? Character->GetController() : nullptr;

	if (!Controller || !IsLookLocked())
	{
		return;
	}

	const FRotator View = Controller->GetControlRotation();

	const FRotator AtCover(HiddenLookPitch, (-Contact.Normal).Rotation().Yaw, 0.0);

	// The stick is read by the view: turning it under a held stick would send the
	// survivor another way, even out of the cover it has just run into.
	const double Turn = FMath::Abs(FMath::FindDeltaAngleDegrees(View.Yaw, AtCover.Yaw));

	if (bHadInput && !HeldStickYaw.IsSet() && Turn > LookReachedAngle)
	{
		HeldStickYaw = static_cast<float>(View.Yaw);

		HeldStick = LastStick;

		// A small turn does not make away of into.
		bStickExitBlocked = bStickExitBlocked || Turn > ExitBlockTurn;
	}

	const FRotator Step = CoverRules::LookStep(View, AtCover, DeltaTime, LookTurnSpeed, LookTurnMaxRate);

	if (!Step.IsNearlyZero())
	{
		Controller->SetControlRotation(View + Step);
	}
}

FVector UExcursionCoverComponent::GetWantedCoverShift(const USpringArmComponent& Boom) const
{
	// How far along the cover the camera goes, positive to the survivor's
	// right, and how high.
	float Along = 0.0f;

	float Up = CoverSocketOffset.Z;

	switch (GetPeekType())
	{
	case ECoverPeekType::Edge:
		// From wherever the survivor stopped, to where it sees past the edge.
		Along = Peek.Side * (FMath::Max(Peek.Side > 0.0f ? RightEdge : LeftEdge, 0.0f) + PeekCameraOut);
		break;

	case ECoverPeekType::Slit:
		// Behind the slit.
		Along = SlitOffset.Get(0.0f);
		break;

	case ECoverPeekType::Over:
		Up = PeekOverCameraHeight;
		break;

	default:
		Along = bSwitching ? 0.0f : CameraSide * CoverSocketOffset.Y;
		break;
	}

	// Hiding behind low cover, the camera hides too: under the top, where the arm
	// puts it with the view at the cover (or the player's own, through a slit). A
	// top that was never measured is taken for the lowest there is.
	if (Contact.Height == ECoverHeight::Low && GetPeekType() != ECoverPeekType::Over)
	{
		const float Pitch = IsLookLocked() ? HiddenLookPitch
			: static_cast<float>(FRotator::NormalizeAxis(Boom.GetTargetRotation().Pitch));

		const float CameraZ = static_cast<float>(Boom.GetComponentLocation().Z + BaseTargetOffset.Z)
			- Boom.TargetArmLength * FMath::Sin(FMath::DegreesToRadians(Pitch));

		Up = CoverRules::HiddenCameraUp(Up, CameraZ, HiddenTopZ.Get(GetFloorZ() + CrouchedHideHeight), LowCameraBelowTop,
			GetFloorZ() + LowCameraMinHeight);
	}

	const FRotationMatrix View(Boom.GetTargetRotation());

	return CoverRules::CameraShift(Contact.Normal, View.GetUnitAxis(EAxis::Y), Along, Up)
		+ View.GetUnitAxis(EAxis::X) * CoverSocketOffset.X;
}

float UExcursionCoverComponent::SweepCamera(const USpringArmComponent& Boom, const FVector& From, const FVector& To, float Radius) const
{
	FHitResult Hit;

	const bool bHit = GetWorld()->SweepSingleByChannel(Hit, From, To, FQuat::Identity, Boom.ProbeChannel,
		FCollisionShape::MakeSphere(Radius), FCollisionQueryParams(SCENE_QUERY_STAT(CameraProbe), false, GetOwner()));

	// Already inside something at the start: nothing to learn from it.
	return bHit && !Hit.bStartPenetrating ? static_cast<float>(Hit.Time) : 1.0f;
}

float UExcursionCoverComponent::FindFreeSideFraction(const USpringArmComponent& Boom, const FVector& Pivot, const FVector& Side) const
{
	const UWorld* World = GetWorld();

	if (!World || Side.IsNearlyZero())
	{
		return 1.0f;
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(CameraSideProbe), false, GetOwner());

	const FQuat Turn = Side.ToOrientationQuat();

	const float Least = FMath::Min(Boom.ProbeSize, ShoulderClearanceRadius);

	const float MinStep = (ShoulderClearanceRadius - Least) / ClearanceSteps;

	float Radius = ShoulderClearanceRadius;

	for (int32 Step = 0; Step <= ClearanceSteps; ++Step)
	{
		FHitResult Hit;

		if (!World->SweepSingleByChannel(Hit, Pivot, Pivot + Side, Turn, Boom.ProbeChannel,
			FCollisionShape::MakeBox(FVector(Radius, Radius, Least)), Params))
		{
			return 1.0f;
		}

		if (!Hit.bStartPenetrating)
		{
			return static_cast<float>(Hit.Time);
		}

		if (Radius <= Least)
		{
			break;
		}

		Radius = CoverRules::FitClearance(Radius, Hit.PenetrationDepth + ClearanceMargin, MinStep, Least);
	}

	return 0.0f;
}

float UExcursionCoverComponent::FindLowWallLift(const USpringArmComponent& Boom, const FVector& Pivot, const FVector& Side) const
{
	const UWorld* World = GetWorld();

	if (!World || LowWallLift <= 0.0f)
	{
		return 0.0f;
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(CameraLiftProbe), false, GetOwner());

	const FVector Arm = Boom.GetTargetRotation().Vector() * -Boom.TargetArmLength;

	const float WholeSide = FindFreeSideFraction(Boom, Pivot + FVector(0.0, 0.0, LowWallLift), Side);

	// As free from this high as from the highest there is, and the arm too.
	const auto Passes = [&](float Lift)
	{
		const FVector From = Pivot + FVector(0.0, 0.0, Lift);

		return !World->SweepTestByChannel(From, From + Side * WholeSide + Arm, FQuat::Identity, Boom.ProbeChannel,
				FCollisionShape::MakeSphere(Boom.ProbeSize + ClearanceMargin), Params)
			&& FindFreeSideFraction(Boom, From, Side) >= WholeSide - 0.01f;
	};

	if (Passes(0.0f) || !Passes(LowWallLift))
	{
		return 0.0f;
	}

	float Low = 0.0f;

	float High = LowWallLift;

	for (int32 Step = 0; Step < LiftSteps; ++Step)
	{
		const float Middle = (Low + High) * 0.5f;

		(Passes(Middle) ? High : Low) = Middle;
	}

	return High;
}

float UExcursionCoverComponent::FindFreeShoulderFraction(const USpringArmComponent& Boom, const FVector& Shoulder) const
{
	const UWorld* World = GetWorld();

	if (!World || Shoulder.IsNearlyZero())
	{
		return 1.0f;
	}

	// The same origin the spring arm sweeps from.
	const FVector Origin = Boom.GetComponentLocation() + Boom.TargetOffset;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(CoverShoulderProbe), false, GetOwner());

	const float Least = FMath::Min(Boom.ProbeSize, ShoulderClearanceRadius);

	const float MinStep = (ShoulderClearanceRadius - Least) / ClearanceSteps;

	float Radius = ShoulderClearanceRadius;

	for (int32 Step = 0; Step <= ClearanceSteps; ++Step)
	{
		FHitResult Hit;

		if (!World->SweepSingleByChannel(Hit, Origin, Origin + Shoulder, FQuat::Identity, Boom.ProbeChannel,
			FCollisionShape::MakeSphere(Radius), Params))
		{
			return 1.0f;
		}

		if (!Hit.bStartPenetrating)
		{
			return static_cast<float>(Hit.Time);
		}

		if (Radius <= Least)
		{
			break;
		}

		Radius = CoverRules::FitClearance(Radius, Hit.PenetrationDepth + ClearanceMargin, MinStep, Least);
	}

	return 0.0f;
}

void UExcursionCoverComponent::RestoreCameraNow()
{
	if (!bCameraActive)
	{
		return;
	}

	bCameraActive = false;

	if (USpringArmComponent* Boom = GetBoom())
	{
		Boom->SocketOffset = BaseSocketOffset;

		Boom->TargetOffset = BaseTargetOffset;
	}
}

void UExcursionCoverComponent::BlockCameraWith(UPrimitiveComponent* Component)
{
	// Only for the player: the follower in cover never moves the camera.
	if (!Component || !IsPlayerCharacter())
	{
		return;
	}

	const ECollisionResponse Previous = Component->GetCollisionResponseToChannel(ECC_Camera);

	if (Previous == ECR_Block)
	{
		return;
	}

	FCameraBlock& Block = CameraBlocks.AddDefaulted_GetRef();

	Block.Component = Component;

	Block.Previous = Previous;

	// Changing one response turns the profile into Custom: keep its name, and
	// what a profile also sets, to tell on release whether it is still safe to
	// go back by name.
	Block.PreviousProfile = Component->GetCollisionProfileName();

	Block.PreviousCollisionEnabled = Component->GetCollisionEnabled();

	Block.PreviousObjectType = Component->GetCollisionObjectType();

	Component->SetCollisionResponseToChannel(ECC_Camera, ECR_Block);
}

void UExcursionCoverComponent::ReleaseCameraBlocks()
{
	for (const FCameraBlock& Block : CameraBlocks)
	{
		if (UPrimitiveComponent* Component = Block.Component.Get())
		{
			// A named profile had exactly its own responses (one changed by hand
			// would have been Custom already), so going back by name restores them
			// and the name. Custom has no name to go back to. Anything else that
			// changed the component meanwhile (collision switched off, another
			// profile) is not undone: only the camera response goes back.
			const bool bPreviousNamed = Block.PreviousProfile != NAME_None
				&& Block.PreviousProfile != UCollisionProfile::CustomCollisionProfileName;

			if (CoverRules::ShouldRestoreByProfile(bPreviousNamed,
				Component->GetCollisionProfileName() == UCollisionProfile::CustomCollisionProfileName,
				Component->GetCollisionEnabled() == Block.PreviousCollisionEnabled,
				Component->GetCollisionObjectType() == Block.PreviousObjectType))
			{
				Component->SetCollisionProfileName(Block.PreviousProfile);
			}
			else
			{
				Component->SetCollisionResponseToChannel(ECC_Camera, Block.Previous);
			}
		}
	}

	CameraBlocks.Reset();
}
