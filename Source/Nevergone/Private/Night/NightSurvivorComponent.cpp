// Copyright Xyzto Works

#include "Night/NightSurvivorComponent.h"

#include "ActorComponents/ExplorationModeComponent.h"
#include "Characters/CharacterBase.h"
#include "Night/NightAnim.h"
#include "Night/NightAudio.h"
#include "Night/NightBarrier.h"
#include "Night/NightConfig.h"
#include "Night/NightDefences.h"
#include "Night/NightEffects.h"
#include "Night/NightGameMode.h"
#include "Night/NightPlayerController.h"
#include "Night/NightRules.h"
#include "Night/NightShelter.h"
#include "Night/NightZombie.h"
#include "Nevergone.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"

namespace
{
	// Share of the walk left while aiming.
	constexpr float AimPace = 0.62f;

	// How far the shotgun's pump slides.
	constexpr float PumpStroke = 6.5f;

	// The same for the pistol's slide.
	constexpr float SlideStroke = 3.2f;

	// The way the magazine leaves the grip, and how far until it is all out.
	const FVector MagazineWay(-0.26f, 0.0f, -0.97f);

	constexpr float MagazineStroke = 13.0f;

	const FName HandBone(TEXT("hand_r"));
}

UNightSurvivorComponent::UNightSurvivorComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

ACharacterBase* UNightSurvivorComponent::GetBody() const
{
	return Cast<ACharacterBase>(GetOwner());
}

UNightSurvivorAnimInstance* UNightSurvivorComponent::GetAnim() const
{
	const ACharacterBase* Body = GetBody();

	return Body ? Cast<UNightSurvivorAnimInstance>(Body->GetMesh()->GetAnimInstance()) : nullptr;
}

void UNightSurvivorComponent::Setup(ANightGameMode* InMode, const FNightPerson& InWho)
{
	Mode = InMode;
	Config = Mode->GetConfig();
	Who = InWho;
	bBitten = Who.bBitten;

	ACharacterBase* Body = GetBody();

	check(Body);

	Exploration = Body->FindComponentByClass<UExplorationModeComponent>();

	if (Exploration)
	{
		Exploration->SetMaxStamina(GetProfileSpec().Stamina);
	}

	Body->EnableExplorationMode();

	UCharacterMovementComponent* Movement = Body->GetCharacterMovement();

	// An ally walks by plain movement input, with nobody possessing it.
	Movement->bRunPhysicsWithNoController = true;

	// Only a possessed body gets one by itself.
	Movement->SetDefaultMovementMode();

	USkeletalMeshComponent* Skin = Body->GetMesh();

	if (USkeletalMesh* Mesh = GetProfileSpec().Mesh)
	{
		Skin->SetSkeletalMesh(Mesh);
	}

	if (Config->SurvivorAnim)
	{
		Skin->SetAnimInstanceClass(Config->SurvivorAnim);
	}

	Loaded[static_cast<int32>(ENightWeapon::Pistol)] = Config->Pistol.Magazine;

	// The shotgun starts loaded out of the same depot as every other shell.
	Loaded[static_cast<int32>(ENightWeapon::Shotgun)] = !Who.bShotgun ? 0 : Mode->TakeShells(NightRules::RoundsToLoad(Config->Shotgun, 0, Mode->GetShells()));

	BuildWeapons();
}

