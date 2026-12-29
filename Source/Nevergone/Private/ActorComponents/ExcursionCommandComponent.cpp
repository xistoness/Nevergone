// Copyright Xyzto Works

#include "ActorComponents/ExcursionCommandComponent.h"

#include "Nevergone.h"
#include "ActorComponents/ExcursionCoverComponent.h"
#include "ActorComponents/ExcursionThrowComponent.h"
#include "ActorComponents/ExplorationModeComponent.h"
#include "Characters/ExcursionSurvivorNPC.h"
#include "EngineTools/CollisionChannels.h"
#include "EngineTools/NavReach.h"
#include "Interfaces/FollowerOperable.h"

#include "CollisionQueryParams.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/Controller.h"

namespace ExcursionCommandConstants
{
	// Trigger volumes the aim looks through before giving up.
	static constexpr int32 MaxVolumesLookedThrough = 8;

	// An interactable this close behind the visible surface is that surface.
	static constexpr float SameSurfaceTolerance = 1.0f;

	// A surface facing down more than this is a ceiling: the navmesh near it
	// is the floor above, which the player does not see.
	static constexpr double CeilingNormalZ = -0.1;

	// How far off the follower's floor a surface is a cover pointed at.
	static constexpr double LowestCoverAim = 20.0;
	static constexpr double HighestCoverAim = 250.0;

	// A surface more upright than this is a face, not a top.
	static constexpr double FaceNormalZ = 0.3;

	// How far in front of the surface the look for the cover starts.
	static constexpr float CoverProbeBack = 100.0f;
}

UExcursionCommandComponent::UExcursionCommandComponent()
{
	// Ticks only while aiming.
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UExcursionCommandComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	CancelAim();

	Super::EndPlay(EndPlayReason);
}

// ---------------------------------------------------------------------------
// Aim
// ---------------------------------------------------------------------------

void UExcursionCommandComponent::BeginAim()
{
	if (bAiming)
	{
		return;
	}

	AimedFollower = FindFollower();

	if (!AimedFollower.IsValid())
	{
		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExcursionCommandComponent] %s has no follower to order"),
			*GetNameSafe(GetOwner()));

		return;
	}

	EnsureMarkerComponent();

	bAiming = true;

	if (UExcursionThrowComponent* Throw = GetThrowComponent())
	{
		Throw->SetAimRotation(true);
	}

	SetComponentTickEnabled(true);

	UpdateMarker();

	UE_LOG(LogNevergone, Verbose,
		TEXT("[ExcursionCommandComponent] %s started aiming an order for %s"),
		*GetNameSafe(GetOwner()), *GetNameSafe(AimedFollower.Get()));
}

void UExcursionCommandComponent::ReleaseAim()
{
	if (!bAiming)
	{
		return;
	}

	AExcursionSurvivorNPC* Follower = AimedFollower.Get();

	StopAiming();

	// Caught while the player was aiming.
	if (!Follower || !Follower->IsRecruited())
	{
		return;
	}

	const FAimTarget Target = FindTarget(*Follower);

	if (Target.Kind == EFollowerCommandTarget::None)
	{
		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExcursionCommandComponent] %s released the aim on nothing to order %s to"),
			*GetNameSafe(GetOwner()), *GetNameSafe(Follower));

		return;
	}

	if (Target.Kind == EFollowerCommandTarget::Follower)
	{
		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExcursionCommandComponent] %s calls %s back"),
			*GetNameSafe(GetOwner()), *GetNameSafe(Follower));

		Follower->FollowAgain();

		return;
	}

	const ACharacter* Character = GetCharacter();

	const UExplorationModeComponent* Mode =
		Character ? Character->FindComponentByClass<UExplorationModeComponent>() : nullptr;

	FFollowerOrder Order;
	Order.bOperate = Target.Kind == EFollowerCommandTarget::Operable;
	Order.OperableActor = Target.OperableActor;
	Order.Location = Target.Location;
	Order.CoverDirection = Target.CoverDirection;
	Order.bCrouched = Character && Character->bIsCrouched;
	Order.bSprinting = Mode && Mode->IsSprinting();

	// What to do there is settled now, not on arrival.
	if (const IFollowerOperable* Operable = Cast<IFollowerOperable>(Target.OperableActor.Get()))
	{
		Order.Action = Operable->PlanFollowerAction(Follower);
	}

	Follower->GiveOrder(Order);
}

void UExcursionCommandComponent::CancelAim()
{
	if (!bAiming)
	{
		return;
	}

	StopAiming();

	UE_LOG(LogNevergone, Verbose,
		TEXT("[ExcursionCommandComponent] %s stopped aiming without an order"),
		*GetNameSafe(GetOwner()));
}

