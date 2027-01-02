// Copyright Xyzto Works

#include "ActorComponents/ExcursionPistolComponent.h"

#include "ActorComponents/ExcursionCoverComponent.h"
#include "ActorComponents/ExplorationModeComponent.h"
#include "Building/BuildingHordeSubsystem.h"
#include "Characters/CharacterBase.h"
#include "Characters/ExplorationEnemyCharacter.h"
#include "Interface/InterfacePen.h"
#include "Interface/InterfaceStyle.h"
#include "Nevergone.h"
#include "Night/NightAnim.h"
#include "Night/NightAudio.h"
#include "Night/NightConfig.h"
#include "Night/NightEffects.h"
#include "Weapons/WeaponDefinition.h"
#include "World/ExcursionEncounterSubsystem.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"

namespace
{
	// As at night.
	constexpr float AimPace = 0.62f;
	constexpr double HighestLook = 80.0;
	constexpr float CameraSpeed = 12.0f;

	// Nothing nearer than this turns the barrel: it would point sideways.
	constexpr double NearestPoint = 150.0;
}

UExcursionPistolComponent::UExcursionPistolComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

bool UExcursionPistolComponent::Setup(const FWeaponHandling& Handling)
{
	ACharacterBase* Body = GetBody();

	Config = UNightConfig::DefaultAsset().LoadSynchronous();

	if (!Body || !Config || !Config->Sidearm)
	{
		UE_LOG(LogNevergone, Error, TEXT("[ExcursionPistolComponent] No pistol for %s"), *GetNameSafe(Body));
		return false;
	}

	Random.GenerateNewSeed();

	Weapon = NewObject<UWeaponComponent>(Body, TEXT("ExcursionWeapons"));
	Weapon->RegisterComponent();
	Weapon->Setup(*this, *Body->GetMesh(), *Config);
	Weapon->Handling = Handling;
	Weapon->Give(*Config->Sidearm);

	OwnArm = Body->GetCameraBoom()->TargetArmLength;
	OwnFov = Body->GetFollowCamera()->FieldOfView;

	return true;
}

ACharacterBase* UExcursionPistolComponent::GetBody() const
{
	return Cast<ACharacterBase>(GetOwner());
}

UExcursionCoverComponent* UExcursionPistolComponent::GetCover() const
{
	const ACharacterBase* Body = GetBody();

	return Body ? Body->GetCoverComponent() : nullptr;
}

UNightSurvivorAnimInstance* UExcursionPistolComponent::GetAnim() const
{
	return Cast<UNightSurvivorAnimInstance>(GetBody()->GetMesh()->GetAnimInstance());
}

// ---------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------

void UExcursionPistolComponent::SetDrawn(bool bInDrawn)
{
	if (!Weapon || bDrawn == bInDrawn || (bInDrawn && IsBodyBusy()))
	{
		return;
	}

	LetGo();

	bDrawn = bInDrawn;

	Weapon->CancelReload();

	// The exploration's own graph with a weapon over it. From the first time on:
	// without one it is the same.
	if (USkeletalMeshComponent* Skin = GetBody()->GetMesh(); bDrawn && Config->SurvivorAnim && !GetAnim())
	{
		Skin->SetAnimInstanceClass(Config->SurvivorAnim);
	}

	if (!bDrawn)
	{
		GetBody()->SetFacingClaim(EFacingSource::Pistol, false);

		Weapon->Show(false);

		if (UNightSurvivorAnimInstance* Anim = GetAnim())
		{
			Anim->SetUpper(false);
			Anim->SetLeftHand({});
		}
	}

	NightAudio::Play(this, Config, TEXT("WeaponSwap"), GetBody()->GetActorLocation(), 0.6f, 1.0f, GetOwner());

	UE_LOG(LogNevergone, Log, TEXT("[ExcursionPistolComponent] %s %s the pistol"), *GetNameSafe(GetOwner()), bDrawn ? TEXT("draws") : TEXT("puts away"));
}

