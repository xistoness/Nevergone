// Copyright Xyzto Works

#include "Weapons/WeaponComponent.h"

#include "Night/NightAnim.h"
#include "Night/NightAudio.h"
#include "Night/NightConfig.h"
#include "Night/NightEffects.h"
#include "Weapons/WeaponDefinition.h"

#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"

namespace
{
	const FName HandBone(TEXT("hand_r"));
	const FName MuzzleSocket(TEXT("Muzzle"));
	const FName EjectSocket(TEXT("Eject"));

	// Time to bring another weapon up.
	constexpr float DrawSeconds = 0.35f;

	// Until the hold comes back after a shot.
	constexpr float FireSeconds = 0.3f;

	float TravelOf(EWeaponMotion Motion, float Share)
	{
		switch (Motion)
		{
			case EWeaponMotion::Slide: return WeaponRules::SlideTravel(Share);
			case EWeaponMotion::Pump:
			case EWeaponMotion::Bolt: return WeaponRules::PumpTravel(Share);
			default: return 0.0f;
		}
	}
}

void UWeaponComponent::Setup(IWeaponBearer& InBearer, USkeletalMeshComponent& InSkin, const UNightConfig& InConfig)
{
	Bearer = &InBearer;
	Skin = &InSkin;
	Config = &InConfig;
}

UNightSurvivorAnimInstance* UWeaponComponent::GetAnim() const
{
	return Skin ? Cast<UNightSurvivorAnimInstance>(Skin->GetAnimInstance()) : nullptr;
}

// ---------------------------------------------------------------------------
// What they carry
// ---------------------------------------------------------------------------

const UWeaponComponent::FCarried* UWeaponComponent::Find(const UWeaponDefinition* Weapon) const
{
	return Weapon ? Weapons.FindByPredicate([Weapon](const FCarried& Each) { return Each.Weapon == Weapon; }) : nullptr;
}

UWeaponComponent::FCarried* UWeaponComponent::Find(const UWeaponDefinition* Weapon)
{
	return const_cast<FCarried*>(const_cast<const UWeaponComponent*>(this)->Find(Weapon));
}

int32 UWeaponComponent::GetLoadedOf(const UWeaponDefinition* Weapon) const
{
	const FCarried* Carried = Find(Weapon);

	return Carried ? Carried->Loaded : 0;
}

const UWeaponDefinition* UWeaponComponent::GetInHand() const
{
	return Weapons.IsValidIndex(InHand) ? Weapons[InHand].Weapon : nullptr;
}

const UWeaponDefinition* UWeaponComponent::GetNext() const
{
	return Weapons.IsEmpty() ? nullptr : Weapons[(InHand + 1) % Weapons.Num()].Weapon;
}

void UWeaponComponent::Give(const UWeaponDefinition& Weapon, bool bLoaded)
{
	if (Has(&Weapon))
	{
		return;
	}

	FCarried& Carried = Weapons.AddDefaulted_GetRef();

	Carried.Weapon = &Weapon;

	const int32 Wanted = !bLoaded ? 0 : WeaponRules::RoundsToLoad(Weapon.Spec, 0, Weapon.Spec.bInfiniteAmmo ? 0 : Bearer->GetAmmo(Weapon));

	Carried.Loaded = Weapon.Spec.bInfiniteAmmo ? Wanted : Bearer->TakeAmmo(Weapon, Wanted);

	Build(Carried);

	if (InHand == INDEX_NONE)
	{
		InHand = 0;
	}
}

void UWeaponComponent::Remove(const UWeaponDefinition& Weapon)
{
	const int32 Index = Weapons.IndexOfByPredicate([&Weapon](const FCarried& Each) { return Each.Weapon == &Weapon; });

	if (Index == INDEX_NONE)
	{
		return;
	}

	if (Index == InHand)
	{
		CancelReload();
	}

	if (USceneComponent* Root = Weapons[Index].Root.Get())
	{
		TArray<USceneComponent*> Pieces;

		Root->GetChildrenComponents(true, Pieces);

		for (USceneComponent* Piece : Pieces)
		{
			Piece->DestroyComponent();
		}

		Root->DestroyComponent();
	}

	Weapons.RemoveAt(Index);

	InHand = Weapons.IsEmpty() ? INDEX_NONE : InHand > Index ? InHand - 1 : FMath::Min(InHand, Weapons.Num() - 1);
}