void UExcursionCommandComponent::StopAiming()
{
	bAiming = false;

	AimedFollower.Reset();

	SetComponentTickEnabled(false);

	if (UExcursionThrowComponent* Throw = GetThrowComponent())
	{
		Throw->SetAimRotation(false);
	}

	if (Marker)
	{
		Marker->SetVisibility(false);
	}
}

void UExcursionCommandComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bAiming)
	{
		return;
	}

	// Caught while the player was aiming: there is nobody left to order.
	if (!AimedFollower.IsValid() || !AimedFollower->IsRecruited())
	{
		CancelAim();

		return;
	}

	UpdateMarker();
}

// ---------------------------------------------------------------------------
// Target
// ---------------------------------------------------------------------------

UExcursionCommandComponent::FAimTarget UExcursionCommandComponent::FindTarget(const AExcursionSurvivorNPC& Follower) const
{
	FAimTarget Target;

	const ACharacter* Character = GetCharacter();

	const AController* Controller = Character ? Character->GetController() : nullptr;

	if (!Controller)
	{
		return Target;
	}

	FVector CameraLocation;
	FRotator CameraRotation;
	Controller->GetPlayerViewPoint(CameraLocation, CameraRotation);

	const FVector Direction = CameraRotation.Vector();

	// From the survivor's depth on: what stands between the camera and the
	// survivor's back is not what the player points at.
	const double SurvivorDepth = FMath::Max(0.0, FVector::DotProduct(Character->GetActorLocation() - CameraLocation, Direction));

	const FVector Start = CameraLocation + Direction * SurvivorDepth;
	const FVector End = Start + Direction * MaxCommandDistance;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(FollowerCommandSurface), false, Character);

	FHitResult SurfaceHit;

	const bool bSurface = GetWorld()->LineTraceSingleByChannel(SurfaceHit, Start, End, ECC_Visibility, Params);

	// Nothing behind the visible surface can be pointed at.
	const FVector InteractableEnd = bSurface
		? SurfaceHit.ImpactPoint + Direction * ExcursionCommandConstants::SameSurfaceTolerance
		: End;

	const FHitResult InteractableHit = TraceInteractable(Start, InteractableEnd, Follower);

	AActor* InteractableActor = InteractableHit.GetActor();

	const IFollowerOperable* Operable = Cast<IFollowerOperable>(InteractableActor);

	FollowerOrderRules::FAimHits Hits;

	Hits.bFollower = InteractableActor == &Follower;
	Hits.bOperable = Operable && Operable->CanFollowerOperate(&Follower);

	if (Hits.bOperable)
	{
		FVector UsePoint;

		Hits.bOperableReachable = Operable->GetFollowerUsePoint(&Follower, UsePoint);
	}
	else if (!Hits.bFollower && bSurface && SurfaceHit.ImpactNormal.Z > ExcursionCommandConstants::CeilingNormalZ)
	{
		Hits.bPointReachable =
			NevergoneNav::ProjectToNavMesh(&Follower, SurfaceHit.ImpactPoint, PointSearchExtent, Target.Location) &&
			NevergoneNav::GetPathLength(&Follower, Target.Location).IsSet();
	}

	if (!Hits.bFollower && !Hits.bOperable && bSurface)
	{
		FCoverSpot Spot;

		Hits.bCoverReachable = FindCoverSpot(Follower, SurfaceHit, Direction, Spot);

		if (Hits.bCoverReachable)
		{
			Target.Location = Spot.Stand;
			Target.CoverDirection = Spot.Toward;
		}
	}

	Target.Kind = FollowerOrderRules::PickTarget(Hits);

	switch (Target.Kind)
	{
	case EFollowerCommandTarget::Follower:
		Target.MarkerLocation = Follower.GetNavAgentLocation();
		break;

	case EFollowerCommandTarget::Operable:
		Target.OperableActor = InteractableActor;
		Target.MarkerLocation = InteractableHit.ImpactPoint;
		Target.MarkerNormal = InteractableHit.ImpactNormal;
		break;

	case EFollowerCommandTarget::Cover:
	case EFollowerCommandTarget::Point:
		Target.MarkerLocation = Target.Location;
		break;

	case EFollowerCommandTarget::None:
	default:
		break;
	}

	return Target;
}

