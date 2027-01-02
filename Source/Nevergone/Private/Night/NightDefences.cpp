// Copyright Xyzto Works

#include "Night/NightDefences.h"

#include "Characters/CharacterBase.h"
#include "Night/NightAudio.h"
#include "Night/NightConfig.h"
#include "Night/NightEffects.h"
#include "Night/NightGameMode.h"
#include "Night/NightRules.h"
#include "Night/NightSurvivorComponent.h"
#include "Night/NightZombie.h"
#include "Nevergone.h"
#include "Weapons/WeaponDefinition.h"

#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	constexpr int32 FrameCount = 4;

	constexpr int32 SlotsPerFrame = 6;

	constexpr int32 SpikeCount = FrameCount * SlotsPerFrame;

	constexpr float FrameLength = 100.0f;

	// How far a shot throws the fixed gun's barrel back, and for how long.
	constexpr float BarrelRecoil = 5.0f;

	constexpr float BarrelRecoilSeconds = 0.09f;

	// The barrel starts to show it past the first of these.
	constexpr float GlowFrom = 0.2f;

	constexpr float GlowPeak = 6.0f;

	constexpr int32 DrumCount = 3;

	// The detonator's lever: how far it goes and how fast.
	constexpr float LeverThrow = -130.0f;

	constexpr float LeverSeconds = 0.2f;

	// The lenses, ready; and half a blink while the fuse burns.
	constexpr float LensGlow = 0.04f;

	// Deep red: any green in it and a lit lens reads as pink.
	const FLinearColor LensColour(1.0f, 0.004f, 0.0f);

	// The lens's own texture, darkened: its light is right next to it.
	const FLinearColor LensTint(0.3f, 0.02f, 0.02f);

	constexpr float BlinkSeconds = 0.06f;

	UStaticMeshComponent* MakePart(AActor* Owner, const TCHAR* Name, USceneComponent* Parent, UStaticMesh* Mesh)
	{
		UStaticMeshComponent* Part = Owner->CreateDefaultSubobject<UStaticMeshComponent>(Name);

		Part->SetupAttachment(Parent);
		// In this order: see ANightBurst::AddBit.
		Part->SetCanEverAffectNavigation(false);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetStaticMesh(Mesh);

		return Part;
	}
}

// --- Trap ---

ANightTrap::ANightTrap()
{
	PrimaryActorTick.bCanEverTick = true;

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	for (int32 Index = 0; Index < FrameCount; ++Index)
	{
		UStaticMeshComponent* Frame = MakePart(this, *FString::Printf(TEXT("Frame%d"), Index), GetRootComponent(), nullptr);

		Frame->SetRelativeLocation(FVector(0.0f, (Index - (FrameCount - 1) * 0.5f) * FrameLength, 0.0f));

		Frames.Add(Frame);
	}

	for (int32 Index = 0; Index < SpikeCount; ++Index)
	{
		UStaticMeshComponent* Spike = MakePart(this, *FString::Printf(TEXT("Spike%d"), Index), GetRootComponent(), nullptr);

		Spike->SetupAttachment(Frames[Index / SlotsPerFrame], *FString::Printf(TEXT("Slot%d"), Index % SlotsPerFrame));

		Spikes.Add(Spike);
	}
}

void ANightTrap::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// In the editor nobody calls Setup.
	if (!Config)
	{
		if (const UNightConfig* Default = UNightConfig::DefaultAsset().LoadSynchronous())
		{
			Setup(Default);
		}
	}
}

void ANightTrap::Setup(const UNightConfig* InConfig)
{
	Config = InConfig;

	UsesLeft = Config->TrapUses;

	Refresh();
}

void ANightTrap::SetMounted(int32 Uses)
{
	UsesLeft = FMath::Clamp(Uses, 0, Config->TrapUses);

	SetActorHiddenInGame(UsesLeft <= 0);

	Refresh();
}

void ANightTrap::Wear(int32 Uses)
{
	UsesLeft = FMath::Max(0, UsesLeft - Uses);

	Refresh();
}