void UNightSurvivorComponent::BuildWeapons()
{
	USkeletalMeshComponent* Skin = GetBody()->GetMesh();

	AActor* Owner = GetOwner();

	auto MakeRoot = [&](const TCHAR* Name)
	{
		USceneComponent* Root = NewObject<USceneComponent>(Owner, Name);

		Root->SetupAttachment(Skin, HandBone);
		Root->RegisterComponent();

		return Root;
	};

	auto AddPart = [&](USceneComponent* Root, FName Mesh, const FTransform& Where)
	{
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(Owner);

		Part->SetupAttachment(Root);
		// In this order: see ANightBurst::AddBit.
		Part->SetCanEverAffectNavigation(false);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetStaticMesh(Config->Mesh(Mesh));
		Part->SetRelativeTransform(Where);

		Part->RegisterComponent();

		return Part;
	};

	// Inside a weapon's root the barrel runs along +X and up is +Z.
	const FVector Palm(-9.0f, 3.0f, 0.0f);

	PistolRoot = MakeRoot(TEXT("NightPistol"));
	// Measured on the aiming poses, so that there the barrel looks ahead.
	PistolRoot->SetRelativeTransform(FTransform(FRotator(5.0f, 168.0f, -3.0f), Palm));

	// Made for this root, like the shotgun's: the origin is the palm.
	PistolBody = AddPart(PistolRoot, TEXT("Pistol"), FTransform::Identity);
	PistolSlide = AddPart(PistolRoot, TEXT("Pistol_Slide"), FTransform::Identity);
	PistolMagazine = AddPart(PistolRoot, TEXT("Pistol_Magazine"), FTransform::Identity);

	ShotgunRoot = MakeRoot(TEXT("NightShotgun"));
	ShotgunRoot->SetRelativeTransform(FTransform(FRotator(2.0f, 159.0f, 9.0f), Palm));

	ShotgunBody = AddPart(ShotgunRoot, TEXT("Shotgun"), FTransform::Identity);
	ShotgunPump = AddPart(ShotgunRoot, TEXT("Shotgun_Pump"), FTransform::Identity);

	// The excursion's own flashlight is made for the dark of a corridor: here
	// it burnt whoever came to the boards white.
	TInlineComponentArray<USpotLightComponent*> Lights(Owner);

	for (USpotLightComponent* Light : Lights)
	{
		Light->SetIntensity(0.0f);
	}

	Torch = NewObject<USpotLightComponent>(Owner, TEXT("NightTorch"));
	Torch->SetupAttachment(Skin);
	// Even over the distance: a real lamp would burn out whoever is close.
	Torch->SetIntensityUnits(ELightUnits::Unitless);
	Torch->SetUseInverseSquaredFalloff(false);
	Torch->SetLightFalloffExponent(1.5f);
	Torch->SetIntensity(1.0f);
	Torch->SetAttenuationRadius(3200.0f);
	Torch->SetInnerConeAngle(9.0f);
	Torch->SetOuterConeAngle(24.0f);
	Torch->SetLightColor(FLinearColor(0.9f, 0.95f, 1.0f));
	Torch->SetUsingAbsoluteLocation(true);
	Torch->SetUsingAbsoluteRotation(true);
	Torch->SetCastShadows(false);
	Torch->RegisterComponent();
}

// ---------------------------------------------------------------------------
// Commands
// ---------------------------------------------------------------------------

void UNightSurvivorComponent::SetTrigger(bool bHeld)
{
	if (!bHeld)
	{
		bTriggerFresh = true;
	}

	bTrigger = bHeld;
}

void UNightSurvivorComponent::SetAimRay(const FVector& Origin, const FVector& Direction)
{
	AimOrigin = Origin;
	AimDirection = Direction.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
}

ENightWeapon UNightSurvivorComponent::GetWeapon() const
{
	return Mounted ? ENightWeapon::Turret : Carried;
}

void UNightSurvivorComponent::CancelReload()
{
	ReloadLeft = 0.0f;
}

void UNightSurvivorComponent::SelectWeapon(ENightWeapon Weapon)
{
	if (Weapon == Carried || Weapon == ENightWeapon::Turret || !CanAct() || Mounted || (Weapon == ENightWeapon::Shotgun && !Who.bShotgun))
	{
		return;
	}

	CancelReload();

	Carried = Weapon;

	// Time to bring it up.
	Cadence.Hold(0.35f);

	NightAudio::Play(this, Config, TEXT("WeaponSwap"), GetFeet(), 0.6f, 1.0f, GetOwner());
}

void UNightSurvivorComponent::SetShotgun(bool bHas)
{
	Who.bShotgun = bHas;

	if (!bHas)
	{
		SelectWeapon(ENightWeapon::Pistol);
	}
}

