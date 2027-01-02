// Copyright Xyzto Works


#include "Characters/CharacterBase.h"

#include "Nevergone.h"

#include "ActorComponents/UnitStatsComponent.h"
#include "ActorComponents/CharacterModeComponent.h"
#include "ActorComponents/ExplorationModeComponent.h"
#include "ActorComponents/ExcursionCommandComponent.h"
#include "ActorComponents/ExcursionCoverComponent.h"
#include "ActorComponents/ExcursionStrikeComponent.h"
#include "ActorComponents/ExcursionThrowComponent.h"

#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/CharacterMovementComponent.h"


ACharacterBase::ACharacterBase()
{
	PrimaryActorTick.bCanEverTick = true;
	
	UnitStatsComponent = CreateDefaultSubobject<UUnitStatsComponent>(TEXT("UnitStatsComponent"));
	ExplorationMode = CreateDefaultSubobject<UExplorationModeComponent>(TEXT("ExplorationMode"));
	ThrowComponent  = CreateDefaultSubobject<UExcursionThrowComponent>(TEXT("ThrowComponent"));
	CommandComponent = CreateDefaultSubobject<UExcursionCommandComponent>(TEXT("CommandComponent"));
	CoverComponent = CreateDefaultSubobject<UExcursionCoverComponent>(TEXT("CoverComponent"));
	StrikeComponent = CreateDefaultSubobject<UExcursionStrikeComponent>(TEXT("StrikeComponent"));

	ExplorationMode->SetComponentTickEnabled(false);
	
	GetCameraBoom()->bUsePawnControlRotation = true;
	
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;
}

void ACharacterBase::EnableExplorationMode()
{
	UE_LOG(LogTemp, Verbose, TEXT("Setting exploration mode..."));
	SetMode(ExplorationMode);
}

void ACharacterBase::SetMode(UCharacterModeComponent* NewMode)
{
	if (ActiveMode == NewMode)
	{
		UE_LOG(LogTemp, Warning, TEXT("Character changing to SAME mode"));
		return;
	}

	if (ActiveMode)
	{
		UE_LOG(LogTemp, Warning, TEXT("Character exiting previous mode: %s"), *ActiveMode->GetName());
		ActiveMode->ExitMode();
	}

	ActiveMode = NewMode;

	if (ActiveMode)
	{
		UE_LOG(LogTemp, Verbose, TEXT("Character entering new mode: %s"), *ActiveMode->GetName());
		ActiveMode->EnterMode();
	}
}


void ACharacterBase::BeginDestroy()
{
	UE_LOG(LogNevergone, Verbose, TEXT("[CharacterBase] BeginDestroy: %s"), *GetNameSafe(this));
	Super::BeginDestroy();
}

void ACharacterBase::Destroyed()
{
	UE_LOG(LogNevergone, Verbose, TEXT("[CharacterBase] Destroyed: %s"), *GetNameSafe(this));
	Super::Destroyed();
}

void ACharacterBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UE_LOG(LogNevergone, Verbose, TEXT("[CharacterBase] EndPlay: %s | Reason=%d"), *GetNameSafe(this), (int32)EndPlayReason);
	Super::EndPlay(EndPlayReason);
}

void ACharacterBase::UnPossessed()
{
	UE_LOG(LogTemp, Warning, TEXT("[BaseCharacter]: UnPossessed -> %s"), *GetNameSafe(this));
	Super::UnPossessed();
}

UUnitStatsComponent* ACharacterBase::GetUnitStats() const
{
	return UnitStatsComponent;
}

bool ACharacterBase::IsInExplorationMode()
{
	if (ActiveMode == ExplorationMode)
	{
		return true;
	}
	return false;
}

void ACharacterBase::OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnStartCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);

	// In the air the capsule resizes around its centre, which stays put.
	if (CoverComponent && GetCharacterMovement()->bCrouchMaintainsBaseLocation)
	{
		CoverComponent->NotifyHalfHeightChanged(-ScaledHalfHeightAdjust);
	}
}