void ANightTrap::Refresh()
{
	// By its name's text: the number behind an FName changes from run to run.
	FRandomStream Random(int32(FCrc::StrCrc32(*GetName())));

	static const FName Whole[] = { TEXT("Trap_Stake_A"), TEXT("Trap_Stake_B"), TEXT("Trap_Stake_C") };
	static const FName Used[] = { TEXT("Trap_Stake_A_Used"), TEXT("Trap_Stake_B_Used"), TEXT("Trap_Stake_C_Used") };

	for (UStaticMeshComponent* Frame : Frames)
	{
		Frame->SetStaticMesh(Config->Mesh(TEXT("Trap_Frame")));
	}

	const int32 Up = FMath::CeilToInt(SpikeCount * float(UsesLeft) / FMath::Max(1, Config->TrapUses));

	for (int32 Index = 0; Index < Spikes.Num(); ++Index)
	{
		// The rebar in about a quarter of them.
		const float Roll = Random.FRand();

		const int32 Variant = Roll < 0.25f ? 2 : Roll < 0.625f ? 1 : 0;

		const FRotator Turn(0.0f, Random.FRandRange(-15.0f, 15.0f), 0.0f);

		const float Scale = Random.FRandRange(0.92f, 1.05f);

		// Spread over the trap, not from one end.
		const bool bUp = (Index * 7) % SpikeCount < Up;

		Spikes[Index]->SetStaticMesh(Config->Mesh(bUp ? Whole[Variant] : Used[Variant]));
		Spikes[Index]->SetRelativeTransform(FTransform(Turn, FVector::ZeroVector, FVector(Scale)));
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

		Wear(1);

		++Mode->GetReport().TrapHits;

		NightAudio::Play(this, Config, TEXT("Trap"), Zombie->GetFeet(), 0.9f, FMath::FRandRange(0.9f, 1.1f));

		NightEffects::Blood(*this, *Config, Zombie->GetFeet() + FVector(0.0f, 0.0f, 30.0f), FVector::UpVector, false);

		Zombie->Slow(Config->TrapSlow, Config->TrapSlowSeconds);
		Zombie->TakeRawDamage(Config->TrapDamage, TEXT("Trap"));
	}
}

// --- Explosive ---

ANightExplosive::ANightExplosive()
{
	PrimaryActorTick.bCanEverTick = true;

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	for (int32 Index = 0; Index < DrumCount; ++Index)
	{
		Barrels.Add(MakePart(this, *FString::Printf(TEXT("Barrel%d"), Index), GetRootComponent(), nullptr));
		Husks.Add(MakePart(this, *FString::Printf(TEXT("Husk%d"), Index), GetRootComponent(), nullptr));
		Husks[Index]->SetVisibility(false);
	}

	Lid = MakePart(this, TEXT("Lid"), GetRootComponent(), nullptr);
	Lid->SetVisibility(false);

	Pack = MakePart(this, TEXT("Pack"), GetRootComponent(), nullptr);

	PackLamp = MakePart(this, TEXT("PackLamp"), Pack, nullptr);
	PackLamp->SetupAttachment(Pack, TEXT("PackLamp"));

	Panel = MakePart(this, TEXT("Panel"), GetRootComponent(), nullptr);
	Panel->SetUsingAbsoluteLocation(true);
	Panel->SetUsingAbsoluteRotation(true);

	Lever = MakePart(this, TEXT("Lever"), Panel, nullptr);
	Lever->SetupAttachment(Panel, TEXT("Lever"));

	PanelLamp = MakePart(this, TEXT("PanelLamp"), Panel, nullptr);
	PanelLamp->SetupAttachment(Panel, TEXT("Lamp"));

	auto MakeLight = [this](const TCHAR* Name, USceneComponent* Lamp, const FVector& Off, float Candelas, float Radius)
	{
		UPointLightComponent* Light = CreateDefaultSubobject<UPointLightComponent>(Name);

		Light->SetupAttachment(Lamp);
		Light->SetRelativeLocation(Off);
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetIntensity(Candelas);
		Light->SetAttenuationRadius(Radius);
		Light->SetLightColor(FLinearColor(1.0f, 0.08f, 0.03f));
		Light->SetCastShadows(false);

		return Light;
	};

	// Just off the lenses, or they would wash their own box out.
	BarrelLight = MakeLight(TEXT("BarrelLight"), PackLamp, FVector(45.0f, 0.0f, 30.0f), 0.7f, 320.0f);
	PanelLight = MakeLight(TEXT("PanelLight"), PanelLamp, FVector(30.0f, 0.0f, 20.0f), 0.35f, 220.0f);
}

void ANightExplosive::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// In the editor nobody calls Setup.
	if (const UNightConfig* Default = Config ? Config.Get() : UNightConfig::DefaultAsset().LoadSynchronous())
	{
		Dress(*Default);
	}
}