void UWeaponComponent::Build(FCarried& Carried) const
{
	const UWeaponDefinition& Weapon = *Carried.Weapon;

	AActor* Owner = GetOwner();

	USceneComponent* Root = NewObject<USceneComponent>(Owner, MakeUniqueObjectName(Owner, USceneComponent::StaticClass(), FName(TEXT("Weapon_") + Weapon.Id.ToString())));

	Root->SetupAttachment(Skin, HandBone);
	Root->RegisterComponent();
	Root->SetRelativeTransform(Weapon.Grip);

	const auto Add = [Owner](USceneComponent* To, FName Socket, UStaticMesh* Mesh)
	{
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(Owner);

		Part->SetupAttachment(To, Socket);
		// In this order: see ANightBurst::AddBit.
		Part->SetCanEverAffectNavigation(false);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetStaticMesh(Mesh);

		Part->RegisterComponent();

		return Part;
	};

	UStaticMeshComponent* Body = Add(Root, NAME_None, Weapon.Body);

	Carried.Root = Root;
	Carried.Body = Body;

	for (const FWeaponPart& Part : Weapon.Parts)
	{
		Carried.Parts.Add({ Add(Body, Part.Socket, Part.Mesh), FTransform::Identity });
	}

	// Hidden until somebody says what is in the hand.
	Root->SetVisibility(false, true);
}

// ---------------------------------------------------------------------------
// Commands
// ---------------------------------------------------------------------------

void UWeaponComponent::SetTrigger(bool bHeld)
{
	if (!bHeld)
	{
		bTriggerFresh = true;
	}

	bTrigger = bHeld;
}

void UWeaponComponent::SetAimRay(const FVector& Origin, const FVector& Direction)
{
	AimOrigin = Origin;
	AimDirection = Direction.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
}

bool UWeaponComponent::Select(const UWeaponDefinition* Weapon)
{
	const int32 Index = Weapons.IndexOfByPredicate([Weapon](const FCarried& Each) { return Each.Weapon == Weapon; });

	if (Index == INDEX_NONE || Index == InHand || Fixed)
	{
		return false;
	}

	CancelReload();

	InHand = Index;

	Cadence.Hold(DrawSeconds);

	return true;
}

void UWeaponComponent::Reload()
{
	const UWeaponDefinition* Weapon = GetInHand();

	if (!Weapon || Fixed || IsReloading()
		|| WeaponRules::RoundsToLoad(Weapon->Spec, GetLoaded(), Weapon->Spec.bInfiniteAmmo ? 0 : Bearer->GetAmmo(*Weapon)) <= 0)
	{
		return;
	}

	ReloadLeft = Weapon->Spec.ReloadSeconds / Handling.ReloadSpeed;
	ReloadTime = ReloadLeft;

	if (UNightSurvivorAnimInstance* Anim = GetAnim(); Anim && Weapon->Reload)
	{
		Anim->PlayUpper(Weapon->Reload, false, Weapon->Reload->GetPlayLength() / ReloadLeft, true);
	}

	NightAudio::Play(this, Weapon->ReloadSound, GetOwner()->GetActorLocation(), 0.7f, 1.0f, GetOwner());
}

// ---------------------------------------------------------------------------
// Every frame
// ---------------------------------------------------------------------------

void UWeaponComponent::Advance(float DeltaTime, bool bParts)
{
	Cadence.Advance(DeltaTime, bTrigger);

	SinceShot += DeltaTime;

	for (FCarried& Each : Weapons)
	{
		Each.SinceShot += DeltaTime;

		MoveParts(Each, bParts);
	}
}