void UExcursionPistolComponent::SetTrigger(bool bHeld)
{
	if (Weapon)
	{
		Weapon->SetTrigger(bHeld && bDrawn);
	}
}

void UExcursionPistolComponent::SetAiming(bool bHeld)
{
	if (bAimHeld == (bHeld && bDrawn))
	{
		return;
	}

	bAimHeld = bHeld && bDrawn;

	UExcursionCoverComponent* Cover = GetCover();

	if (!Cover)
	{
		return;
	}

	if (bAimHeld && Cover->IsInCover())
	{
		bPeeking = Cover->BeginPeek();
	}
	else if (!bAimHeld && bPeeking)
	{
		bPeeking = false;

		Cover->ReleasePeek();
	}
}

void UExcursionPistolComponent::Reload()
{
	if (Weapon && bDrawn && !IsBodyBusy())
	{
		Weapon->Reload();
	}
}

void UExcursionPistolComponent::LetGo()
{
	SetTrigger(false);
	SetAiming(false);
}

// ---------------------------------------------------------------------------
// State
// ---------------------------------------------------------------------------

bool UExcursionPistolComponent::IsBodyBusy() const
{
	const UExcursionEncounterSubsystem* Encounter = GetWorld()->GetSubsystem<UExcursionEncounterSubsystem>();

	if (Encounter && Encounter->IsInCapture(GetOwner()))
	{
		return true;
	}

	const UAnimInstance* Anim = GetBody()->GetMesh()->GetAnimInstance();

	return Anim && Anim->IsAnyMontagePlaying();
}

bool UExcursionPistolComponent::CanFire() const
{
	if (!bDrawn || IsBodyBusy())
	{
		return false;
	}

	// One thing in the hands at a time.
	if (const UExplorationModeComponent* Mode = GetOwner()->FindComponentByClass<UExplorationModeComponent>(); Mode && Mode->IsToolInHand())
	{
		return false;
	}

	// The same place a throw leaves from: a slit is only for looking.
	const UExcursionCoverComponent* Cover = GetCover();

	return !Cover || !Cover->IsInCover() || Cover->CanThrowFromPeek();
}

bool UExcursionPistolComponent::IsAiming() const
{
	return bAimHeld && CanFire();
}

FVector UExcursionPistolComponent::GetEye() const
{
	const ACharacterBase* Body = GetBody();

	FVector Out;

	if (const UExcursionCoverComponent* Cover = GetCover(); Cover && Cover->GetPeekThrowOrigin(Out))
	{
		return Out;
	}

	const double Feet = Body->GetActorLocation().Z - Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();

	return FVector(Body->GetActorLocation().X, Body->GetActorLocation().Y, Feet + (Body->bIsCrouched ? 100.0 : 160.0));
}

FVector UExcursionPistolComponent::GetShotMuzzle() const
{
	const FVector& Way = Weapon->GetAimDirection();

	return GetEye() - FVector(0.0, 0.0, 14.0) + Way * 62.0 + FVector::CrossProduct(FVector::UpVector, Way) * 14.0;
}

// ---------------------------------------------------------------------------
// Every frame
// ---------------------------------------------------------------------------

void UExcursionPistolComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!Weapon)
	{
		return;
	}

	Weapon->Advance(DeltaTime, true);

	if (bDrawn)
	{
		const UExcursionCoverComponent* Cover = GetCover();

		// Taken into cover with the button held: it peeks when pressed again.
		if (bPeeking && !(Cover && Cover->IsPeeking()))
		{
			bPeeking = false;
		}

		Weapon->SetAiming(IsAiming());

		if (!IsBodyBusy())
		{
			Weapon->UpdateReload(DeltaTime);
			Weapon->LoadIfEmpty(0);
		}

		if (CanFire())
		{
			UpdateAimRay();

			Weapon->UpdateTrigger();
		}
		// Held while a throw began, or behind a cover: that is not a shot for later.
		else
		{
			Weapon->SetTrigger(false);
		}
	}

	UpdateBody(DeltaTime);
	UpdateCamera(DeltaTime);
}