void ANightExplosive::Setup(const UNightConfig* InConfig)
{
	Config = InConfig;

	Dress(*Config);

	LampMaterials.Reset();

	for (UStaticMeshComponent* Lamp : { PanelLamp.Get(), PackLamp.Get() })
	{
		UMaterialInstanceDynamic* Lens = Lamp->CreateDynamicMaterialInstance(0);

		if (Lens)
		{
			Lens->SetVectorParameterValue(TEXT("GlowColour"), LensColour);
			Lens->SetVectorParameterValue(TEXT("Tint"), LensTint);
		}

		LampMaterials.Add(Lens);
	}

	SetLit(true);
}

void ANightExplosive::Dress(const UNightConfig& From)
{
	// By its name's text: the number behind an FName changes from run to run.
	FRandomStream Random(int32(FCrc::StrCrc32(*GetName())));

	const FVector Spots[DrumCount] = { FVector(-45.0f, -30.0f, 0.0f), FVector(-40.0f, 58.0f, 0.0f), FVector(38.0f, 12.0f, 0.0f) };

	// The one the shelter sees first wears the pack, turned to the detonator.
	int32 Front = 0;

	for (int32 Index = 1; Index < DrumCount; ++Index)
	{
		if (FVector::DistSquared2D(GetActorLocation() + Spots[Index], DetonatorPoint) < FVector::DistSquared2D(GetActorLocation() + Spots[Front], DetonatorPoint))
		{
			Front = Index;
		}
	}

	const float Facing = (DetonatorPoint - GetActorLocation() - Spots[Front]).Rotation().Yaw;

	for (int32 Index = 0; Index < DrumCount; ++Index)
	{
		const float Yaw = Index == Front ? Facing : Random.FRandRange(0.0f, 360.0f);

		Barrels[Index]->SetStaticMesh(From.Mesh(TEXT("Charge_Drum")));
		Barrels[Index]->SetRelativeLocationAndRotation(Spots[Index], FRotator(0.0f, Yaw, 0.0f));

		UStaticMesh* Husk = From.Mesh(TEXT("Charge_Husk"));

		// One of the other two went over.
		const FRotator Turn(0.0f, Random.FRandRange(0.0f, 360.0f), Index == (Front + 1) % DrumCount ? 90.0f : 0.0f);

		const float Lift = Husk ? FMath::Max(0.0f, -float(Husk->GetBoundingBox().TransformBy(FTransform(Turn)).Min.Z)) : 0.0f;

		Husks[Index]->SetStaticMesh(Husk);
		Husks[Index]->SetRelativeLocationAndRotation(Spots[Index] + FVector(0.0f, 0.0f, Lift), Turn);
	}

	// Thrown about two metres, away from the wall.
	const FVector Away = (GetActorLocation() - DetonatorPoint).GetSafeNormal2D().RotateAngleAxis(Random.FRandRange(-60.0f, 60.0f), FVector::UpVector);

	Lid->SetStaticMesh(From.Mesh(TEXT("Charge_Lid")));
	Lid->SetRelativeLocationAndRotation(Away * 200.0f + FVector(0.0f, 0.0f, 1.0f), FRotator(0.0f, Random.FRandRange(0.0f, 360.0f), 0.0f));

	Pack->SetStaticMesh(From.Mesh(TEXT("Charge_Pack")));
	Pack->SetRelativeLocationAndRotation(Spots[Front], FRotator(0.0f, Facing, 0.0f));

	Panel->SetStaticMesh(From.Mesh(TEXT("Charge_Detonator")));
	Panel->SetWorldLocationAndRotation(DetonatorPoint, FRotator(0.0f, DetonatorYaw, 0.0f));

	Lever->SetStaticMesh(From.Mesh(TEXT("Charge_Lever")));
	PanelLamp->SetStaticMesh(From.Mesh(TEXT("Charge_Lamp")));
	PackLamp->SetStaticMesh(From.Mesh(TEXT("Charge_Lamp")));
}

void ANightExplosive::SetLit(bool bLit)
{
	for (UMaterialInstanceDynamic* Lens : LampMaterials)
	{
		if (Lens)
		{
			Lens->SetScalarParameterValue(TEXT("Glow"), bLit ? LensGlow : 0.0f);
		}
	}

	PanelLight->SetVisibility(bLit);
	BarrelLight->SetVisibility(bLit);
}