bool UNightSurvivorComponent::UpdateTurning(float DeltaTime)
{
	const bool bFirstSign = TurnTime <= 0.0f;

	TurnTime += DeltaTime;

	if (bFirstSign)
	{
		UE_LOG(LogNevergone, Log, TEXT("[NightSurvivorComponent] %s begins to turn"), *GetNameSafe(GetOwner()));

		Dismount();
		CancelReload();
		ReleaseCommands();

		GetBody()->GetCharacterMovement()->StopMovementImmediately();

		// Out of the player's hands, as in a grab.
		Mode->NotifyHelpless(this);
	}
	NextGroan -= DeltaTime;

	if (NextGroan <= 0.0f)
	{
		// Closer together as it goes.
		NextGroan = FMath::Lerp(1.6f, 0.7f, FMath::Clamp(TurnTime / Config->TurnWarning, 0.0f, 1.0f));

		NightAudio::Play(this, Config, TEXT("ZombieVoice"), GetEye(), 1.2f, 1.25f, GetOwner());
	}

	if (TurnTime < Config->TurnWarning || IsGrabbed())
	{
		return false;
	}

	bTurned = true;

	UE_LOG(LogNevergone, Log, TEXT("[NightSurvivorComponent] %s turned"), *GetNameSafe(GetOwner()));

	Dismount();
	Die();

	return true;
}

void UNightSurvivorComponent::SwapWeapon()
{
	SelectWeapon(Carried == ENightWeapon::Pistol ? ENightWeapon::Shotgun : ENightWeapon::Pistol);
}

void UNightSurvivorComponent::Reload()
{
	const ENightWeapon Weapon = GetWeapon();

	if (Weapon == ENightWeapon::Turret || IsReloading() || !CanAct() || IsRepairing())
	{
		return;
	}

	const FNightWeaponSpec& Spec = Config->GetWeapon(Weapon);

	if (NightRules::RoundsToLoad(Spec, GetLoaded(), Mode->GetShells()) <= 0)
	{
		return;
	}

	ReloadLeft = Spec.ReloadSeconds / GetProfileSpec().ReloadSpeed;
	ReloadTime = ReloadLeft;

	if (UNightSurvivorAnimInstance* Anim = GetAnim())
	{
		const bool bShotgun = Weapon == ENightWeapon::Shotgun;

		if (UAnimSequence* Sequence = Config->Anim(bShotgun ? TEXT("ReloadShotgun") : TEXT("ReloadPistol")))
		{
			Anim->PlayUpper(Sequence, false, Sequence->GetPlayLength() / ReloadLeft, true);
		}
	}

	NightAudio::Play(this, Config, Weapon == ENightWeapon::Shotgun ? TEXT("ShotgunReload") : TEXT("PistolReload"), GetFeet(), 0.7f, 1.0f, GetOwner());
}

bool UNightSurvivorComponent::Interact()
{
	if (!CanAct())
	{
		return false;
	}

	if (Mounted)
	{
		Dismount();

		return true;
	}

	if (ANightTurret* Gun = Mode->FindTurretInReach(GetFeet()); Gun && Gun->Mount(this))
	{
		CancelReload();

		Mounted = Gun;

		return true;
	}

	if (ANightExplosive* Charge = Mode->FindDetonatorInReach(GetFeet()))
	{
		return Charge->Trigger();
	}

	if (Mode->CanTakeSafeguard(*this))
	{
		Mode->UseSafeguard();

		SetSafeguard(true);
		bTookSafeguard = true;

		NightAudio::Play(this, Config, TEXT("WeaponSwap"), GetFeet(), 0.7f, 0.8f, GetOwner());
		return true;
	}

	return false;
}

void UNightSurvivorComponent::SetUnseen(bool bUnseen)
{
	USkeletalMeshComponent* Skin = GetBody()->GetMesh();

	Skin->SetCastHiddenShadow(true);

	// Only the skin: the weapons are away already, each by its own flag.
	Skin->SetHiddenInGame(bUnseen);
}

void UNightSurvivorComponent::Dismount()
{
	SetUnseen(false);

	if (Mounted)
	{
		Mounted->Dismount();

		Mounted = nullptr;
	}
}

void UNightSurvivorComponent::ReleaseCommands()
{
	SetTrigger(false);

	bAiming = false;
	bWantsRepair = false;
	ExtraSpread = 0.0f;
}

// ---------------------------------------------------------------------------
// State
// ---------------------------------------------------------------------------

