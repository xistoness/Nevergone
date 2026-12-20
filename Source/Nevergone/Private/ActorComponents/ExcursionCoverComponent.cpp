// Copyright Xyzto Works

#include "ActorComponents/ExcursionCoverComponent.h"

#include "Nevergone.h"
#include "NevergoneCharacter.h"
#include "Actors/Door.h"
#include "ActorComponents/CoverSpotComponent.h"
#include "ActorComponents/ExplorationModeComponent.h"
#include "Characters/CharacterBase.h"

#include "Components/CapsuleComponent.h"
#include "Engine/CollisionProfile.h"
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

	// The first tick finds out whether the camera has a shoulder offset to keep
	// out of the walls, and turns the tick off when there is nothing to do.
	SetComponentTickEnabled(true);
}

void UExcursionCoverComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ExitCover(ECoverExitReason::Forced);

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
	const FRotator YawRotation(0.0, Controller->GetControlRotation().Yaw, 0.0);

	const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);

	const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

	return ForwardDirection * Forward + RightDirection * Right;
}

bool UExcursionCoverComponent::HandleMoveInput(float Right, float Forward)
{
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

	if (CoverRules::ShouldExitByStick(Move, Contact.Normal, ExitStickThreshold))
	{
		// The survivor walks away on this same frame: the input is not taken.
		ExitCover(ECoverExitReason::Stick);

		return false;
	}

	if (bSwitching)
	{
		return true;
	}

	const float Axis = CoverRules::SlideAxis(Move, Contact.Normal);

	if (FMath::Abs(Axis) < SlideDeadZone)
	{
		ResetPush();

		return true;
	}

	const FVector Direction = CoverRules::SlideTangent(Contact.Normal) * (Axis > 0.0f ? 1.0 : -1.0);

	const bool bCanSlide = CanSlideToward(Direction);

	const float DeltaTime = GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.0f;

	// Stopped at the edge and still pushing on: that is what switches.
	PushElapsed = CoverRules::AccumulatePush(PushElapsed, !bCanSlide, DeltaTime);

	if (bCanSlide)
	{
		// Through the movement component, so the walls stop the body and the
		// speed is the one of the stance: crouch speed behind low cover,
		// walking speed behind high.
		Character->AddMovementInput(Direction, FMath::Abs(Axis));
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

	if (!ProbeSurface(Character->GetActorLocation(), Move, Reach, EProbeChecks::Entry, Found)
		|| !CoverRules::IsPushingIntoSurface(Move, Found.Normal, MinPushDot)
		|| CoverRules::SpeedIntoSurface(Character->GetVelocity(), Found.Normal) > EntryMaxSpeed)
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
		EnterCover(Found);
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

	// The mode ended under our feet (battle, death).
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

	// Back to the cover: it faces away from the surface.
	const double TargetYaw = Contact.Normal.Rotation().Yaw;

	const double NewYaw = FMath::FixedTurn(Character->GetActorRotation().Yaw, TargetYaw, FacingTurnRate * DeltaTime);

	Character->SetActorRotation(FRotator(0.0, NewYaw, 0.0));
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

	FCoverContact Found;

	if (!ProbeSurface(Character->GetActorLocation(), TowardDirection, Reach, EProbeChecks::Entry, Found))
	{
		return false;
	}

	EnterCover(Found);

	return true;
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

	Contact = NewContact;

	AnchorSurface();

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
}

void UExcursionCoverComponent::ExitCover(ECoverExitReason Reason)
{
	if (!bInCover)
	{
		return;
	}

	const ECoverHeight Left = Contact.Height;

	bInCover = false;

	bSwitching = false;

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
	if (!Surface->IsQueryCollisionEnabled() || Surface->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block)
	{
		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExcursionCoverComponent] %s: %s on %s is no longer solid"),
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
// Slide and switch
// ---------------------------------------------------------------------------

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
	int32 Failed[7] = {};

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
			TEXT("[ExcursionCoverComponent] %s found no cover to switch to from %s: %d probes hit, %d on the same piece too near, %d in a doorway, %d left; refused: %d nothing, %d not cover, %d steep, %d no height, %d too narrow, %d doorway; at %s, normal %s, going %s"),
			*GetNameSafe(GetOwner()), *GetNameSafe(Contact.Actor.Get()), Found, TooNear, InDoorway, Candidates.Num(),
			Failed[static_cast<int32>(EProbeFail::NoSurface)], Failed[static_cast<int32>(EProbeFail::Blocked)],
			Failed[static_cast<int32>(EProbeFail::Steep)], Failed[static_cast<int32>(EProbeFail::NoHeight)],
			Failed[static_cast<int32>(EProbeFail::TooNarrow)], Failed[static_cast<int32>(EProbeFail::Doorway)],
			*Location.ToCompactString(), *Contact.Normal.ToCompactString(), *Direction.ToCompactString());

		return;
	}

	bSwitching = true;

	SwitchTarget = Candidates[Picked];

	SwitchStandPoint = Points[Picked];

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

	if (!SwitchTarget.Component.IsValid() || SwitchElapsed >= SwitchTimeoutSeconds)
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

	// A door is cover for slice 2. Until then it is a surface that is not.
	if (Actor->IsA<ADoor>())
	{
		return EHitRole::Blocked;
	}

	const UCoverSpotComponent* Spot = UCoverSpotComponent::Find(Actor);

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