void ANightExplosive::SetMounted(bool bMounted)
{
	SetActorHiddenInGame(!bMounted);

	SetLit(bMounted);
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

	// The lever goes down and stays there, whatever happens to the drums.
	const bool bTriggered = bSpent || FuseLeft >= 0.0f;

	if (bTriggered && Thrown < 1.0f)
	{
		Thrown = FMath::Min(1.0f, Thrown + DeltaSeconds / LeverSeconds);

		Lever->SetRelativeRotation(FRotator(LeverThrow * Thrown, 0.0f, 0.0f));
	}

	if (bSpent || FuseLeft < 0.0f)
	{
		return;
	}

	FuseLeft -= DeltaSeconds;

	if (FuseLeft < 0.0f)
	{
		Explode();
	}
	else
	{
		SetLit(FMath::Fmod(FuseLeft, BlinkSeconds * 2.0f) > BlinkSeconds);
	}
}

ENightBlast ANightExplosive::WouldDo(const UNightSurvivorComponent& Person) const
{
	if (!Person.IsAlive())
	{
		return ENightBlast::None;
	}

	const ANightGameMode* Mode = ANightGameMode::Get(this);

	const FVector Body = Person.GetBody()->GetActorLocation();

	// Low cover hides the body, and leaves the head out.
	const bool bWall = !Mode->HasLineOfFire(GetCentre(), Body) && !Mode->HasLineOfFire(GetCentre(), Person.GetEye());

	return NightRules::BlastAt(FVector::Dist(GetCentre(), Body), bWall, Config->ExplosiveKillRadius, Config->ExplosiveDownRadius);
}

bool ANightExplosive::IsAnybodyNear() const
{
	return ANightGameMode::Get(this)->GetSurvivors().ContainsByPredicate([this](const UNightSurvivorComponent* Person) { return WouldDo(*Person) != ENightBlast::None; });
}

void ANightExplosive::Explode()
{
	bSpent = true;

	const ANightGameMode* Mode = ANightGameMode::Get(this);

	const FVector Centre = GetCentre();

	int32 Hit = 0;

	for (UNightSurvivorComponent* Person : TArray<TObjectPtr<UNightSurvivorComponent>>(Mode->GetSurvivors()))
	{
		Person->TakeBlast(WouldDo(*Person));
	}

	// The shelter's own boards are never hurt by it.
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

		const FVector Away = Zombie->GetActorLocation() - Centre;

		Zombie->TakeRawDamage(Config->ExplosiveDamage * Share, TEXT("Explosive"), Away);
		Zombie->Daze(Away);
	}

	UE_LOG(LogNevergone, Log, TEXT("[NightExplosive] %s went off on %d zombies"), *GetNameSafe(this), Hit);

	NightAudio::Play(this, Config, TEXT("Explosion"), Centre, 2.0f);

	NightEffects::Explosion(*this, *Config, Centre, Config->ExplosiveRadius);

	for (int32 Index = 0; Index < DrumCount; ++Index)
	{
		Barrels[Index]->SetVisibility(false);
		Husks[Index]->SetVisibility(true);
	}

	Lid->SetVisibility(true);
	Pack->SetVisibility(false);
	PackLamp->SetVisibility(false);

	SetLit(false);
}

// --- Turret ---

ANightTurret::ANightTurret()
{
	PrimaryActorTick.bCanEverTick = true;

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	Tripod = MakePart(this, TEXT("Tripod"), GetRootComponent(), nullptr);

	Yoke = MakePart(this, TEXT("Yoke"), GetRootComponent(), nullptr);
	Yoke->SetRelativeLocation(FVector(0.0f, 0.0f, 138.0f));

	Gun = MakePart(this, TEXT("Gun"), Yoke, nullptr);

	Barrel = MakePart(this, TEXT("Barrel"), Gun, nullptr);

	Lens = CreateDefaultSubobject<UCameraComponent>(TEXT("Lens"));
	Lens->SetupAttachment(GetRootComponent());
}

void ANightTurret::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// In the editor nobody calls Setup.
	if (const UNightConfig* Default = Config ? Config.Get() : UNightConfig::DefaultAsset().LoadSynchronous())
	{
		Dress(*Default);
	}
}