FVector UNightSurvivorComponent::GetFeet() const
{
	const ACharacterBase* Body = GetBody();

	return Body->GetActorLocation() - FVector(0.0f, 0.0f, Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
}

FVector UNightSurvivorComponent::GetEye() const
{
	return GetFeet() + FVector(0.0f, 0.0f, GetBody()->bIsCrouched ? 100.0f : 160.0f);
}

FVector UNightSurvivorComponent::GetMuzzle() const
{
	if (Mounted)
	{
		return Mounted->GetMuzzle();
	}

	return GetEye() + FVector(0.0f, 0.0f, -14.0f) + AimDirection * 62.0f + FVector::CrossProduct(FVector::UpVector, AimDirection) * 14.0f;
}

float UNightSurvivorComponent::GetRepairShare() const
{
	return RepairTarget ? FMath::Clamp(RepairTime * GetProfileSpec().RepairSpeed / RepairTarget->GetRepairSeconds(), 0.0f, 1.0f) : 0.0f;
}

bool UNightSurvivorComponent::WasJustFired(float Within) const
{
	return SinceShot < Within;
}

ANightBarrier* UNightSurvivorComponent::FindRepairable() const
{
	ANightBarrier* Best = nullptr;

	float BestDistance = Config->RepairReach;

	auto Consider = [&](const TArray<TObjectPtr<ANightBarrier>>& Barriers)
	{
		for (ANightBarrier* Barrier : Barriers)
		{
			const float Distance = Barrier->DistanceTo(GetFeet());

			if (Barrier->CanBeRepaired() && Distance < BestDistance)
			{
				Best = Barrier;
				BestDistance = Distance;
			}
		}
	};

	Consider(Mode->GetPerimeter());
	Consider(Mode->GetPostBarriers());

	return Best;
}

// ---------------------------------------------------------------------------
// Tick
// ---------------------------------------------------------------------------

void UNightSurvivorComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!Mode || !GetBody())
	{
		return;
	}

	Cadence.Advance(DeltaTime, bTrigger);
	ImmuneLeft = FMath::Max(0.0f, ImmuneLeft - DeltaTime);
	SinceShot += DeltaTime;

	UpdatePump(DeltaTime);

	UpdatePistol(DeltaTime);

	UpdateGrab(DeltaTime);
	UpdateDown(DeltaTime);

	if (CanAct() && !Mode->IsOver())
	{
		UpdateReload(DeltaTime);

		UpdateRepair(DeltaTime);

		LoadIfEmpty();

		// More than once in a frame longer than the time between shots.
		while (bTrigger && !IsRepairing() && !IsReloading() && Cadence.IsReady() && (bTriggerFresh || Config->GetWeapon(GetWeapon()).bAutomatic))
		{
			TryFire();
		}
	}
	else
	{
		RepairTarget = nullptr;
	}

	UpdateBody(DeltaTime);
}

