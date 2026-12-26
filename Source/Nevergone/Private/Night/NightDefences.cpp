// Copyright Xyzto Works

#include "Night/NightDefences.h"

#include "Night/NightAudio.h"
#include "Night/NightConfig.h"
#include "Night/NightEffects.h"
#include "Night/NightGameMode.h"
#include "Night/NightSurvivorComponent.h"
#include "Night/NightZombie.h"
#include "Nevergone.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr int32 SpikeCount = 24;

	UStaticMeshComponent* MakePart(AActor* Owner, const TCHAR* Name, USceneComponent* Parent, UStaticMesh* Mesh)
	{
		UStaticMeshComponent* Part = Owner->CreateDefaultSubobject<UStaticMeshComponent>(Name);

		Part->SetupAttachment(Parent);
		Part->SetStaticMesh(Mesh);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);

		return Part;
	}
}

// --- Trap ---

ANightTrap::ANightTrap()
{
	PrimaryActorTick.bCanEverTick = true;

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cone(TEXT("/Engine/BasicShapes/Cone.Cone"));

	for (int32 Index = 0; Index < SpikeCount; ++Index)
	{
		Spikes.Add(MakePart(this, *FString::Printf(TEXT("Spike%d"), Index), GetRootComponent(), Cone.Object));
	}
}

void ANightTrap::Setup(const UNightConfig* InConfig)
{
	Config = InConfig;

	UsesLeft = Config->TrapUses;

	Refresh();
}

void ANightTrap::Refresh()
{
	FRandomStream Random(GetTypeHash(GetFName()));

	const int32 Up = FMath::CeilToInt(SpikeCount * float(UsesLeft) / FMath::Max(1, Config->TrapUses));

	for (int32 Index = 0; Index < Spikes.Num(); ++Index)
	{
		const float X = Random.FRandRange(-HalfSize.X, HalfSize.X);
		const float Y = FMath::Lerp(-HalfSize.Y, HalfSize.Y, (Index + 0.5f) / SpikeCount);

		const bool bUp = (Index * 7) % SpikeCount < Up;

		const FRotator Lean(bUp ? Random.FRandRange(-22.0f, 22.0f) : 86.0f, Random.FRandRange(0.0f, 360.0f), 0.0f);

		Spikes[Index]->SetRelativeTransform(FTransform(Lean, FVector(X, Y, bUp ? 17.0f : 4.0f), FVector(0.07f, 0.07f, 0.42f)));
		Spikes[Index]->SetMaterial(0, Config->Material(TEXT("Metal")));
	}
}

void ANightTrap::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	ANightGameMode* Mode = ANightGameMode::Get(this);

	if (!Mode || !Config || UsesLeft <= 0)
	{
		return;
	}

	// A copy: a kill takes the zombie off the mode's list.
	const TArray<TObjectPtr<ANightZombie>> Zombies = Mode->GetZombies();

	for (ANightZombie* Zombie : Zombies)
	{
		if (!Zombie->IsAlive() || Zombie->GetState() == ENightZombieState::Leaping)
		{
			continue;
		}

		const FVector Local = GetActorTransform().InverseTransformPositionNoScale(Zombie->GetFeet());

		const bool bOn = FMath::Abs(Local.X) < HalfSize.X && FMath::Abs(Local.Y) < HalfSize.Y;

		if (!bOn)
		{
			Inside.Remove(Zombie);

			continue;
		}

		if (UsesLeft <= 0 || Inside.Contains(Zombie))
		{
			continue;
		}

		Inside.Add(Zombie);

		--UsesLeft;

		++Mode->GetReport().TrapHits;

		NightAudio::Play(this, Config, TEXT("Trap"), Zombie->GetFeet(), 0.9f, FMath::FRandRange(0.9f, 1.1f));

		NightEffects::Blood(*this, *Config, Zombie->GetFeet() + FVector(0.0f, 0.0f, 30.0f), FVector::UpVector, false);

		Zombie->Slow(Config->TrapSlow, Config->TrapSlowSeconds);
		Zombie->TakeRawDamage(Config->TrapDamage, TEXT("Trap"));

		Refresh();
	}
}

// --- Explosive ---

