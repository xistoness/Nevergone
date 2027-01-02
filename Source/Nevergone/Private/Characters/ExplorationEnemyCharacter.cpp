// Copyright Xyzto Works


#include "Characters/ExplorationEnemyCharacter.h"

#include "Nevergone.h"
#include "ActorComponents/ExplorationEnemySignalComponent.h"
#include "Data/ExplorationEnemyDefinition.h"
#include "Weapons/WeaponRules.h"
#include "World/ExcursionEncounterSubsystem.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimSequenceBase.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"

AExplorationEnemyCharacter::AExplorationEnemyCharacter()
{
	// The controller owns the decision loop and ticks; the body does not.
	PrimaryActorTick.bCanEverTick = false;

	// Placed enemies must be possessed in the level, not only when spawned.
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	bUseControllerRotationYaw = false;

	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->bOrientRotationToMovement = true;
		Movement->bUseControllerDesiredRotation = false;

		// Zombies never sprint-stop: a long brake distance reads as weight and
		// gives the player a moment to break line of sight after a corner.
		Movement->BrakingDecelerationWalking = 800.0f;
	}

	SignalComponent = CreateDefaultSubobject<UExplorationEnemySignalComponent>(TEXT("Signals"));
}

void AExplorationEnemyCharacter::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	// Applied here rather than in BeginPlay so the capsule and mesh are already
	// correct before the controller possesses the pawn and queries its size.
	ApplyDefinition();
}

void AExplorationEnemyCharacter::BeginPlay()
{
	Super::BeginPlay();

	HomeLocation = GetActorLocation();
	Health = Definition ? Definition->Health : 0.0f;

	if (!bRoundGiven)
	{
		for (const TObjectPtr<AActor>& Waypoint : PatrolWaypoints)
		{
			if (IsValid(Waypoint))
			{
				Round.Add({ Waypoint->GetActorLocation(), Definition ? Definition->WaitAtDestinationSeconds : 0.0f });
			}
		}
	}

	// The navigation agent has to cover the biggest capsule that walks the navmesh,
	// and Blueprints and the definition can override the C++ default.
	UE_LOG(LogNevergone, Verbose,
		TEXT("[ExplorationEnemyCharacter] %s capsule: radius %.1f, half height %.1f"),
		*GetNameSafe(this),
		GetCapsuleComponent()->GetScaledCapsuleRadius(), GetCapsuleComponent()->GetScaledCapsuleHalfHeight());

	if (!Definition)
	{
		UE_LOG(LogNevergone, Warning,
			TEXT("[ExplorationEnemyCharacter] %s has no Definition assigned; it will not behave as an enemy"),
			*GetNameSafe(this));
	}
}

void AExplorationEnemyCharacter::ApplyDefinition()
{
	if (!Definition)
	{
		return;
	}

	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->SetCapsuleSize(Definition->CapsuleRadius, Definition->CapsuleHalfHeight);
	}

	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->MaxWalkSpeed = Definition->PatrolSpeed;
		Movement->RotationRate = FRotator(0.0f, Definition->TurnRateDegrees, 0.0f);
	}

	if (USkeletalMeshComponent* MeshComponent = GetMesh())
	{
		// Keep the feet on the capsule floor whatever the type's height is.
		// The -90 degree yaw is the engine default that aligns a skeletal mesh
		// authored facing +Y with the capsule's forward axis.
		MeshComponent->SetRelativeLocation(FVector(0.0f, 0.0f, -Definition->CapsuleHalfHeight));
		MeshComponent->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
	}

	ApplyVisualVariant();
}

void AExplorationEnemyCharacter::ApplyVisualVariant()
{
	const int32 VariantCount = Definition ? Definition->VisualVariants.Num() : 0;

	if (VariantCount == 0)
	{
		// Not an error: a type may ship a single mesh set on the Blueprint.
		return;
	}

	ActiveVisualVariantIndex = ResolveVisualVariantIndex(VariantCount);

	const FExplorationEnemyVisualVariant& Variant = Definition->VisualVariants[ActiveVisualVariantIndex];

	USkeletalMeshComponent* MeshComponent = GetMesh();

	if (!MeshComponent)
	{
		return;
	}

	if (USkeletalMesh* LoadedMesh = Variant.Mesh.LoadSynchronous())
	{
		MeshComponent->SetSkeletalMeshAsset(LoadedMesh);
	}
	else
	{
		UE_LOG(LogNevergone, Warning,
			TEXT("[ExplorationEnemyCharacter] %s failed to load mesh for visual variant %d"),
			*GetNameSafe(this), ActiveVisualVariantIndex);

		return;
	}

	if (UClass* LoadedAnimClass = Variant.AnimClass.LoadSynchronous())
	{
		MeshComponent->SetAnimInstanceClass(LoadedAnimClass);
	}

	MeshComponent->SetRelativeScale3D(FVector(Variant.UniformScale));

	UE_LOG(LogNevergone, Verbose,
		TEXT("[ExplorationEnemyCharacter] %s using visual variant %d of %d"),
		*GetNameSafe(this), ActiveVisualVariantIndex, VariantCount);
}