void UWeaponComponent::MoveParts(FCarried& Carried, bool bParts) const
{
	const UWeaponDefinition& Weapon = *Carried.Weapon;

	const float Share = Carried.SinceShot * Weapon.Spec.ShotsPerSecond;

	// Cancelled or done, it is where it belongs.
	const bool bChanging = bParts && IsReloading() && GetInHand() == &Weapon;

	const float Out = bChanging ? WeaponRules::MagazineTravel(1.0f - ReloadLeft / ReloadTime) : 0.0f;

	for (int32 Index = 0; Index < Carried.Parts.Num(); ++Index)
	{
		UStaticMeshComponent* Mesh = Carried.Parts[Index].Mesh.Get();

		const FWeaponPart& Part = Weapon.Parts[Index];

		if (!Mesh || Part.Motion == EWeaponMotion::Still)
		{
			continue;
		}

		const bool bMagazine = Part.Motion == EWeaponMotion::Magazine;

		Mesh->SetRelativeLocationAndRotation(Part.Way * (bMagazine ? Out : TravelOf(Part.Motion, Share)),
			FRotator(0.0f, 0.0f, Part.Motion == EWeaponMotion::Bolt ? Part.Roll * WeaponRules::BoltTurn(Share) : 0.0f));

		if (bMagazine)
		{
			// Hidden by its own flag: the root's visibility says whether the weapon is in the hand.
			Mesh->SetHiddenInGame(Out >= 1.0f);
		}
	}

	if (Carried.bCaseInside && Share >= (Weapon.EjectWith == EWeaponMotion::Slide ? WeaponRules::SlideBack : WeaponRules::PumpBack))
	{
		Carried.bCaseInside = false;

		const USceneComponent* Root = Carried.Root.Get();

		// The socket says where; the case always leaves to the right.
		if (Root && Carried.Body.IsValid() && Weapon.Case)
		{
			NightEffects::Eject(*GetOwner(), Weapon.Case, FTransform(
				FRotationMatrix::MakeFromXZ(Root->GetRightVector(), Root->GetUpVector()).ToQuat(), Carried.Body->GetSocketLocation(EjectSocket)));
		}
	}
}

void UWeaponComponent::UpdateReload(float DeltaTime)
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

	if (FCarried* Carried = Find(GetInHand()))
	{
		const UWeaponDefinition& Weapon = *Carried->Weapon;

		const int32 Wanted = WeaponRules::RoundsToLoad(Weapon.Spec, Carried->Loaded, Weapon.Spec.bInfiniteAmmo ? 0 : Bearer->GetAmmo(Weapon));

		Carried->Loaded += Weapon.Spec.bInfiniteAmmo ? Wanted : Bearer->TakeAmmo(Weapon, Wanted);
	}
}

void UWeaponComponent::LoadIfEmpty(int32 Kept)
{
	const UWeaponDefinition* Weapon = GetInHand();

	// Once the last shot, or the draw, is over. Reload says no to the rest.
	if (!Weapon || Fixed || !Cadence.IsReady())
	{
		return;
	}

	if (WeaponRules::ShouldLoadItself(Weapon->Spec, GetLoaded(), Weapon->Spec.bInfiniteAmmo ? 0 : Bearer->GetAmmo(*Weapon), Kept))
	{
		Reload();
	}
}

void UWeaponComponent::UpdateTrigger()
{
	const UWeaponDefinition* Weapon = GetWeapon();

	// More than once in a frame longer than the time between shots.
	while (Weapon && bTrigger && !IsReloading() && Cadence.IsReady() && (bTriggerFresh || Weapon->Spec.bAutomatic))
	{
		TryFire();
	}
}

