// Copyright Xyzto Works


#include "Actors/KnockableProp.h"

#include "Nevergone.h"
#include "ActorComponents/CoverSpotComponent.h"
#include "Characters/ExcursionSurvivorNPC.h"
#include "EngineTools/CollisionChannels.h"
#include "World/ExcursionNoiseSubsystem.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Pawn.h"

namespace
{
	// Above a walk, 300, and below a run.
	constexpr float FollowerKnockSpeed = 400.0f;
}

AKnockableProp::AKnockableProp()
{
	// Ticks only while a survivor is inside the trigger.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	PropMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PropMesh"));
	SetRootComponent(PropMesh);

	PropMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	PropMesh->SetCollisionObjectType(ECC_PhysicsBody);
	PropMesh->SetCollisionResponseToAllChannels(ECR_Block);
	PropMesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	// A bottle does not muffle sound. Without this, a prop lying between an
	// enemy and a noise would count as a wall.
	PropMesh->SetCollisionResponseToChannel(NevergoneCollision::NoiseOcclusion, ECR_Ignore);

	PropMesh->SetSimulatePhysics(false);
	PropMesh->SetNotifyRigidBodyCollision(true);

	BumpTrigger = CreateDefaultSubobject<UBoxComponent>(TEXT("BumpTrigger"));
	BumpTrigger->SetupAttachment(PropMesh);
	BumpTrigger->SetBoxExtent(FVector(30.0f, 30.0f, 50.0f));
	BumpTrigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	BumpTrigger->SetCollisionResponseToAllChannels(ECR_Ignore);
	BumpTrigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	BumpTrigger->SetGenerateOverlapEvents(true);
}

void AKnockableProp::BeginPlay()
{
	Super::BeginPlay();

	BumpTrigger->OnComponentBeginOverlap.AddDynamic(this, &AKnockableProp::HandleBumpBegin);
	BumpTrigger->OnComponentEndOverlap.AddDynamic(this, &AKnockableProp::HandleBumpEnd);

	PropMesh->OnComponentHit.AddDynamic(this, &AKnockableProp::HandlePropHit);

	if (!ImpactNoise)
	{
		UE_LOG(LogNevergone, Warning,
			TEXT("[KnockableProp] %s has no ImpactNoise; it will fall silently"),
			*GetNameSafe(this));
	}
}

void AKnockableProp::PutBack(const FTransform& Where)
{
	bPutBack = true;

	SetActorTransform(Where, false, nullptr, ETeleportType::TeleportPhysics);
}

void AKnockableProp::HandleBumpBegin(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	APawn* Pawn = Cast<APawn>(OtherActor);

	if (!Pawn || !AExcursionSurvivorNPC::IsSurvivorBody(Pawn))
	{
		return;
	}

	// Entering the trigger is what arms the prop for this survivor.
	ArmedByOverlappingSurvivor.Add(Pawn, true);

	EvaluateBump();

	// The survivor may still speed up without leaving the trigger.
	SetActorTickEnabled(true);
}

void AKnockableProp::HandleBumpEnd(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	APawn* Pawn = Cast<APawn>(OtherActor);

	if (!Pawn || ArmedByOverlappingSurvivor.Remove(Pawn) == 0)
	{
		return;
	}

	// Leaving is what lets the next approach knock the prop again.
	UpdateTickEnabled();
}

void AKnockableProp::UpdateTickEnabled()
{
	SetActorTickEnabled(bToppling || !ArmedByOverlappingSurvivor.IsEmpty());
}

void AKnockableProp::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	EvaluateBump();

	TickTopple(DeltaSeconds);

	UpdateTickEnabled();
}

void AKnockableProp::EvaluateBump()
{
	for (auto It = ArmedByOverlappingSurvivor.CreateIterator(); It; ++It)
	{
		APawn* Survivor = It.Key().Get();

		if (!Survivor)
		{
			It.RemoveCurrent();

			continue;
		}

		// Whoever follows the player minds their step, unless they run.
		const float Slowest = Survivor->IsPlayerControlled() ? KnockSpeedThreshold : FMath::Max(KnockSpeedThreshold, FollowerKnockSpeed);

		if (!It.Value() || Survivor->GetVelocity().Size2D() < Slowest)
		{
			continue;
		}

		// Disarmed for this survivor until it steps out of the trigger, so
		// walking into the prop and staying there does not kick it every
		// frame.
		It.Value() = false;

		// This approach has already knocked it.
		if (KnockedBy == Survivor && GetWorld()->GetTimeSeconds() - LastRunnerKnockTime < RunnerKnockIntervalSeconds)
		{
			continue;
		}

		Knock(Survivor, Survivor->GetVelocity().Size2D());

		// One knock per evaluation; a second fast survivor gets the next tick.
		return;
	}
}