int32 AExplorationEnemyCharacter::ResolveVisualVariantIndex(int32 VariantCount) const
{
	if (VariantCount <= 1)
	{
		return 0;
	}

	const uint32 Hash = FCrc::StrCrc32(*GetName());

	return static_cast<int32>(Hash % static_cast<uint32>(VariantCount));
}

void AExplorationEnemyCharacter::SetBehaviorState(EExplorationEnemyState NewState)
{
	if (BehaviorState == NewState)
	{
		return;
	}

	const EExplorationEnemyState OldState = BehaviorState;

	BehaviorState = NewState;

	// Flat on the floor, it is stepped over; its capsule still stands.
	if (NewState == EExplorationEnemyState::Lying || OldState == EExplorationEnemyState::Lying)
	{
		GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, NewState == EExplorationEnemyState::Lying ? ECR_Ignore : ECR_Block);
	}

	if (Definition)
	{
		if (UCharacterMovementComponent* Movement = GetCharacterMovement())
		{
			const bool bIsPursuing =
				NewState == EExplorationEnemyState::Chase ||
				NewState == EExplorationEnemyState::Catch;

			Movement->MaxWalkSpeed = bIsPursuing ? Definition->ChaseSpeed : Definition->PatrolSpeed;
		}
	}

	UE_LOG(LogNevergone, Log,
		TEXT("[ExplorationEnemyCharacter] %s state %s -> %s"),
		*GetNameSafe(this),
		*StaticEnum<EExplorationEnemyState>()->GetNameStringByValue(static_cast<int64>(OldState)),
		*StaticEnum<EExplorationEnemyState>()->GetNameStringByValue(static_cast<int64>(NewState)));

	OnStateChanged.Broadcast(OldState, NewState);
}

void AExplorationEnemyCharacter::SetEating(bool bInEating)
{
	if (bEating == bInEating)
	{
		return;
	}

	bEating = bInEating;

	OnEatingChanged.Broadcast(bEating);
}

void AExplorationEnemyCharacter::AnnounceDoorSignal(EExplorationEnemySignalMoment Moment, ADoor* Door)
{
	OnDoorSignal.Broadcast(Moment, Door);
}

EExplorationPatrolMode AExplorationEnemyCharacter::GetEffectivePatrolMode() const
{
	if (!Definition)
	{
		return EExplorationPatrolMode::Stationary;
	}

	if (bWandering)
	{
		return EExplorationPatrolMode::Wander;
	}

	if (bRoundGiven)
	{
		return Round.Num() < 2 ? EExplorationPatrolMode::Stationary : EExplorationPatrolMode::Route;
	}

	if (Definition->PatrolMode != EExplorationPatrolMode::Route)
	{
		return Definition->PatrolMode;
	}

	if (Round.Num() < 2)
	{
		UE_LOG(LogNevergone, Warning,
			TEXT("[ExplorationEnemyCharacter] %s is set to Route patrol but has %d usable waypoints; falling back to Stationary"),
			*GetNameSafe(this), Round.Num());

		return EExplorationPatrolMode::Stationary;
	}

	return EExplorationPatrolMode::Route;
}

void AExplorationEnemyCharacter::SetRound(const TArray<FExplorationRoundStop>& Stops)
{
	Round = Stops;
	bRoundGiven = true;
}

void AExplorationEnemyCharacter::SetPost(const FVector& Location)
{
	SetRound({});

	HomeLocation = Location;
}

void AExplorationEnemyCharacter::SetWandering(const FVector& Around)
{
	bWandering = true;

	HomeLocation = Around;
}