bool UExcursionCommandComponent::FindCoverSpot(const AExcursionSurvivorNPC& Follower, const FHitResult& Surface,
	const FVector& Aim, FCoverSpot& OutSpot) const
{
	const UExcursionCoverComponent* Cover = Follower.GetCoverComponent();

	const double Height = Surface.ImpactPoint.Z - Follower.GetNavAgentLocation().Z;

	// The floor is a point to go to, not a cover, and the probes only know the
	// floor the follower is on.
	if (!Cover || Height < ExcursionCommandConstants::LowestCoverAim || Height > ExcursionCommandConstants::HighestCoverAim)
	{
		return false;
	}

	// The face pointed at, or the near one of what it is the top of.
	const bool bFace = FMath::Abs(Surface.ImpactNormal.Z) < ExcursionCommandConstants::FaceNormalZ;

	const FVector Toward = (bFace ? -Surface.ImpactNormal : Aim).GetSafeNormal2D();

	FVector OnNav;

	return Cover->FindSpotToward(Surface.ImpactPoint - Toward * ExcursionCommandConstants::CoverProbeBack, Toward,
			ExcursionCommandConstants::CoverProbeBack * 1.5f, OutSpot) &&
		!Follower.IsPlaceTaken(OutSpot.Stand) &&
		NevergoneNav::ProjectToNavMesh(&Follower, OutSpot.Stand, PointSearchExtent, OnNav) &&
		NevergoneNav::GetPathLength(&Follower, OnNav).IsSet();
}

FHitResult UExcursionCommandComponent::TraceInteractable(const FVector& Start, const FVector& End,
	const AExcursionSurvivorNPC& Follower) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(FollowerCommandInteractable), false, GetOwner());

	for (int32 Attempt = 0; Attempt < ExcursionCommandConstants::MaxVolumesLookedThrough; ++Attempt)
	{
		FHitResult Hit;

		if (!GetWorld()->LineTraceSingleByChannel(Hit, Start, End, NevergoneCollision::Interactable, Params))
		{
			break;
		}

		const UPrimitiveComponent* Component = Hit.GetComponent();

		// Bodies never block sight, the follower's included.
		const bool bSeen = Hit.GetActor() == &Follower ||
			(Component && Component->GetCollisionResponseToChannel(ECC_Visibility) == ECR_Block);

		if (bSeen || !Component)
		{
			return Hit;
		}

		Params.AddIgnoredComponent(Component);
	}

	return FHitResult();
}

// ---------------------------------------------------------------------------
// Marker
// ---------------------------------------------------------------------------

void UExcursionCommandComponent::UpdateMarker()
{
	if (!Marker || !AimedFollower.IsValid())
	{
		return;
	}

	const FAimTarget Target = FindTarget(*AimedFollower);

	const bool bHasTarget = Target.Kind != EFollowerCommandTarget::None;

	if (bHasTarget)
	{
		Marker->SetWorldLocationAndRotation(Target.MarkerLocation,
			FRotationMatrix::MakeFromZ(Target.MarkerNormal).Rotator());
	}

	Marker->SetVisibility(bHasTarget);
}

void UExcursionCommandComponent::EnsureMarkerComponent()
{
	AActor* Owner = GetOwner();

	if (Marker || !Owner)
	{
		return;
	}

	UStaticMesh* Mesh = MarkerMesh;

	if (const UExcursionThrowComponent* Throw = GetThrowComponent(); Throw && !Mesh)
	{
		Mesh = Throw->GetLandingMarkerMesh();
	}

	if (!Mesh)
	{
		UE_LOG(LogNevergone, Warning,
			TEXT("[ExcursionCommandComponent] %s: no MarkerMesh, nor a landing marker on the throw; the order target will not be drawn"),
			*GetNameSafe(Owner));

		return;
	}

	Marker = NewObject<UStaticMeshComponent>(Owner, TEXT("CommandMarker"));
	// Before the mesh: given one, it goes into the navmesh at once.
	Marker->SetCanEverAffectNavigation(false);
	Marker->SetStaticMesh(Mesh);
	Marker->SetMobility(EComponentMobility::Movable);
	Marker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Marker->SetCastShadow(false);
	Marker->SetUsingAbsoluteLocation(true);
	Marker->SetUsingAbsoluteRotation(true);
	Marker->SetupAttachment(Owner->GetRootComponent());
	Marker->RegisterComponent();
}

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

AExcursionSurvivorNPC* UExcursionCommandComponent::FindFollower() const
{
	const AActor* Owner = GetOwner();

	AExcursionSurvivorNPC* Nearest = nullptr;

	double NearestDistance = TNumericLimits<double>::Max();

	for (TActorIterator<AExcursionSurvivorNPC> It(GetWorld()); It; ++It)
	{
		const double Distance = FVector::DistSquared(It->GetActorLocation(), Owner->GetActorLocation());

		if (*It != Owner && It->IsRecruited() && Distance < NearestDistance)
		{
			Nearest = *It;
			NearestDistance = Distance;
		}
	}

	return Nearest;
}

UExcursionThrowComponent* UExcursionCommandComponent::GetThrowComponent() const
{
	const AActor* Owner = GetOwner();

	return Owner ? Owner->FindComponentByClass<UExcursionThrowComponent>() : nullptr;
}

ACharacter* UExcursionCommandComponent::GetCharacter() const
{
	return Cast<ACharacter>(GetOwner());
}