void AKnockableProp::KnockByRunner(APawn* Survivor, float Speed)
{
	if (!Survivor || !AExcursionSurvivorNPC::IsSurvivorBody(Survivor))
	{
		return;
	}

	// The bump, or this, has just done it.
	if (!GetWorld() || GetWorld()->GetTimeSeconds() - LastKnockTime < RunnerKnockIntervalSeconds)
	{
		return;
	}

	LastRunnerKnockTime = GetWorld()->GetTimeSeconds();

	Knock(Survivor, Speed);
}

void AKnockableProp::Knock(APawn* ByPawn, float Speed)
{
	KnockedBy = ByPawn;

	LastKnockTime = GetWorld() ? GetWorld()->GetTimeSeconds() : LastKnockTime;

	if (!bPhysicsEnabled)
	{
		bPhysicsEnabled = true;

		PropMesh->SetSimulatePhysics(true);
	}

	// Push away from the survivor, horizontally. Falls back to the survivor's
	// facing when both pivots line up.
	FVector Direction = GetActorLocation() - ByPawn->GetActorLocation();
	Direction.Z = 0.0f;

	if (!Direction.Normalize())
	{
		Direction = ByPawn->GetActorForwardVector();
	}

	const UCoverSpotComponent* Spot = UCoverSpotComponent::Find(this);

	if (Spot && Spot->CountsAsCover() && !Spot->IsExcluded())
	{
		StartTopple(Direction);
	}
	else
	{
		PropMesh->AddImpulse(Direction * KnockVelocity, NAME_None, /*bVelChange=*/true);
	}

	UE_LOG(LogNevergone, Log,
		TEXT("[KnockableProp] %s knocked by %s at %.0f cm/s"),
		*GetNameSafe(this), *GetNameSafe(ByPawn), Speed);
}

void AKnockableProp::StartTopple(const FVector& Direction)
{
	const FBoxSphereBounds& Bounds = PropMesh->Bounds;

	// Exact for a round body, close enough for a box.
	const double Reach = FMath::Sqrt(FMath::Square(Direction.X * Bounds.BoxExtent.X)
		+ FMath::Square(Direction.Y * Bounds.BoxExtent.Y));

	TopplePivot = Bounds.Origin + Direction * Reach;
	TopplePivot.Z = Bounds.Origin.Z - Bounds.BoxExtent.Z;

	ToppleDirection = Direction;
	ToppleElapsed = 0.0f;
	bToppling = true;

	UpdateTickEnabled();
}

void AKnockableProp::TickTopple(float DeltaSeconds)
{
	if (!bToppling)
	{
		return;
	}

	ToppleElapsed += DeltaSeconds;

	const FVector Arm = PropMesh->GetCenterOfMass() - TopplePivot;

	// Half a turn is always enough; longer, and something holds it up.
	const bool bHeldUp = ToppleElapsed * ToppleTurnRate > 180.0f;

	if (bHeldUp || FVector::DotProduct(Arm, ToppleDirection) > 0.0)
	{
		bToppling = false;

		return;
	}

	// Every point of the body moves away from the survivor, so it does not
	// stop the fall.
	const FVector Turn = FVector::CrossProduct(FVector::UpVector, ToppleDirection) * FMath::DegreesToRadians(ToppleTurnRate);

	PropMesh->SetPhysicsAngularVelocityInRadians(Turn);
	PropMesh->SetPhysicsLinearVelocity(FVector::CrossProduct(Turn, Arm));
}

void AKnockableProp::HandlePropHit(UPrimitiveComponent* HitComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	if (!bPhysicsEnabled)
	{
		return;
	}

	const UWorld* World = GetWorld();

	if (!World)
	{
		return;
	}

	// Impulse is mass times velocity change, so dividing by the mass gives
	// how hard the impact was regardless of how heavy the prop is.
	const float Mass = FMath::Max(PropMesh->GetMass(), KINDA_SMALL_NUMBER);

	const float ImpactSpeed = NormalImpulse.Size() / Mass;

	if (ImpactSpeed < MinImpactSpeed)
	{
		return;
	}

	const float Now = World->GetTimeSeconds();

	if (Now - LastNoiseTime < MinNoiseIntervalSeconds)
	{
		return;
	}

	LastNoiseTime = Now;

	if (UExcursionNoiseSubsystem* Noise = UExcursionNoiseSubsystem::Get(this))
	{
		Noise->EmitNoise(ImpactNoise, Hit.ImpactPoint, KnockedBy.Get(), Hit.PhysMaterial.Get());
	}

	UE_LOG(LogNevergone, Log,
		TEXT("[KnockableProp] %s hit %s at %.0f cm/s"),
		*GetNameSafe(this), *GetNameSafe(OtherActor), ImpactSpeed);
}
