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
#include "Weapons/WeaponDefinition.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"

namespace
{
	// Share of the walk left while aiming.
	constexpr float AimPace = 0.62f;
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

	Weapons = NewObject<UWeaponComponent>(Body, TEXT("NightWeapons"));
	Weapons->RegisterComponent();
	Weapons->Setup(*this, *Skin, *Config);

	Weapons->Handling = { GetProfileSpec().ReloadSpeed, GetProfileSpec().RecoilScale, GetProfileSpec().TurretSpreadScale };

	Weapons->Give(*Config->Sidearm);

	// It starts loaded out of the same depot as every other round.
	if (const UWeaponDefinition* Second = GetSecondWeapon())
	{
		Weapons->Give(*Second);
	}

	BuildTorch();
}

void UNightSurvivorComponent::BuildTorch()
{
	AActor* Owner = GetOwner();

	// The excursion's own flashlight is made for the dark of a corridor: here
	// it burnt whoever came to the boards white.
	TInlineComponentArray<USpotLightComponent*> Lights(Owner);

	for (USpotLightComponent* Light : Lights)
	{
		Light->SetIntensity(0.0f);
	}

	Torch = NewObject<USpotLightComponent>(Owner, TEXT("NightTorch"));
	Torch->SetupAttachment(GetBody()->GetMesh());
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

void UNightSurvivorComponent::SelectWeapon(const UWeaponDefinition* Weapon)
{
	if (CanAct() && Weapons->Select(Weapon))
	{
		NightAudio::Play(this, Config, TEXT("WeaponSwap"), GetFeet(), 0.6f, 1.0f, GetOwner());
	}
}

const UWeaponDefinition* UNightSurvivorComponent::GetSecondWeapon() const
{
	const UWeaponDefinition* Weapon = Config->FindWeapon(Who.Weapon);

	return Weapon && Weapon != Config->Sidearm && Weapon->bByNight && !Weapon->bAtPost ? Weapon : nullptr;
}

void UNightSurvivorComponent::SetSecondWeapon(FName Weapon)
{
	if (Weapon == Who.Weapon)
	{
		return;
	}

	if (const UWeaponDefinition* Old = GetSecondWeapon())
	{
		Weapons->Remove(*Old);
	}

	Who.Weapon = Weapon;

	if (const UWeaponDefinition* New = GetSecondWeapon())
	{
		Weapons->Give(*New, false);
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
		Weapons->CancelReload();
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
	SelectWeapon(Weapons->GetNext());
}

void UNightSurvivorComponent::Reload()
{
	if (CanAct() && !IsRepairing())
	{
		Weapons->Reload();
	}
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
		Weapons->CancelReload();

		Mounted = Gun;
		Weapons->SetFixed(Config->FixedGun);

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
		Weapons->SetFixed(nullptr);
	}
}

void UNightSurvivorComponent::ReleaseCommands()
{
	SetTrigger(false);
	SetAiming(false);
	SetExtraSpread(0.0f);

	bWantsRepair = false;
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

	const FVector& AimDirection = GetAimDirection();

	return GetEye() + FVector(0.0f, 0.0f, -14.0f) + AimDirection * 62.0f + FVector::CrossProduct(FVector::UpVector, AimDirection) * 14.0f;
}

float UNightSurvivorComponent::GetRepairShare() const
{
	return RepairTarget ? FMath::Clamp(RepairTime * GetProfileSpec().RepairSpeed / RepairTarget->GetRepairSeconds(), 0.0f, 1.0f) : 0.0f;
}

bool UNightSurvivorComponent::WasJustFired(float Within) const
{
	return Weapons->GetSinceShot() < Within;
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

	Weapons->Advance(DeltaTime, !Mode->IsOver());

	ImmuneLeft = FMath::Max(0.0f, ImmuneLeft - DeltaTime);

	UpdateGrab(DeltaTime);
	UpdateDown(DeltaTime);

	if (CanAct() && !Mode->IsOver())
	{
		Weapons->UpdateReload(DeltaTime);

		UpdateRepair(DeltaTime);

		if (!IsRepairing())
		{
			if (const UWeaponDefinition* Weapon = Weapons->GetInHand(); Weapon && !bHandsEmpty)
			{
				Weapons->LoadIfEmpty(GetBody()->IsPlayerControlled() ? 0 : Weapon->AllyReserve);
			}

			Weapons->UpdateTrigger();
		}
	}
	else
	{
		RepairTarget = nullptr;
	}

	UpdateBody(DeltaTime);
}

// ---------------------------------------------------------------------------
// What the weapon asks
// ---------------------------------------------------------------------------

int32 UNightSurvivorComponent::GetAmmo(const UWeaponDefinition& Weapon) const
{
	return Mode->GetAmmo(Weapon.Ammo);
}

int32 UNightSurvivorComponent::TakeAmmo(const UWeaponDefinition& Weapon, int32 Count)
{
	return Mode->TakeAmmo(Weapon.Ammo, Count);
}

FRandomStream& UNightSurvivorComponent::GetShotRandom()
{
	return Mode->GetRandom();
}

void UNightSurvivorComponent::SendPellet(const UWeaponDefinition& Weapon, const FVector& Origin, const FVector& Direction, const FVector& Muzzle, bool bFirst)
{
	Mode->FireRay(Origin, Direction, Muzzle, Weapon, bFirst, this);
}

void UNightSurvivorComponent::OnShot(const UWeaponDefinition&, float Kick)
{
	if (ANightPlayerController* Player = Cast<ANightPlayerController>(GetBody()->GetController()))
	{
		Player->KickView(FMath::FRandRange(-0.35f, 0.35f) * Kick, Kick);
	}
}

bool UNightSurvivorComponent::SpendFixedRound()
{
	return Mounted && Mounted->SpendRound(GetProfileSpec().TurretHeatClimb);
}

FVector UNightSurvivorComponent::ClampFixedAim(const FVector& Direction) const
{
	return Mounted ? Mounted->ClampAim(Direction) : Direction;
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
			Weapons->CancelReload();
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

	Weapons->CancelReload();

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
	Weapons->CancelReload();
	ReleaseCommands();
	Die();

	Mode->NotifyGrabEnded(this, ENightGrabEnd::Killed);
}

void UNightSurvivorComponent::GoDown(float Seconds)
{
	Dismount();
	Weapons->CancelReload();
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

	Weapons->Show(false);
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

	AppliedSpeed = BaseSpeed * GetProfileSpec().MoveSpeed * (IsAiming() ? AimPace : 1.0f);

	Movement->MaxWalkSpeed = AppliedSpeed;

	const bool bPlayer = Body->IsPlayerControlled();

	const bool bArmed = !IsRepairing() && !IsGrabbed() && !IsDown() && !IsTurning();

	// The body turns with the view while the weapon is up.
	const bool bFacing = bPlayer && CanAct() && (IsAiming() || WasJustFired(1.2f) || IsReloading() || Mounted);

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

	Weapons->Show(bArmed && !bHandsEmpty && !Mounted);

	// One torch follows the view of whoever is controlled; the others light
	// what they aim at only as far as their own hands.
	Torch->SetVisibility(!IsGrabbed() && !IsDown() && Mode->GetDawn() < 0.75f);
	Torch->SetIntensity(bPlayer ? 1.0f : 0.4f);
	Torch->SetWorldLocationAndRotation(GetEye() + Body->GetActorForwardVector() * 25.0f, GetAimDirection().Rotation());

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
	Anim->SetLeftHand({});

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

	Weapons->Pose(*Anim, IsAiming() || WasJustFired(0.9f) || (!bPlayer && Weapons->IsTriggerHeld()) || Mounted);
	Weapons->HoldWithLeft(*Anim);
}