bool UNightSurvivorComponent::TryFire()
{
	const ENightWeapon Weapon = GetWeapon();

	const FNightWeaponSpec& Spec = Config->GetWeapon(Weapon);

	bTriggerFresh = false;

	if (Mounted)
	{
		if (!Mounted->SpendRound(GetProfileSpec().TurretHeatClimb))
		{
			Cadence.Hold(0.2f);

			NightAudio::Play(this, Config, TEXT("DryFire"), GetFeet(), 0.6f, 1.0f, GetOwner());

			return false;
		}
	}
	else if (GetLoaded() <= 0)
	{
		NightAudio::Play(this, Config, TEXT("DryFire"), GetFeet(), 0.6f, 1.0f, GetOwner());

		Cadence.Hold(0.25f);

		Reload();

		return false;
	}
	else
	{
		--Loaded[static_cast<int32>(Weapon)];
	}

	Cadence.Fired(1.0f / Spec.ShotsPerSecond);
	SinceShot = 0.0f;

	float Spread = (bAiming ? Spec.AimSpread : Spec.HipSpread);

	if (Mounted)
	{
		Spread *= GetProfileSpec().TurretSpreadScale;

		AimDirection = Mounted->ClampAim(AimDirection);
	}

	for (int32 Pellet = 0; Pellet < Spec.Pellets; ++Pellet)
	{
		// The ally's own error moves the whole shot, not each pellet.
		static thread_local FVector Shifted;

		if (Pellet == 0)
		{
			Shifted = ExtraSpread > 0.0f ? Mode->GetRandom().VRandCone(AimDirection, FMath::DegreesToRadians(ExtraSpread)) : AimDirection;
		}

		const FVector Direction = Mode->GetRandom().VRandCone(Shifted, FMath::DegreesToRadians(Spread));

		Mode->FireRay(AimOrigin, Direction, GetMuzzle(), Weapon, Pellet == 0, this);
	}

	if (Weapon == ENightWeapon::Shotgun)
	{
		SincePump = 0.0f;

		bShellInside = true;
	}
	else if (Weapon == ENightWeapon::Pistol)
	{
		SinceSlide = 0.0f;

		bCaseInside = true;
	}

	// The flash comes out of the barrel one sees; what is hit does not change.
	NightEffects::Muzzle(*GetOwner(), *Config, Weapon == ENightWeapon::Shotgun ? ShotgunBody->GetSocketLocation(TEXT("Muzzle"))
		: Weapon == ENightWeapon::Pistol ? PistolBody->GetSocketLocation(TEXT("Muzzle")) : GetMuzzle(), AimDirection, Weapon);

	NightAudio::Play(this, Config, Weapon == ENightWeapon::Shotgun ? TEXT("ShotgunFire") : Weapon == ENightWeapon::Turret ? TEXT("TurretFire") : TEXT("PistolFire"),
		GetMuzzle(), 1.0f, FMath::FRandRange(0.95f, 1.05f), GetOwner());

	if (UNightSurvivorAnimInstance* Anim = GetAnim(); Anim && !Mounted)
	{
		const bool bShotgun = Weapon == ENightWeapon::Shotgun;

		Anim->PlayUpper(Config->Anim(bShotgun ? TEXT("FireShotgun") : TEXT("FirePistol")), false, bShotgun ? 1.3f : 1.6f, true);
	}

	if (ANightPlayerController* Player = Cast<ANightPlayerController>(GetBody()->GetController()))
	{
		const float Kick = Spec.Recoil * GetProfileSpec().RecoilScale;

		Player->KickView(FMath::FRandRange(-0.35f, 0.35f) * Kick, Kick);
	}

	return true;
}

void UNightSurvivorComponent::UpdatePump(float DeltaTime)
{
	SincePump += DeltaTime;

	const float Share = SincePump * Config->GetWeapon(ENightWeapon::Shotgun).ShotsPerSecond;

	ShotgunPump->SetRelativeLocation(FVector(-PumpStroke * NightRules::PumpTravel(Share), 0.0f, 0.0f));

	if (bShellInside && Share >= NightRules::PumpBack)
	{
		bShellInside = false;

		NightEffects::Eject(*GetOwner(), *Config, TEXT("Shotgun_Shell"), ShotgunBody->GetSocketTransform(TEXT("Eject")));
	}
}

void UNightSurvivorComponent::UpdatePistol(float DeltaTime)
{
	SinceSlide += DeltaTime;

	const float Share = SinceSlide * Config->GetWeapon(ENightWeapon::Pistol).ShotsPerSecond;

	PistolSlide->SetRelativeLocation(FVector(-SlideStroke * NightRules::SlideTravel(Share), 0.0f, 0.0f));

	if (bCaseInside && Share >= NightRules::SlideBack)
	{
		bCaseInside = false;

		// The socket says where; the case always leaves to the right.
		NightEffects::Eject(*GetOwner(), *Config, TEXT("Pistol_Casing"), FTransform(
			FRotationMatrix::MakeFromXZ(PistolRoot->GetRightVector(), PistolRoot->GetUpVector()).ToQuat(), PistolBody->GetSocketLocation(TEXT("Eject"))));
	}

	// Cancelled or done, it is where it belongs.
	const bool bChanging = IsReloading() && Carried == ENightWeapon::Pistol && !Mode->IsOver();

	const float Out = bChanging ? NightRules::MagazineTravel(1.0f - ReloadLeft / ReloadTime) : 0.0f;

	PistolMagazine->SetRelativeLocation(MagazineWay * MagazineStroke * Out);

	// Hidden by its own flag: the root's visibility says whether the pistol is in the hand.
	PistolMagazine->SetHiddenInGame(Out >= 1.0f);
}

void UNightSurvivorComponent::UpdateReload(float DeltaTime)
{
	if (ReloadLeft <= 0.0f)
	{
		return;
	}

	ReloadLeft -= DeltaTime;

	if (ReloadLeft > 0.0f)
	{
		return;
	}

	ReloadLeft = 0.0f;

	const FNightWeaponSpec& Spec = Config->GetWeapon(Carried);

	int32& Rounds = Loaded[static_cast<int32>(Carried)];

	const int32 Wanted = NightRules::RoundsToLoad(Spec, Rounds, Mode->GetShells());

	Rounds += Spec.bInfiniteAmmo ? Wanted : Mode->TakeShells(Wanted);
}