void ACharacterBase::OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnEndCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);

	if (CoverComponent && GetCharacterMovement()->bCrouchMaintainsBaseLocation)
	{
		CoverComponent->NotifyHalfHeightChanged(ScaledHalfHeightAdjust);
	}
}

UAISense_Sight::EVisibilityResult ACharacterBase::CanBeSeenFrom(const FCanBeSeenFromContext& Context,
	FVector& OutSeenLocation, int32& OutNumberOfLoSChecksPerformed, int32& OutNumberOfAsyncLosCheckRequested,
	float& OutSightStrength, int32* UserData, const FOnPendingVisibilityQueryProcessedDelegate* Delegate)
{
	OutNumberOfLoSChecksPerformed = 0;
	OutNumberOfAsyncLosCheckRequested = 0;
	OutSightStrength = 0.0f;

	const UWorld* World = GetWorld();

	if (!World)
	{
		return UAISense_Sight::EVisibilityResult::NotVisible;
	}

	TArray<FVector, TInlineAllocator<4>> Points;

	if (!CoverComponent || !CoverComponent->GetSightPoints(Points))
	{
		Points.Reset();

		Points.Add(GetActorLocation());
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(SurvivorLineOfSight), true, Context.IgnoreActor);

	Params.AddIgnoredActor(this);

	int32 Seen = 0;

	for (const FVector& Point : Points)
	{
		FHitResult Hit;

		++OutNumberOfLoSChecksPerformed;

		const bool bHit = World->LineTraceSingleByChannel(Hit, Context.ObserverLocation, Point, ECC_Visibility, Params);

		// Something this body carries does not hide it.
		if (!bHit || (Hit.GetActor() && Hit.GetActor()->IsOwnedBy(this)))
		{
			++Seen;
		}
	}

	if (Seen == 0)
	{
		return UAISense_Sight::EVisibilityResult::NotVisible;
	}

	// Where the body is, not the point that was seen: this becomes the place the
	// enemy walks to, and a head past an edge is not one.
	OutSeenLocation = GetActorLocation();

	OutSightStrength = static_cast<float>(Seen) / Points.Num();

	return UAISense_Sight::EVisibilityResult::Visible;
}

float ACharacterBase::GetSightExposure(const FVector& Viewer) const
{
	return CoverComponent ? CoverComponent->GetSightExposure(Viewer) : 1.0f;
}

void ACharacterBase::SetFacingClaim(EFacingSource Source, bool bClaim)
{
	const uint8 Bit = static_cast<uint8>(1u << static_cast<uint8>(Source));

	const bool bHadClaims = FacingClaims != 0;

	if (bClaim)
	{
		FacingClaims |= Bit;
	}
	else
	{
		FacingClaims &= static_cast<uint8>(~Bit);
	}

	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		// What the body does by itself is saved once, with the first claim.
		if (!bHadClaims && FacingClaims != 0)
		{
			bSavedOrientRotationToMovement = Movement->bOrientRotationToMovement;
			bSavedUseControllerDesiredRotation = Movement->bUseControllerDesiredRotation;
		}
	}

	ApplyFacing();
}

void ACharacterBase::ApplyFacing()
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();

	if (!Movement)
	{
		return;
	}

	constexpr uint8 AimBits = (1u << static_cast<uint8>(EFacingSource::Aim)) | (1u << static_cast<uint8>(EFacingSource::Pistol));

	if (FacingClaims & AimBits)
	{
		// The body turns with the camera.
		Movement->bOrientRotationToMovement = false;
		Movement->bUseControllerDesiredRotation = true;
	}
	else if (FacingClaims != 0)
	{
		// Cover sets the rotation itself, back to the surface.
		Movement->bOrientRotationToMovement = false;
		Movement->bUseControllerDesiredRotation = false;
	}
	else
	{
		Movement->bOrientRotationToMovement = bSavedOrientRotationToMovement;
		Movement->bUseControllerDesiredRotation = bSavedUseControllerDesiredRotation;
	}
}