void UExcursionPistolComponent::UpdateAimRay()
{
	const APlayerController* Player = Cast<APlayerController>(GetBody()->GetController());

	if (!Player)
	{
		return;
	}

	FVector Lens;
	FRotator View;

	Player->GetPlayerViewPoint(Lens, View);

	const FVector Way = View.Vector();

	// From beside the body on, or whoever is between the lens and the back would
	// take the shot.
	Lens += Way * FMath::Max(0.0, (GetBody()->GetActorLocation() - Lens) | Way);

	const UExcursionCoverComponent* Cover = GetCover();

	if (!Cover || !Cover->IsPeeking())
	{
		Weapon->SetAimRay(Lens, Way);

		return;
	}

	// Out of cover the lens may still be behind it: what it sees past it is what
	// the barrel, which is out, points at.
	const double Range = Config->Sidearm->Spec.Range;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(ExcursionAim), false, GetOwner());

	FHitResult Hit;

	const FVector Out = GetEye();
	const FVector From = Lens + Way * FMath::Max(0.0, (Out - Lens) | Way);
	const FVector Point = GetWorld()->LineTraceSingleByChannel(Hit, From, From + Way * Range, ECC_Visibility, Params) ? Hit.ImpactPoint : From + Way * Range;

	Weapon->SetAimRay(Out, FVector::DistSquared(Out, Point) > FMath::Square(NearestPoint) ? Point - Out : Way);
}

bool UExcursionPistolComponent::FireAt(const FVector& Point)
{
	if (!Weapon || !CanFire() || Weapon->IsReloading() || !Weapon->IsReady() || GetLoaded() <= 0)
	{
		return false;
	}

	Weapon->SetAimRay(GetEye(), Point - GetEye());
	Weapon->SetTrigger(false);
	Weapon->SetTrigger(true);
	Weapon->UpdateTrigger();
	Weapon->SetTrigger(false);

	return true;
}

// ---------------------------------------------------------------------------
// The shot
// ---------------------------------------------------------------------------

void UExcursionPistolComponent::SendPellet(const UWeaponDefinition& Kind, const FVector& Origin, const FVector& Direction, const FVector& Muzzle, bool bFirst)
{
	const FWeaponSpec& Spec = Kind.Spec;

	// Nobody stops it but the enemies, and those are asked one by one: whoever
	// follows, or waits to be found, is never in the way.
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ExcursionShot), false, GetOwner());

	for (TActorIterator<APawn> It(GetWorld()); It; ++It)
	{
		Params.AddIgnoredActor(*It);
	}

	FHitResult Wall;

	const bool bWall = GetWorld()->LineTraceSingleByChannel(Wall, Origin, Origin + Direction * Spec.Range, ECC_Visibility, Params);

	const float Length = bWall ? Wall.Distance : Spec.Range;

	struct FHit
	{
		AExplorationEnemyCharacter* Enemy;
		float Distance;
		bool bHead;
	};

	TArray<FHit> Hits;

	for (TActorIterator<AExplorationEnemyCharacter> It(GetWorld()); It; ++It)
	{
		float Distance = 0.0f;
		bool bHead = false;

		if (It->TraceShot(Origin, Direction, Length, Distance, bHead))
		{
			Hits.Add({ *It, Distance, bHead });
		}
	}

	Hits.Sort([](const FHit& A, const FHit& B) { return A.Distance < B.Distance; });

	const int32 Taken = FMath::Min(Hits.Num(), Spec.MaxTargets);

	for (int32 Index = 0; Index < Taken; ++Index)
	{
		const FHit& Each = Hits[Index];

		NightEffects::Blood(*GetOwner(), *Config, Origin + Direction * Each.Distance, Direction, Each.bHead);

		Each.Enemy->TakeShot(WeaponRules::Damage(Spec, Each.Distance, Each.bHead), Each.bHead);
	}

	const bool bStopped = Taken >= Spec.MaxTargets;

	if (bWall && !bStopped)
	{
		NightEffects::Impact(*GetOwner(), *Config, Wall.ImpactPoint, Wall.ImpactNormal);
	}

	if (bFirst)
	{
		NightEffects::Tracer(*GetOwner(), *Config, Muzzle, Origin + Direction * (bStopped ? Hits[Taken - 1].Distance : Length));
	}
}