void UNightSurvivorComponent::LoadIfEmpty()
{
	// Once the last shot, or the draw, is over. Reload says no to the rest.
	if (Mounted || bHandsEmpty || !Cadence.IsReady())
	{
		return;
	}

	const int32 Kept = GetBody()->IsPlayerControlled() ? 0 : Config->AllyShellReserve;

	if (NightRules::ShouldLoadItself(Config->GetWeapon(Carried), GetLoaded(), Mode->GetShells(), Kept))
	{
		Reload();
	}
}

void UNightSurvivorComponent::UpdateRepair(float DeltaTime)
{
	ANightBarrier* Target = bWantsRepair && !Mounted ? FindRepairable() : nullptr;

	if (Target && Mode->GetMaterial() < Target->GetRepairMaterial())
	{
		Target = nullptr;
	}

	if (Target != RepairTarget)
	{
		RepairTarget = Target;
		RepairTime = 0.0f;
		NextHammer = 0.0f;

		if (Target)
		{
			// Hands on the boards: no shooting, and the reload starts over.
			CancelReload();
		}
	}

	if (!RepairTarget)
	{
		return;
	}

	RepairTime += DeltaTime;

	NextHammer -= DeltaTime;

	if (NextHammer <= 0.0f)
	{
		NextHammer = 0.55f;

		NightAudio::Play(this, Config, TEXT("Hammer"), RepairTarget->GetActorLocation(), 0.8f, FMath::FRandRange(0.9f, 1.1f), GetOwner());
	}

	if (GetRepairShare() >= 1.0f)
	{
		RepairTime = 0.0f;

		const int32 Cost = RepairTarget->GetRepairMaterial();

		if (RepairTarget->Repair())
		{
			Mode->SpendMaterial(Cost);
		}
	}
}

// ---------------------------------------------------------------------------
// Grab
// ---------------------------------------------------------------------------

bool UNightSurvivorComponent::TryBeginGrab(ANightZombie* Zombie)
{
	if (!CanAct() || ImmuneLeft > 0.0f || !Zombie)
	{
		return false;
	}

	Dismount();

	CancelReload();

	ReleaseCommands();

	Grabber = Zombie;
	GrabLeft = Config->GrabWindow;

	Mode->GetReport().Grabs++;

	UE_LOG(LogNevergone, Log, TEXT("[NightSurvivorComponent] %s grabbed by %s"), *GetNameSafe(GetOwner()), *GetNameSafe(Zombie));

	if (Who.bSafeguard)
	{
		Who.bSafeguard = false;

		NightAudio::Play(this, Config, TEXT("SafeguardBreak"), GetEye(), 1.3f, 1.0f, GetOwner());

		EndGrab(ENightGrabEnd::Safeguard);

		return true;
	}

	GetBody()->GetCharacterMovement()->StopMovementImmediately();
	GetBody()->GetCharacterMovement()->DisableMovement();

	NightAudio::Play(this, Config, TEXT("VictimScream"), GetEye(), 2.0f, 1.0f, GetOwner());
	NightAudio::Play(this, Config, TEXT("GrabSnarl"), GetEye(), 1.2f, 1.0f, Zombie);

	Mode->NotifyHelpless(this);

	return true;
}

void UNightSurvivorComponent::UpdateGrab(float DeltaTime)
{
	if (!IsGrabbed())
	{
		return;
	}

	GrabLeft -= DeltaTime;

	if (GrabLeft > 0.0f)
	{
		return;
	}

	EndGrab(NightRules::UnansweredGrab(Mode->GetRandom().FRand(), bBitten ? Config->GrabDeathChanceInfected : Config->GrabDeathChance));
}