void ANightTurret::Dress(const UNightConfig& From)
{
	Tripod->SetStaticMesh(From.Mesh(TEXT("Turret_Base")));
	Yoke->SetStaticMesh(From.Mesh(TEXT("Turret_Yoke")));
	Gun->SetStaticMesh(From.Mesh(TEXT("Turret_Gun")));
	Barrel->SetStaticMesh(From.Mesh(TEXT("Turret_Barrel")));
}

void ANightTurret::Setup(const UNightConfig* InConfig)
{
	Config = InConfig;

	Belt = Config->TurretBelt;

	Dress(*Config);

	BarrelMaterial = Barrel->CreateDynamicMaterialInstance(0);
}

bool ANightTurret::Mount(UNightSurvivorComponent* Who)
{
	if (Gunner)
	{
		return false;
	}

	Gunner = Who;

	Lens->SetFieldOfView(Config->TurretFov);

	return true;
}

void ANightTurret::Dismount()
{
	Gunner = nullptr;
}

bool ANightTurret::SpendRound(float HeatClimb)
{
	if (Belt <= 0 || bOverheated)
	{
		return false;
	}

	--Belt;

	Kick = 1.0f;

	NightEffects::Eject(*this, Config->FixedGun->Case, Gun->GetSocketTransform(TEXT("Eject")));

	// After a pause the time since the last shot says nothing about the cadence.
	const float Cadence = 1.0f / Config->FixedGun->Spec.ShotsPerSecond;

	const double Now = GetWorld()->GetTimeSeconds();

	const float Since = LastShot < 0.0 || Now - LastShot > Cadence * 2.0f ? Cadence : float(Now - LastShot);

	LastShot = Now;

	Heat += NightRules::TurretShotHeat(Config->TurretHeatPerShot, Config->TurretCoolPerSecond, Since, HeatClimb);

	if (Heat >= 1.0f)
	{
		Heat = 1.0f;

		bOverheated = true;

		NightAudio::Play(this, Config, TEXT("Overheat"), GetMuzzle(), 1.0f);
	}

	return true;
}

FRotator ANightTurret::ClampView(const FRotator& View) const
{
	const double Base = GetActorRotation().Yaw;

	return FRotator(FMath::Clamp(FRotator::NormalizeAxis(View.Pitch), Config->TurretLowest, Config->TurretHighest),
		Base + FMath::Clamp(FMath::FindDeltaAngleDegrees(Base, View.Yaw), -Config->TurretHalfArc, Config->TurretHalfArc), 0.0);
}

FVector ANightTurret::ClampAim(const FVector& Direction) const
{
	return ClampView(Direction.Rotation()).Vector();
}

void ANightTurret::SetLens(const FRotator& View, bool bAiming, float DeltaTime)
{
	const FRotator Way = ClampView(View);

	Lens->SetWorldLocationAndRotation(Yoke->GetComponentLocation() + Way.RotateVector(Config->TurretLens), Way);

	Lens->SetFieldOfView(FMath::FInterpTo(Lens->FieldOfView, bAiming ? Config->TurretAimFov : Config->TurretFov, DeltaTime, 12.0f));
}

void ANightTurret::PointAtSpot(const FVector& Point)
{
	PointAt(Point - Yoke->GetComponentLocation());
}

bool ANightTurret::Covers(const FVector& Point) const
{
	const float Yaw = (Point - GetActorLocation()).Rotation().Yaw;

	return FMath::Abs(FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw, Yaw)) < Config->TurretHalfArc;
}

void ANightTurret::PointAt(const FVector& Direction)
{
	const FRotator Aim = GetActorTransform().InverseTransformVectorNoScale(ClampAim(Direction)).Rotation();

	Yoke->SetRelativeRotation(FRotator(0.0f, Aim.Yaw, 0.0f));

	Gun->SetRelativeRotation(FRotator(Aim.Pitch, 0.0f, 0.0f));
}

FVector ANightTurret::GetMuzzle() const
{
	return Gun->GetSocketLocation(TEXT("Muzzle"));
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

	Kick = FMath::Max(0.0f, Kick - DeltaSeconds / BarrelRecoilSeconds);

	Barrel->SetRelativeLocation(FVector(-BarrelRecoil * Kick, 0.0f, 0.0f));

	if (BarrelMaterial)
	{
		BarrelMaterial->SetScalarParameterValue(TEXT("Glow"), GlowPeak * FMath::Square(FMath::Clamp((Heat - GlowFrom) / (1.0f - GlowFrom), 0.0f, 1.0f)));
	}
}