bool UExcursionCoverComponent::LineHitsCover(const FVector& Start, const FVector& End) const
{
	const UWorld* World = GetWorld();

	if (!World)
	{
		return false;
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
			return Role == EHitRole::Cover;
		}
	}

	return false;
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

		const FVector HalfWidth = Tangent * ((Checks == EProbeChecks::Switch ? SwitchMinCoverWidth : MinCoverWidth) * 0.5f);

		// Centred on the part of the surface next to the survivor, not on where
		// the sweep happened to hit: an angled push lands off to one side.
		const FVector Center = Point + Tangent * FVector::DotProduct(Flat(Origin - Point), Tangent);

		bBigEnough = BlocksAtHeight(Center + HalfWidth, Normal, CrouchedHideHeight)
			&& BlocksAtHeight(Center - HalfWidth, Normal, CrouchedHideHeight);

		// Nobody stops in a doorway: neither the surface nor the survivor can be
		// in one. A switch leaves it to the caller: the survivor stands in cover
		// next to the doorway, and the wall just past it is still wall.
		if (Checks == EProbeChecks::Entry)
		{
			bInDoorway = IsInAnyDoorway(Point, DoorwayMargin) || IsInAnyDoorway(Character->GetActorLocation(), DoorwayMargin);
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

	ShoulderOffset = Boom.SocketOffset;

	ShoulderFraction = 1.0f;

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

	// The arm length stays what it is: only the shoulder moves.
	const FVector TargetOffset = bInCover ? CoverSocketOffset : BaseSocketOffset;

	ShoulderOffset = FMath::VInterpTo(ShoulderOffset, TargetOffset, DeltaTime, CameraBlendSpeed);

	// What the walls leave of the shoulder: less is taken at once, more slowly.
	ShoulderFraction = CoverRules::NextShoulderFraction(ShoulderFraction, FindFreeShoulderFraction(*Boom), DeltaTime,
		ShoulderRecoverSpeed);

	Boom->SocketOffset = ShoulderOffset * ShoulderFraction;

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
	if (!bInCover && BaseSocketOffset.IsNearlyZero() && ShoulderOffset.Equals(BaseSocketOffset, CameraSnapTolerance)
		&& !bClamped)
	{
		RestoreCameraNow();
	}
}

float UExcursionCoverComponent::FindFreeShoulderFraction(const USpringArmComponent& Boom) const
{
	const UWorld* World = GetWorld();

	if (!World)
	{
		return 1.0f;
	}

	// The same origin the spring arm sweeps from, and the shoulder the way the
	// arm will apply it: in the space of the camera's rotation.
	const FVector Origin = Boom.GetComponentLocation() + Boom.TargetOffset;

	const FVector Shoulder = FRotationMatrix(Boom.GetTargetRotation()).TransformVector(ShoulderOffset);

	if (Shoulder.IsNearlyZero())
	{
		return 1.0f;
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(CoverShoulderProbe), false, GetOwner());

	FHitResult Hit;

	if (!World->SweepSingleByChannel(Hit, Origin, Origin + Shoulder, FQuat::Identity, Boom.ProbeChannel,
		FCollisionShape::MakeSphere(ShoulderClearanceRadius), Params))
	{
		return 1.0f;
	}

	return Hit.bStartPenetrating ? 0.0f : static_cast<float>(Hit.Time);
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