void UNightSurvivorComponent::EndGrab(ENightGrabEnd End)
{
	if (!Grabber)
	{
		return;
	}

	ANightZombie* Zombie = Grabber;

	Grabber = nullptr;
	GrabLeft = 0.0f;
	ImmuneLeft = Config->GrabImmunity;

	FNightReport& Report = Mode->GetReport();

	UE_LOG(LogNevergone, Log, TEXT("[NightSurvivorComponent] %s grab ended: %s"), *GetNameSafe(GetOwner()),
		*UEnum::GetValueAsString(End));

	switch (End)
	{
		case ENightGrabEnd::Safeguard:
			Report.SafeguardsUsed++;
			break;

		case ENightGrabEnd::Rescued:
			Report.Rescues++;
			break;

		case ENightGrabEnd::Bitten:
			Report.Bites++;
			bBitten = true;
			NightAudio::Play(this, Config, TEXT("Bite"), GetEye(), 1.5f, 1.0f, Zombie);
			break;

		case ENightGrabEnd::Killed:
			NightAudio::Play(this, Config, TEXT("Bite"), GetEye(), 1.5f, 0.8f, Zombie);
			break;
	}

	GetBody()->GetCharacterMovement()->SetMovementMode(MOVE_Walking);

	if (End == ENightGrabEnd::Killed)
	{
		Die();
	}

	// Dead already when it was a rescue.
	Zombie->ReleaseGrab(End);

	Mode->NotifyGrabEnded(this, End);
}

void UNightSurvivorComponent::TakeBlow(const ANightZombie& From)
{
	// Whoever is held is under somebody else already.
	if (bDead || IsGrabbed())
	{
		return;
	}

	const bool bWasDown = IsDown();

	UE_LOG(LogNevergone, Log, TEXT("[NightSurvivorComponent] %s %s %s"), *GetNameSafe(GetOwner()), bWasDown ? TEXT("killed on the ground by") : TEXT("knocked down by"),
		*GetNameSafe(&From));

	NightAudio::Play(this, Config, TEXT("Bite"), GetEye(), 1.5f, 0.6f, GetOwner());

	if (bWasDown)
	{
		DownLeft = 0.0f;

		Die();

		Mode->NotifyGrabEnded(this, ENightGrabEnd::Killed);
		return;
	}

	GoDown(Config->DownSeconds);
}

void UNightSurvivorComponent::TakeBlast(ENightBlast Blast)
{
	// Whoever is held is on the ground already, under somebody else.
	if (bDead || Blast == ENightBlast::None || (Blast == ENightBlast::Down && IsGrabbed()))
	{
		return;
	}

	UE_LOG(LogNevergone, Log, TEXT("[NightSurvivorComponent] %s %s by a charge"), *GetNameSafe(GetOwner()), Blast == ENightBlast::Killed ? TEXT("killed") : TEXT("knocked down"));

	if (Blast == ENightBlast::Down)
	{
		GoDown(Config->ExplosiveDownSeconds);
		return;
	}

	DownLeft = 0.0f;

	if (IsGrabbed())
	{
		EndGrab(ENightGrabEnd::Killed);
		return;
	}

	Dismount();
	CancelReload();
	ReleaseCommands();
	Die();

	Mode->NotifyGrabEnded(this, ENightGrabEnd::Killed);
}

void UNightSurvivorComponent::GoDown(float Seconds)
{
	Dismount();
	CancelReload();
	ReleaseCommands();

	DownLeft = FMath::Max(DownLeft, Seconds);

	Mode->GetReport().Downs++;

	GetBody()->GetCharacterMovement()->StopMovementImmediately();
	GetBody()->GetCharacterMovement()->DisableMovement();

	NightAudio::Play(this, Config, TEXT("VictimScream"), GetEye(), 2.0f, 0.9f, GetOwner());

	Mode->NotifyHelpless(this);
}

void UNightSurvivorComponent::UpdateDown(float DeltaTime)
{
	if (!IsDown())
	{
		return;
	}

	DownLeft -= DeltaTime;

	if (DownLeft <= 0.0f)
	{
		DownLeft = 0.0f;

		GetBody()->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	}
}

void UNightSurvivorComponent::Die()
{
	bDead = true;

	Mode->GetReport().Deaths++;

	ACharacterBase* Body = GetBody();

	Body->GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->GetCharacterMovement()->DisableMovement();

	if (UNightSurvivorAnimInstance* Anim = GetAnim())
	{
		Anim->SetUpper(false);
		Anim->PlayFull(Config->Anim(TEXT("Death")), false);
	}

	PistolRoot->SetVisibility(false, true);
	ShotgunRoot->SetVisibility(false, true);
	Torch->SetVisibility(false);

	NightAudio::Play(this, Config, TEXT("VictimDeath"), GetEye(), 1.3f, 1.0f, GetOwner());
}