bool UWeaponComponent::TryFire()
{
	const UWeaponDefinition& Weapon = *GetWeapon();
	const FWeaponSpec& Spec = Weapon.Spec;

	FCarried* Carried = Fixed ? nullptr : Find(&Weapon);

	bTriggerFresh = false;

	const auto Click = [this]() { NightAudio::Play(this, Config, TEXT("DryFire"), GetOwner()->GetActorLocation(), 0.6f, 1.0f, GetOwner()); };

	if (Fixed)
	{
		if (!Bearer->SpendFixedRound())
		{
			Cadence.Hold(0.2f);

			Click();

			return false;
		}
	}
	else if (Carried->Loaded <= 0)
	{
		Click();

		Cadence.Hold(0.25f);

		Reload();

		return false;
	}
	else
	{
		--Carried->Loaded;
	}

	Cadence.Fired(1.0f / Spec.ShotsPerSecond);
	SinceShot = 0.0f;

	float Spread = bAiming ? Spec.AimSpread : Spec.HipSpread;

	if (Fixed)
	{
		Spread *= Handling.FixedSpreadScale;

		AimDirection = Bearer->ClampFixedAim(AimDirection);
	}

	FRandomStream& Random = Bearer->GetShotRandom();

	// The ally's own error moves the whole shot, not each pellet.
	const FVector Shifted = ExtraSpread > 0.0f ? Random.VRandCone(AimDirection, FMath::DegreesToRadians(ExtraSpread)) : AimDirection;

	for (int32 Pellet = 0; Pellet < Spec.Pellets; ++Pellet)
	{
		Bearer->SendPellet(Weapon, AimOrigin, Random.VRandCone(Shifted, FMath::DegreesToRadians(Spread)), Bearer->GetShotMuzzle(), Pellet == 0);
	}

	if (Carried)
	{
		Carried->SinceShot = 0.0f;
		Carried->bCaseInside = true;
	}

	// The flash comes out of the barrel one sees; what is hit does not change.
	NightEffects::Muzzle(*GetOwner(), *Config, Carried && Carried->Body.IsValid() ? Carried->Body->GetSocketLocation(MuzzleSocket) : Bearer->GetShotMuzzle(),
		AimDirection, Weapon.bBigFlash);

	NightAudio::Play(this, Weapon.FireSound, Bearer->GetShotMuzzle(), 1.0f, FMath::FRandRange(0.95f, 1.05f), GetOwner());

	if (UNightSurvivorAnimInstance* Anim = GetAnim(); Anim && !Fixed)
	{
		Anim->PlayUpper(Weapon.Fire, false, Weapon.FireRate, true);
	}

	Bearer->OnShot(Weapon, Spec.Recoil * Handling.RecoilScale);

	return true;
}

// ---------------------------------------------------------------------------
// Body
// ---------------------------------------------------------------------------

void UWeaponComponent::Show(bool bVisible)
{
	for (int32 Index = 0; Index < Weapons.Num(); ++Index)
	{
		if (USceneComponent* Root = Weapons[Index].Root.Get())
		{
			Root->SetVisibility(bVisible && Index == InHand, true);
		}
	}
}

void UWeaponComponent::Pose(UNightSurvivorAnimInstance& Anim, bool bRaised) const
{
	const UWeaponDefinition* Weapon = GetInHand();

	if (Weapon && !IsReloading() && SinceShot > FireSeconds)
	{
		Anim.PlayUpper(bRaised ? Weapon->Aim : Weapon->Hold, true, bRaised ? 1.0f : Weapon->HoldRate);
	}

	Anim.SetAim(bRaised ? AimDirection.Rotation().Pitch : 0.0f, 0.0f);
}

void UWeaponComponent::HoldWithLeft(UNightSurvivorAnimInstance& Anim) const
{
	const FCarried* Carried = Find(GetInHand());

	// A magazine is changed with it.
	if (!Carried || Fixed || IsReloading() || !Carried->Weapon->bLeftHandHeld)
	{
		Anim.SetLeftHand({});

		return;
	}

	const UWeaponDefinition& Weapon = *Carried->Weapon;

	FTransform At = Weapon.LeftHandHold;

	if (Carried->Parts.IsValidIndex(Weapon.LeftHandPart))
	{
		At.AddToTranslation(Weapon.Parts[Weapon.LeftHandPart].Way * TravelOf(Weapon.Parts[Weapon.LeftHandPart].Motion, Carried->SinceShot * Weapon.Spec.ShotsPerSecond));
	}

	Anim.SetLeftHand(At * Weapon.Grip);
}