void UExcursionPistolComponent::OnShot(const UWeaponDefinition&, float Kick)
{
	Recoil.Kick(FVector2D(FMath::FRandRange(-0.35f, 0.35f) * Kick, Kick));

	// Whoever shoots out of cover is seen whole until they are back behind it.
	if (UExcursionCoverComponent* Cover = GetCover())
	{
		Cover->ExposePeek();
	}

	// After the pellets: who was hit already knows.
	if (UBuildingHordeSubsystem* Horde = UBuildingHordeSubsystem::Get(this))
	{
		Horde->NoteShot(GetOwner()->GetActorLocation());
	}
}

FVector2D UExcursionPistolComponent::TakeRecoil(float DeltaTime, double Pitch)
{
	if (!Config)
	{
		return FVector2D::ZeroVector;
	}

	FVector2D Kick = Recoil.Take(DeltaTime, Config->RecoilRise, Config->RecoilReturn);

	const double Room = FMath::Max(0.0, HighestLook - Pitch);

	if (Kick.Y > Room)
	{
		Recoil.Forgive(FVector2D(0.0, Kick.Y - Room));

		Kick.Y = Room;
	}

	return Kick;
}

// ---------------------------------------------------------------------------
// Body and camera
// ---------------------------------------------------------------------------

void UExcursionPistolComponent::UpdateBody(float DeltaTime)
{
	ACharacterBase* Body = GetBody();
	UCharacterMovementComponent* Movement = Body->GetCharacterMovement();

	const bool bAiming = IsAiming();

	// The exploration writes its own speed when a sprint starts or ends: whatever
	// is there that this did not write is the one to go back to.
	if (bAiming)
	{
		if (!FMath::IsNearlyEqual(Movement->MaxWalkSpeed, AppliedSpeed))
		{
			BaseSpeed = Movement->MaxWalkSpeed;
		}

		AppliedSpeed = BaseSpeed * AimPace;
		Movement->MaxWalkSpeed = AppliedSpeed;
	}
	else if (AppliedSpeed > 0.0f)
	{
		if (FMath::IsNearlyEqual(Movement->MaxWalkSpeed, AppliedSpeed))
		{
			Movement->MaxWalkSpeed = BaseSpeed;
		}

		AppliedSpeed = 0.0f;
	}

	UNightSurvivorAnimInstance* Anim = GetAnim();

	if (!bDrawn)
	{
		return;
	}

	const UExcursionCoverComponent* Cover = GetCover();
	const UExplorationModeComponent* Mode = Body->FindComponentByClass<UExplorationModeComponent>();

	const bool bInCover = Cover && Cover->IsInCover();
	const bool bFired = Weapon->GetSinceShot() < 1.2f;
	const bool bBusy = IsBodyBusy();

	// In cover the cover has the body.
	Body->SetFacingClaim(EFacingSource::Pistol, !bBusy && !bInCover && (bAiming || bFired));

	// What plays on the body needs both hands.
	Weapon->Show(!bBusy);

	if (!Anim)
	{
		return;
	}

	const bool bSprinting = Mode && Mode->IsSprinting();
	const bool bHidden = bInCover && !Cover->IsPeeking() && !IsReloading();

	Anim->SetUpper(!bBusy && !bHidden && (!bSprinting || IsReloading()));

	if (bBusy)
	{
		Anim->SetLeftHand({});

		return;
	}

	Weapon->Pose(*Anim, bAiming || Weapon->GetSinceShot() < 0.9f);
	Weapon->HoldWithLeft(*Anim);
}