bool AExplorationEnemyCharacter::TraceShot(const FVector& Origin, const FVector& Direction, float Length, float& OutDistance, bool& bOutHead) const
{
	bOutHead = false;

	if (!Definition || BehaviorState == EExplorationEnemyState::Dead)
	{
		return false;
	}

	const FVector Ahead = GetActorForwardVector();
	const FVector Feet = GetActorLocation() - FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());

	const bool bLies = BehaviorState == EExplorationEnemyState::Lying;

	// Where the animation has it, which only a mesh that is being drawn says.
	static const FName HeadBone(TEXT("mixamorig_Head"));

	const bool bDrawn = GetMesh()->WasRecentlyRendered(0.2f) && GetMesh()->GetBoneIndex(HeadBone) != INDEX_NONE;

	if (bDrawn || !bLies)
	{
		const FVector Head = bDrawn ? GetMesh()->GetSocketLocation(HeadBone) + FVector(0.0, 0.0, 6.0)
			: Feet + FVector(0.0, 0.0, Definition->HeadHeight) + Ahead * Definition->HeadForward;

		bOutHead = WeaponRules::RayHitsCapsule(Origin, Direction, Length, Head, Head + FVector(0.0, 0.0, 1.0), Definition->HeadRadius, OutDistance);

		if (bOutHead)
		{
			return true;
		}
	}

	if (bLies)
	{
		// As long as it is tall, on the floor ahead of where it stands.
		const FVector Middle = Feet + Ahead * Lying.Ahead + FVector(0.0, 0.0, 22.0);

		return WeaponRules::RayHitsCapsule(Origin, Direction, Length, Middle - Ahead * 65.0, Middle + Ahead * 65.0, 26.0f, OutDistance);
	}

	const double Radius = GetCapsuleComponent()->GetScaledCapsuleRadius() * 0.85;
	const double Half = FMath::Max(1.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - Radius);

	return WeaponRules::RayHitsCapsule(Origin, Direction, Length, GetActorLocation() - FVector(0.0, 0.0, Half), GetActorLocation() + FVector(0.0, 0.0, Half * 0.9), Radius, OutDistance);
}

void AExplorationEnemyCharacter::TakeShot(float Damage, bool bHead)
{
	if (BehaviorState == EExplorationEnemyState::Dead)
	{
		return;
	}

	Health -= Damage;

	UE_LOG(LogNevergone, Log, TEXT("[ExplorationEnemyCharacter] %s takes %.0f%s, %.0f left"), *GetNameSafe(this), Damage, bHead ? TEXT(" in the head") : TEXT(""), Health);

	if (Health <= 0.0f)
	{
		if (UExcursionEncounterSubsystem* Encounter = UExcursionEncounterSubsystem::Get(this))
		{
			Encounter->KillEnemy(*this);
		}
	}
}

void AExplorationEnemyCharacter::SetLying(const FExplorationLying& How)
{
	Lying = How;
	bStartsLying = true;
}

void AExplorationEnemyCharacter::SetCorpse(const FExplorationLying& How)
{
	Lying = How;

	DetachFromControllerPendingDestroy();
	AutoPossessAI = EAutoPossessAI::Disabled;

	SetBehaviorState(EExplorationEnemyState::Dead);

	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetCharacterMovement()->DisableMovement();

	// The one that only lies there breathes. This one does not.
	if (UAnimSequenceBase* Rest = How.Rest.LoadSynchronous())
	{
		GetMesh()->PlayAnimation(Rest, false);
		GetMesh()->SetPlayRate(0.0f);
	}
}

FVector AExplorationEnemyCharacter::GetLyingLocation() const
{
	return GetActorLocation() + GetActorForwardVector() * Lying.Ahead;
}

float AExplorationEnemyCharacter::Rise()
{
	bStartsLying = false;

	OnRising.Broadcast();

	const UAnimSequenceBase* Animation = Lying.Rise.LoadSynchronous();

	return Animation ? Animation->GetPlayLength() / FMath::Max(Lying.RiseRate, 0.1f) : 1.0f;
}

float AExplorationEnemyCharacter::GetCatchDistance() const
{
	return Definition ? Definition->CatchDistance : 100.0f;
}

bool AExplorationEnemyCharacter::IsWithinCatchDistance(const AActor* Target) const
{
	if (!IsValid(Target))
	{
		return false;
	}

	const FVector Delta = Target->GetActorLocation() - GetActorLocation();

	const float CatchDistance = GetCatchDistance();

	return Delta.SizeSquared2D() <= FMath::Square(CatchDistance);
}