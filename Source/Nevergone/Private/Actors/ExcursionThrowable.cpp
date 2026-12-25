// Copyright Xyzto Works

#include "Actors/ExcursionThrowable.h"

#include "Nevergone.h"
#include "Actors/ExcursionScentBait.h"
#include "Data/ItemDefinition.h"
#include "Data/NoiseDefinition.h"
#include "EngineTools/CollisionChannels.h"
#include "Level/WorldItemActor.h"
#include "World/ExcursionNoiseSubsystem.h"
#include "World/InventorySubsystem.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/GameplayStaticsTypes.h"
#include "PhysicalMaterials/PhysicalMaterial.h"

namespace
{
	// Points of the predicted arc per second.
	constexpr float PredictionFrequency = 15.0f;
}

AExcursionThrowable::AExcursionThrowable()
{
	PrimaryActorTick.bCanEverTick = false;

	// The projectile sweeps this sphere, so it must be the root.
	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->InitSphereRadius(FlightRadius);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionObjectType(ECC_WorldDynamic);
	Collision->SetCollisionResponseToAllChannels(ECR_Block);
	Collision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	Collision->SetCollisionResponseToChannel(NevergoneCollision::NoiseOcclusion, ECR_Ignore);
	Collision->SetCollisionResponseToChannel(NevergoneCollision::Interactable, ECR_Ignore);
	SetRootComponent(Collision);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Collision);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// Starts inactive: nothing flies until Launch.
	Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
	Movement->UpdatedComponent = Collision;
	Movement->bAutoActivate = false;
	Movement->bShouldBounce = true;
	Movement->Bounciness = 0.3f;
	Movement->Friction = 0.6f;
	Movement->bRotationFollowsVelocity = false;
}

void AExcursionThrowable::Launch(const FVector& Velocity, UItemDefinition* InItem, AActor* InThrower)
{
	Item = InItem;
	Thrower = InThrower;

	if (!CopyPickupLooks(Item, Mesh, this))
	{
		UE_LOG(LogNevergone, Warning,
			TEXT("[ExcursionThrowable] %s: %s has no WorldActorClass with a PickupMesh; it flies invisible"),
			*GetNameSafe(this), *GetNameSafe(Item));
	}

	Movement->OnProjectileBounce.AddDynamic(this, &AExcursionThrowable::HandleBounce);
	Movement->OnProjectileStop.AddDynamic(this, &AExcursionThrowable::HandleStop);

	Movement->Velocity = Velocity;
	Movement->Activate();
}

bool AExcursionThrowable::PredictFlight(const AActor* InThrower, const FVector& Start, const FVector& Velocity,
	float MaxSeconds, TArray<FVector>& OutPoints, FHitResult& OutHit)
{
	OutPoints.Reset();

	OutHit = FHitResult();

	const UWorld* World = InThrower ? InThrower->GetWorld() : nullptr;

	const USphereComponent* Body = GetDefault<AExcursionThrowable>()->Collision;

	if (!World || !Body)
	{
		return false;
	}

	// The engine's prediction gives the points only: it traces with the default
	// answers of a channel or by object type, and neither is the flight body's.
	FPredictProjectilePathParams Params(FlightRadius, Start, Velocity, MaxSeconds);
	Params.bTraceWithCollision = false;
	Params.SimFrequency = PredictionFrequency;

	FPredictProjectilePathResult Result;

	UGameplayStatics::PredictProjectilePath(InThrower, Params, Result);

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ExcursionThrowablePrediction), false, InThrower);

	const FCollisionResponseParams Responses(Body->GetCollisionResponseToChannels());

	for (const FPredictProjectilePathPointData& Point : Result.PathData)
	{
		if (OutPoints.Num() > 0 && World->SweepSingleByChannel(OutHit, OutPoints.Last(), Point.Location, FQuat::Identity,
			Body->GetCollisionObjectType(), FCollisionShape::MakeSphere(FlightRadius), QueryParams, Responses))
		{
			OutPoints.Add(OutHit.Location);

			return true;
		}

		OutPoints.Add(Point.Location);
	}

	return false;
}

bool AExcursionThrowable::CopyPickupLooks(const UItemDefinition* InItem, UStaticMeshComponent* Target, const AActor* LogContext)
{
	if (!Target)
	{
		return false;
	}

	UClass* PickupClass = InItem ? InItem->WorldActorClass.LoadSynchronous() : nullptr;

	const AWorldItemActor* PickupDefaults = PickupClass ? PickupClass->GetDefaultObject<AWorldItemActor>() : nullptr;

	const UStaticMeshComponent* PickupMesh = PickupDefaults ? PickupDefaults->GetPickupMesh() : nullptr;

	if (!PickupMesh || !PickupMesh->GetStaticMesh())
	{
		return false;
	}

	// Same mesh and same placement relative to the root as the pickup, so
	// the swap on landing does not show.
	Target->SetStaticMesh(PickupMesh->GetStaticMesh());
	Target->SetRelativeTransform(PickupMesh->GetRelativeTransform());

	for (int32 Index = 0; Index < PickupMesh->GetNumMaterials(); ++Index)
	{
		Target->SetMaterial(Index, PickupMesh->GetMaterial(Index));
	}

	UE_LOG(LogNevergone, Verbose,
		TEXT("[ExcursionThrowable] %s shows %s as its pickup %s"),
		*GetNameSafe(LogContext), *GetNameSafe(InItem), *GetNameSafe(PickupMesh->GetStaticMesh()));

	return true;
}