void UExcursionPistolComponent::UpdateCamera(float DeltaTime)
{
	const bool bClose = IsAiming();

	if (!bClose && !bCameraMoved)
	{
		return;
	}

	ACharacterBase* Body = GetBody();
	USpringArmComponent* Boom = Body->GetCameraBoom();
	UCameraComponent* Lens = Body->GetFollowCamera();
	UExcursionCoverComponent* Cover = GetCover();

	// The cover has its own place for the camera: there only the lens closes.
	const bool bOwnPlace = bClose && !(Cover && Cover->IsInCover());

	const float Arm = bOwnPlace ? Config->AimArm : OwnArm;
	const float Side = bOwnPlace ? Config->AimShoulder : 0.0f;
	const float Fov = bClose ? Config->AimFov : OwnFov;

	Boom->TargetArmLength = FMath::FInterpTo(Boom->TargetArmLength, Arm, DeltaTime, CameraSpeed);
	Shoulder = FMath::FInterpTo(Shoulder, Side, DeltaTime, CameraSpeed);
	Lens->SetFieldOfView(FMath::FInterpTo(Lens->FieldOfView, Fov, DeltaTime, CameraSpeed));

	bCameraMoved = bClose || FMath::Abs(Boom->TargetArmLength - OwnArm) > 0.1f || FMath::Abs(Shoulder) > 0.05f || FMath::Abs(Lens->FieldOfView - OwnFov) > 0.05f;

	if (!bCameraMoved)
	{
		Boom->TargetArmLength = OwnArm;
		Shoulder = 0.0f;
		Lens->SetFieldOfView(OwnFov);
	}

	if (Cover)
	{
		Cover->SetExtraShoulder(Shoulder);
	}
}

// ---------------------------------------------------------------------------
// On screen
// ---------------------------------------------------------------------------

void UExcursionPistolComponent::Draw(FInterfacePen& Pen) const
{
	if (!bDrawn || !Weapon || IsBodyBusy())
	{
		return;
	}

	const UInterfaceStyle& Style = Pen.Style;
	const FWeaponSpec& Spec = Config->Sidearm->Spec;

	const float X = Pen.Wide * 0.5f;
	const float Y = Pen.Tall * 0.5f;

	// As at night. Behind a cover there is nothing to point at.
	if (CanFire())
	{
		const bool bAiming = IsAiming();
		const float Gap = 5.0f + (bAiming ? Spec.AimSpread * 13.0f : Spec.HipSpread * 9.0f) + (Weapon->GetSinceShot() < 0.12f ? 7.0f : 0.0f);

		FLinearColor Colour = Style.Said;
		Colour.A *= IsReloading() ? 0.3f : 0.9f;

		Pen.Box(X - 1.5f, Y - 1.5f, 3.0f, 3.0f, Colour);
		Pen.Box(X - Gap - 9.0f, Y - 1.0f, 9.0f, 2.0f, Colour);
		Pen.Box(X + Gap, Y - 1.0f, 9.0f, 2.0f, Colour);
		Pen.Box(X - 1.0f, Y - Gap - 9.0f, 2.0f, 9.0f, Colour);
		Pen.Box(X - 1.0f, Y + Gap, 2.0f, 9.0f, Colour);
	}

	const FText Loaded = FText::AsNumber(GetLoaded());
	const float Right = Pen.Wide - 82.0f;
	const float Top = Pen.Tall - 145.0f;

	Pen.Pen(Loaded, Right + 3.0f, Top + 3.0f, 112.0f, Style.Shadow, EInterfaceAlign::Right);
	Pen.Over();
	Pen.Text(Loaded, Right, Top, 112.0f, GetLoaded() > 0 ? Style.Chalk : Style.Alarm, EInterfaceAlign::Right);
}