ANightExplosive::ANightExplosive()
{
	PrimaryActorTick.bCanEverTick = true;

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));

	for (int32 Index = 0; Index < 3; ++Index)
	{
		Barrels.Add(MakePart(this, *FString::Printf(TEXT("Barrel%d"), Index), GetRootComponent(), nullptr));
	}

	BarrelLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("BarrelLight"));
	BarrelLight->SetupAttachment(GetRootComponent());
	BarrelLight->SetRelativeLocation(FVector(0.0f, 0.0f, 160.0f));
	BarrelLight->SetIntensityUnits(ELightUnits::Candelas);
	BarrelLight->SetIntensity(3.0f);
	BarrelLight->SetAttenuationRadius(320.0f);
	BarrelLight->SetLightColor(FLinearColor(1.0f, 0.08f, 0.03f));
	BarrelLight->SetCastShadows(false);

	Panel = MakePart(this, TEXT("Panel"), GetRootComponent(), Cube.Object);
	Panel->SetRelativeScale3D(FVector(0.25f, 0.35f, 0.9f));
	Panel->SetUsingAbsoluteLocation(true);

	PanelLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("PanelLight"));
	PanelLight->SetupAttachment(GetRootComponent());
	PanelLight->SetUsingAbsoluteLocation(true);
	PanelLight->SetIntensityUnits(ELightUnits::Candelas);
	PanelLight->SetIntensity(1.6f);
	PanelLight->SetAttenuationRadius(220.0f);
	PanelLight->SetLightColor(FLinearColor(1.0f, 0.08f, 0.03f));
	PanelLight->SetCastShadows(false);
}

void ANightExplosive::Setup(const UNightConfig* InConfig)
{
	Config = InConfig;

	const FVector Spots[] = { FVector(-45.0f, -30.0f, 0.0f), FVector(-40.0f, 58.0f, 0.0f), FVector(38.0f, 12.0f, 0.0f) };

	for (int32 Index = 0; Index < Barrels.Num(); ++Index)
	{
		Barrels[Index]->SetStaticMesh(Config->Mesh(TEXT("RedBarrel")));
		Barrels[Index]->SetRelativeLocation(Spots[Index]);
	}

	Panel->SetMaterial(0, Config->Material(TEXT("Metal")));
	Panel->SetWorldLocation(DetonatorPoint + FVector(0.0f, 0.0f, 45.0f));

	PanelLight->SetWorldLocation(DetonatorPoint + FVector(0.0f, 0.0f, 115.0f));
}

bool ANightExplosive::Trigger()
{
	if (!IsReady())
	{
		return false;
	}

	FuseLeft = Config->ExplosiveFuse;

	NightAudio::Play(this, Config, TEXT("Detonator"), DetonatorPoint, 1.2f);

	return true;
}

void ANightExplosive::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bSpent || FuseLeft < 0.0f)
	{
		return;
	}

	FuseLeft -= DeltaSeconds;

	if (FuseLeft < 0.0f)
	{
		Explode();
	}
}

void ANightExplosive::Explode()
{
	bSpent = true;

	const ANightGameMode* Mode = ANightGameMode::Get(this);

	const FVector Centre = GetActorLocation() + FVector(0.0f, 0.0f, 60.0f);

	int32 Hit = 0;

	// People are never hurt by it, and neither are the shelter's own boards.
	const TArray<TObjectPtr<ANightZombie>> Zombies = Mode->GetZombies();

	for (ANightZombie* Zombie : Zombies)
	{
		const float Distance = FVector::Dist(Zombie->GetActorLocation(), Centre);

		if (!Zombie->IsAlive() || Distance > Config->ExplosiveRadius)
		{
			continue;
		}

		++Hit;

		// Whole in the first half of the radius, a third at the edge.
		const float Share = FMath::GetMappedRangeValueClamped(FVector2f(0.5f, 1.0f), FVector2f(1.0f, 0.33f), Distance / Config->ExplosiveRadius);

		Zombie->TakeRawDamage(Config->ExplosiveDamage * Share, TEXT("Explosive"), Zombie->GetActorLocation() - Centre);
	}

	UE_LOG(LogNevergone, Log, TEXT("[NightExplosive] %s went off on %d zombies"), *GetNameSafe(this), Hit);

	NightAudio::Play(this, Config, TEXT("Explosion"), Centre, 2.0f);

	NightEffects::Explosion(*this, *Config, Centre, Config->ExplosiveRadius);

	for (UStaticMeshComponent* Barrel : Barrels)
	{
		Barrel->SetVisibility(false);
	}

	BarrelLight->SetVisibility(false);
	PanelLight->SetVisibility(false);
}

// --- Turret ---