// ---------------------------------------------------------------------------
// Flight
// ---------------------------------------------------------------------------

void AExcursionThrowable::HandleBounce(const FHitResult& ImpactResult, const FVector& ImpactVelocity)
{
	MakeImpactNoise(ImpactResult);
}

void AExcursionThrowable::HandleStop(const FHitResult& ImpactResult)
{
	// Stopping on the very first hit fires no bounce, so the noise may still
	// be owed here.
	MakeImpactNoise(ImpactResult);

	// A scent bait stays where it lands and cannot be picked up again.
	if (Item && Item->ItemTags.HasTag(TAG_Item_ScentBait))
	{
		SpawnScentBait();

		Destroy();

		return;
	}

	const UGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;

	UInventorySubsystem* Inventory = GameInstance ? GameInstance->GetSubsystem<UInventorySubsystem>() : nullptr;

	const AWorldItemActor* Pickup = Inventory
		? Inventory->SpawnWorldItem(Item, GetActorLocation(), GetActorRotation())
		: nullptr;

	UE_LOG(LogNevergone, Log,
		TEXT("[ExcursionThrowable] %s came to rest; handed over to pickup %s"),
		*GetNameSafe(this), *GetNameSafe(Pickup));

	Destroy();
}

bool AExcursionThrowable::SpawnScentBait()
{
	UWorld* World = GetWorld();

	if (!World)
	{
		return false;
	}

	const FTransform Transform(GetActorRotation(), GetActorLocation());

	// Deferred so the bait knows its item before BeginPlay registers it.
	AExcursionScentBait* Bait = World->SpawnActorDeferred<AExcursionScentBait>(AExcursionScentBait::StaticClass(),
		Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);

	if (!Bait)
	{
		UE_LOG(LogNevergone, Warning,
			TEXT("[ExcursionThrowable] %s could not spawn the scent bait for %s"),
			*GetNameSafe(this), *GetNameSafe(Item));

		return false;
	}

	Bait->Initialize(Item);

	Bait->FinishSpawning(Transform);

	UE_LOG(LogNevergone, Log,
		TEXT("[ExcursionThrowable] %s came to rest; left scent bait %s"),
		*GetNameSafe(this), *GetNameSafe(Bait));

	return true;
}

void AExcursionThrowable::MakeImpactNoise(const FHitResult& Hit)
{
	if (bMadeNoise)
	{
		return;
	}

	bMadeNoise = true;

	const UNoiseDefinition* ImpactNoise = Item ? Item->ImpactNoise.Get() : nullptr;

	if (!ImpactNoise)
	{
		UE_LOG(LogNevergone, Warning,
			TEXT("[ExcursionThrowable] %s has no ImpactNoise; the throw distracts nobody"),
			*GetNameSafe(Item));

		return;
	}

	UExcursionNoiseSubsystem* Noise = UExcursionNoiseSubsystem::Get(this);

	if (!Noise)
	{
		return;
	}

	// Attributed to the thrower: hearing only accepts survivor noises, and
	// an enemy taking the impact for the survivor is the point.
	Noise->EmitNoise(ImpactNoise, Hit.ImpactPoint, Thrower.Get(), FindSurface(Hit));

	UE_LOG(LogNevergone, Log,
		TEXT("[ExcursionThrowable] %s hit %s at %s"),
		*GetNameSafe(Item), *GetNameSafe(Hit.GetActor()), *Hit.ImpactPoint.ToCompactString());
}

const UPhysicalMaterial* AExcursionThrowable::FindSurface(const FHitResult& Hit) const
{
	const UWorld* World = GetWorld();

	if (!World)
	{
		return nullptr;
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(ExcursionThrowableSurface), false, this);
	Params.bReturnPhysicalMaterial = true;

	const FVector Start = Hit.ImpactPoint + Hit.ImpactNormal * 10.0f;
	const FVector End = Hit.ImpactPoint - Hit.ImpactNormal * 10.0f;

	FHitResult SurfaceHit;

	if (World->LineTraceSingleByChannel(SurfaceHit, Start, End, ECC_Visibility, Params))
	{
		return SurfaceHit.PhysMaterial.Get();
	}

	return nullptr;
}