// ---------------------------------------------------------------------------
// Body
// ---------------------------------------------------------------------------

void UNightSurvivorComponent::UpdateBody(float DeltaTime)
{
	ACharacterBase* Body = GetBody();

	if (bDead)
	{
		return;
	}

	UCharacterMovementComponent* Movement = Body->GetCharacterMovement();

	// The exploration writes its own speed when a sprint starts or ends;
	// whatever is there that this did not write is the new base.
	if (!FMath::IsNearlyEqual(Movement->MaxWalkSpeed, AppliedSpeed))
	{
		BaseSpeed = Movement->MaxWalkSpeed;
	}

	AppliedSpeed = BaseSpeed * GetProfileSpec().MoveSpeed * (bAiming ? AimPace : 1.0f);

	Movement->MaxWalkSpeed = AppliedSpeed;

	const bool bPlayer = Body->IsPlayerControlled();

	const bool bArmed = !IsRepairing() && !IsGrabbed() && !IsDown() && !IsTurning();

	// The body turns with the view while the weapon is up.
	const bool bFacing = bPlayer && CanAct() && (bAiming || SinceShot < 1.2f || IsReloading() || Mounted);

	Body->SetFacingClaim(EFacingSource::Aim, bFacing);

	if (IsGrabbed())
	{
		Body->SetActorRotation((Grabber->GetFeet() - GetFeet()).GetSafeNormal2D().Rotation());
	}
	else if (IsRepairing())
	{
		const FVector ToBoards = (RepairTarget->GetActorLocation() - Body->GetActorLocation()).GetSafeNormal2D();

		Body->SetActorRotation(FMath::RInterpTo(Body->GetActorRotation(), ToBoards.Rotation(), DeltaTime, 10.0f));
	}

	const bool bShotgun = Carried == ENightWeapon::Shotgun;

	PistolRoot->SetVisibility(bArmed && !bHandsEmpty && !Mounted && !bShotgun, true);
	ShotgunRoot->SetVisibility(bArmed && !bHandsEmpty && !Mounted && bShotgun, true);

	// One torch follows the view of whoever is controlled; the others light
	// what they aim at only as far as their own hands.
	Torch->SetVisibility(!IsGrabbed() && !IsDown() && Mode->GetDawn() < 0.75f);
	Torch->SetIntensity(bPlayer ? 1.0f : 0.4f);
	Torch->SetWorldLocationAndRotation(GetEye() + Body->GetActorForwardVector() * 25.0f, AimDirection.Rotation());

	UNightSurvivorAnimInstance* Anim = GetAnim();

	if (!Anim)
	{
		return;
	}

	if (IsGrabbed() || IsTurning())
	{
		Anim->PlayFull(Config->Anim(TEXT("Struggle")), true, 1.6f);
		return;
	}

	if (IsDown())
	{
		Anim->SetUpper(false);
		Anim->PlayFull(Config->Anim(TEXT("Death")), false, 1.6f);
		return;
	}

	Anim->StopFull();

	const bool bSprinting = Exploration && Exploration->IsSprinting();

	// Hands at the sides, as in the excursion.
	if (bHandsEmpty)
	{
		Anim->SetUpper(false);

		return;
	}

	Anim->SetUpper(!bSprinting || IsReloading());

	if (IsRepairing())
	{
		Anim->PlayUpper(Config->Anim(TEXT("Hammering")), true, 0.7f);
		Anim->SetAim(0.0f, 0.0f);

		return;
	}

	const bool bRaised = bAiming || SinceShot < 0.9f || (!bPlayer && bTrigger) || Mounted;

	if (!IsReloading() && SinceShot > 0.3f)
	{
		Anim->PlayUpper(Config->Anim(bShotgun ? (bRaised ? TEXT("AimShotgun") : TEXT("HoldShotgun")) : (bRaised ? TEXT("AimPistol") : TEXT("HoldPistol"))), true, bShotgun || bRaised ? 1.0f : 0.0f);
	}

	Anim->SetAim(bRaised ? AimDirection.Rotation().Pitch : 0.0f, 0.0f);
}