ANightTurret::ANightTurret()
{
	PrimaryActorTick.bCanEverTick = true;

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	Tripod = MakePart(this, TEXT("Tripod"), GetRootComponent(), Cylinder.Object);
	Tripod->SetRelativeTransform(FTransform(FRotator::ZeroRotator, FVector(0.0f, 0.0f, 65.0f), FVector(0.12f, 0.12f, 1.3f)));

	Pivot = CreateDefaultSubobject<USceneComponent>(TEXT("Pivot"));
	Pivot->SetupAttachment(GetRootComponent());
	Pivot->SetRelativeLocation(FVector(0.0f, 0.0f, 138.0f));

	auto AddGun = [&](const TCHAR* Name, UStaticMesh* Mesh, const FTransform& Where)
	{
		UStaticMeshComponent* Part = MakePart(this, Name, Pivot, Mesh);

		Part->SetRelativeTransform(Where);

		GunParts.Add(Part);
	};

	AddGun(TEXT("Receiver"), Cube.Object, FTransform(FRotator::ZeroRotator, FVector(-8.0f, 0.0f, 0.0f), FVector(0.62f, 0.13f, 0.17f)));
	AddGun(TEXT("BarrelTube"), Cylinder.Object, FTransform(FRotator(90.0f, 0.0f, 0.0f), FVector(62.0f, 0.0f, 2.0f), FVector(0.055f, 0.055f, 0.85f)));
	AddGun(TEXT("Shield"), Cube.Object, FTransform(FRotator::ZeroRotator, FVector(24.0f, 0.0f, 2.0f), FVector(0.03f, 0.75f, 0.42f)));
	AddGun(TEXT("BeltBox"), Cube.Object, FTransform(FRotator::ZeroRotator, FVector(-6.0f, 20.0f, -8.0f), FVector(0.26f, 0.2f, 0.24f)));
	AddGun(TEXT("Grip"), Cube.Object, FTransform(FRotator::ZeroRotator, FVector(-42.0f, 0.0f, -4.0f), FVector(0.05f, 0.34f, 0.05f)));
}

void ANightTurret::Setup(const UNightConfig* InConfig)
{
	Config = InConfig;

	Belt = Config->TurretBelt;

	Tripod->SetMaterial(0, Config->Material(TEXT("GunMetal")));

	for (UStaticMeshComponent* Part : GunParts)
	{
		Part->SetMaterial(0, Config->Material(TEXT("GunMetal")));
	}
}

bool ANightTurret::Mount(UNightSurvivorComponent* Who)
{
	if (Gunner)
	{
		return false;
	}

	Gunner = Who;

	return true;
}

void ANightTurret::Dismount()
{
	Gunner = nullptr;
}

bool ANightTurret::SpendRound(float HeatScale)
{
	if (Belt <= 0 || bOverheated)
	{
		return false;
	}

	--Belt;

	Heat += Config->TurretHeatPerShot * HeatScale;

	if (Heat >= 1.0f)
	{
		Heat = 1.0f;

		bOverheated = true;

		NightAudio::Play(this, Config, TEXT("Overheat"), GetMuzzle(), 1.0f);
	}

	return true;
}

FVector ANightTurret::ClampAim(const FVector& Direction) const
{
	const FRotator Base = GetActorRotation();

	FRotator Aim = Direction.Rotation();

	Aim.Yaw = Base.Yaw + FMath::Clamp(FMath::FindDeltaAngleDegrees(Base.Yaw, Aim.Yaw), -Config->TurretHalfArc, Config->TurretHalfArc);

	Aim.Pitch = FMath::Clamp(FRotator::NormalizeAxis(Aim.Pitch), -22.0f, 25.0f);

	return Aim.Vector();
}

bool ANightTurret::Covers(const FVector& Point) const
{
	const float Yaw = (Point - GetActorLocation()).Rotation().Yaw;

	return FMath::Abs(FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw, Yaw)) < Config->TurretHalfArc;
}

void ANightTurret::PointAt(const FVector& Direction)
{
	Pivot->SetWorldRotation(ClampAim(Direction).Rotation());
}

FVector ANightTurret::GetMuzzle() const
{
	return Pivot->GetComponentTransform().TransformPosition(FVector(108.0f, 0.0f, 2.0f));
}

FVector ANightTurret::GetGunnerPoint() const
{
	return GetActorLocation() - GetActorForwardVector() * 85.0f;
}

void ANightTurret::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!Config)
	{
		return;
	}

	Heat = FMath::Max(0.0f, Heat - Config->TurretCoolPerSecond * DeltaSeconds);

	// Once it stops it stays stopped until it is well cooled.
	if (bOverheated && Heat < 0.35f)
	{
		bOverheated = false;
	}
}
