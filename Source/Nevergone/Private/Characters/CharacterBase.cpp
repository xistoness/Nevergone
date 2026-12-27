// Copyright Xyzto Works


#include "Characters/CharacterBase.h"

#include "Nevergone.h"

#include "ActorComponents/UnitStatsComponent.h"
#include "ActorComponents/CharacterModeComponent.h"
#include "ActorComponents/SaveableComponent.h"
#include "Data/ActorSaveData.h"
#include "GameInstance/SaveKeys.h"
#include "ActorComponents/BattleModeComponent.h"
#include "ActorComponents/ExplorationModeComponent.h"
#include "ActorComponents/ExcursionCommandComponent.h"
#include "ActorComponents/ExcursionCoverComponent.h"
#include "ActorComponents/ExcursionStrikeComponent.h"
#include "ActorComponents/ExcursionThrowComponent.h"
#include "ActorComponents/MyAbilitySystemComponent.h"

#include "GameFramework/SpringArmComponent.h"
#include "DrawDebugHelpers.h"
#include "Components/CapsuleComponent.h"
#include "Debug/DebugDrawHelper.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Widgets/Combat/FloatingCombatTextWidget.h"


ACharacterBase::ACharacterBase()
{
	PrimaryActorTick.bCanEverTick = true;
	
	UnitStatsComponent = CreateDefaultSubobject<UUnitStatsComponent>(TEXT("UnitStatsComponent"));
	SaveableComponent = CreateDefaultSubobject<USaveableComponent>(TEXT("SaveableComponent"));

    // Characters are spawned and destroyed dynamically by CombatManager and
    // the exploration system. Their persistent state (HP, attributes, cooldowns)
    // is managed by UnitStatsComponent and FSavedCombatSession — NOT by the
    // world actor save/restore pass. Setting this false prevents
    // CollectWorldSaveData from capturing them as world actors and
    // SpawnMissingActors from re-spawning them on load (which caused duplicates).
	// bPersistAcrossLoads = true: the pawn is managed entirely by GameContextManager
	// and must not be touched by WorldManagerSubsystem's discrepancy check.
	// The SaveableComponent exists only to persist camera state (BoomTargetArm)
	// across sessions via PartyMemberData — not to control actor lifetime.
	SaveableComponent->bPersistAcrossLoads = true;
	ExplorationMode = CreateDefaultSubobject<UExplorationModeComponent>(TEXT("ExplorationMode"));
	BattleMode      = CreateDefaultSubobject<UBattleModeComponent>(TEXT("BattleMode"));
	ThrowComponent  = CreateDefaultSubobject<UExcursionThrowComponent>(TEXT("ThrowComponent"));
	CommandComponent = CreateDefaultSubobject<UExcursionCommandComponent>(TEXT("CommandComponent"));
	CoverComponent = CreateDefaultSubobject<UExcursionCoverComponent>(TEXT("CoverComponent"));
	StrikeComponent = CreateDefaultSubobject<UExcursionStrikeComponent>(TEXT("StrikeComponent"));
	AbilitySystemComponent = CreateDefaultSubobject<UMyAbilitySystemComponent>(TEXT("AbilitySystem"));
	
	
	ExplorationMode->SetComponentTickEnabled(false);
	BattleMode->SetComponentTickEnabled(false);
	
	GetCameraBoom()->bUsePawnControlRotation = true;
	
	ArmLength = 400.f;
	
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	
	SelectionIndicator = CreateDefaultSubobject<UDecalComponent>(TEXT("SelectionIndicator"));
	SelectionIndicator->SetupAttachment(RootComponent);

	// Size of the projected decal
	SelectionIndicator->DecalSize = FVector(64.f, 128.f, 128.f);

	// Rotate so it faces the ground
	SelectionIndicator->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f));

	// Hidden by default
	SelectionIndicator->SetVisibility(false);
}

void ACharacterBase::EnableExplorationMode()
{
	UE_LOG(LogTemp, Verbose, TEXT("Setting exploration mode..."));
	SetMode(ExplorationMode);
}

void ACharacterBase::EnableBattleMode()
{
	UE_LOG(LogTemp, Warning, TEXT("Setting battle mode..."));
	SetMode(BattleMode);
}

void ACharacterBase::SetSelected(bool bSelected)
{
	SelectionIndicator->SetVisibility(bSelected);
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


void ACharacterBase::PlayDeathVisual_Implementation()
{
	UE_LOG(LogNevergone, Verbose, TEXT("[CharacterBase] PlayDeathVisual: %s | bIsMoving=%s"),
	*GetNameSafe(this), bIsMovingAlongPath ? TEXT("YES") : TEXT("NO"));
	
	// Stop any in-progress grid movement so the corpse does not slide to a waypoint.
	StopPathMove();

	// Hide the skeletal mesh — the actor stays alive in memory so Cleanup() can
	// destroy all units in one batch at the end of combat, avoiding mid-battle hitches.
	if (USkeletalMeshComponent* SkeletalMesh = GetMesh())
	{
		SkeletalMesh->SetVisibility(false);
		SkeletalMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	// Disable the capsule so dead units no longer block pathing or spawn placement.
	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	// Hide the selection decal if it is still showing (e.g. unit was selected when it died).
	if (SelectionIndicator)
	{
		SelectionIndicator->SetVisibility(false);
	}

	UE_LOG(LogTemp, Log, TEXT("[CharacterBase] PlayDeathVisual: %s hidden and collision disabled"),
		*GetNameSafe(this));
}

void ACharacterBase::BeginPlay()
{
	Super::BeginPlay();
	AbilitySystemComponent->InitAbilityActorInfo(this, this);
}

void ACharacterBase::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (bIsMovingAlongPath)
	{
		TickPathMove(DeltaTime);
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

void ACharacterBase::WriteSaveData_Implementation(FActorSaveData& OutData) const
{	
	FSavePayload Payload;

	FRotator TempControllerRot = ControllerRot;
	if (AController* Ctrl = GetController())
	{
		TempControllerRot = Ctrl->GetControlRotation();
	}

	// Never the shortened length of the cover framing.
	float TempArmLength = GetExplorationArmLength();

	UE_LOG(LogTemp, Verbose, TEXT("[BaseCharacter]: Saving BoomTargetArm=%s"),
		*FString::SanitizeFloat(TempArmLength));

	FMemoryWriter Writer(Payload.Data, true);
	FArchive& Ar = Writer;

	Ar << TempArmLength;
	Ar << TempControllerRot;

	OutData.CustomDataMap.Add(SaveKeys::Actor, MoveTemp(Payload));
}

void ACharacterBase::ReadSaveData_Implementation(const FActorSaveData& InData)
{
	const FSavePayload* Payload = InData.CustomDataMap.Find(SaveKeys::Actor);
	if (!Payload)
	{
		return;
	}

	FMemoryReader Reader(Payload->Data, true);
	FArchive& Ar = Reader;

	Ar << ArmLength;
	Ar << ControllerRot;
	
}

void ACharacterBase::OnPostRestore_Implementation()
{
	ResetCamera();
}

UUnitStatsComponent* ACharacterBase::GetUnitStats() const
{
	return UnitStatsComponent;
}

UBattleModeComponent* ACharacterBase::GetBattleModeComponent() const
{
	return BattleMode;
}

void ACharacterBase::MoveToLocation(const FVector& InLocation, const TArray<FVector>& WorldPoints)
{
	MoveAlongPath_Lerped(WorldPoints);
	//SetActorLocation(InLocation);
}

void ACharacterBase::SpawnFloatingText(const FText& Text, EFloatingTextType Type, UTexture2D* Icon)
{
    APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
    if (!PC || !FloatingTextClass)
    {
        return;
    }

    UFloatingCombatTextWidget* Widget = CreateWidget<UFloatingCombatTextWidget>(PC, FloatingTextClass);
    if (!Widget)
    {
        return;
    }

    // Use the top of the capsule as the world anchor so the widget projects
    // near the character's head regardless of camera angle.
    const UCapsuleComponent* Capsule = GetCapsuleComponent();
    const float CapsuleHalfHeight    = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 0.f;
    const FVector HeadAnchor         = GetActorLocation() + FVector(0.f, 0.f, CapsuleHalfHeight);

    // Each simultaneous widget is pushed upward by a fixed pixel step so they
    // do not overlap. The counter is decremented when the widget destroys itself.
    const float ScreenStaggerPx = 40.f;
    const float ScreenYOffset   = ActiveFloatingTextCount * ScreenStaggerPx;
    ActiveFloatingTextCount++;

    UE_LOG(LogTemp, Verbose,
        TEXT("[CharacterBase] SpawnFloatingText: actor=%s text='%s' slot=%d offset=%.1f"),
        *GetName(), *Text.ToString(), ActiveFloatingTextCount - 1, ScreenYOffset);

    // Decrement the counter when this widget finishes its animation and destroys itself
    Widget->OnDestroyed.BindLambda([this]()
    {
        ActiveFloatingTextCount = FMath::Max(0, ActiveFloatingTextCount - 1);

        UE_LOG(LogTemp, Verbose,
            TEXT("[CharacterBase] FloatingText destroyed on %s — active count: %d"),
            *GetName(), ActiveFloatingTextCount);
    });

    // Add to the viewport before Init so Tick is already active
    // when OnFloatingTextReady() triggers the animation in the Blueprint
    Widget->AddToViewport();
    Widget->SetAlignmentInViewport(FVector2D(0.5f, 1.f)); // anchor at the bottom-center of the text
    Widget->InitFloatingText(HeadAnchor, Text, Type, ScreenYOffset, Icon);
}

void ACharacterBase::MoveAlongPath_Lerped(const TArray<FVector>& WorldPoints)
{
	StopPathMove();

	if (WorldPoints.Num() == 0)
	{
		return;
	}

	PendingPathPoints = WorldPoints;
	CurrentPathIndex = 0;
	bIsMovingAlongPath = true;
}

void ACharacterBase::TickPathMove(float DeltaSeconds)
{
	if (!PendingPathPoints.IsValidIndex(CurrentPathIndex))
	{
		StopPathMove();
		return;
	}

	const FVector CurrentLocation = GetActorLocation();
	const FVector Target = PendingPathPoints[CurrentPathIndex];

	const float Dist = FVector::Dist(CurrentLocation, Target);
	if (Dist <= AcceptRadius)
	{
		SetActorLocation(Target);

		CurrentPathIndex++;
		if (!PendingPathPoints.IsValidIndex(CurrentPathIndex))
		{
			FinishPathMove();
		}
		return;
	}

	const FVector NewLocation =
		FMath::VInterpConstantTo(CurrentLocation, Target, DeltaSeconds, MoveSpeedUnitsPerSec);

	SetActorLocation(NewLocation);
}

void ACharacterBase::StopPathMove()
{
	bIsMovingAlongPath = false;
	PendingPathPoints.Reset();
	CurrentPathIndex = INDEX_NONE;
}

void ACharacterBase::FinishPathMove()
{
	bIsMovingAlongPath = false;
	PendingPathPoints.Reset();
	CurrentPathIndex = INDEX_NONE;
	OnPathMoveFinished.Broadcast();
	UE_LOG(LogTemp, Warning, TEXT("[BaseCharacter]: Character broadcasting OnPathMoveFinished"));
}

UMyAbilitySystemComponent* ACharacterBase::GetAbilitySystemComponent()
{
	return AbilitySystemComponent;
}

bool ACharacterBase::IsInExplorationMode()
{
	if (ActiveMode == ExplorationMode)
	{
		return true;
	}
	return false;
}

bool ACharacterBase::IsInBattleMode()
{
	if (ActiveMode == BattleMode)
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

void ACharacterBase::ResetCamera()
{
	if (USpringArmComponent* Arm = GetCameraBoom())
	{
		Arm->TargetArmLength = ArmLength;
	}

	if (AController* Ctrl = GetController())
	{
		Ctrl->SetControlRotation(ControllerRot);
	}
}

float ACharacterBase::GetExplorationArmLength() const
{
	const USpringArmComponent* Arm = GetCameraBoom();

	return Arm ? Arm->TargetArmLength : ArmLength;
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

	const uint8 AimBit = static_cast<uint8>(1u << static_cast<uint8>(EFacingSource::Aim));

	if (FacingClaims & AimBit)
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

FVector ACharacterBase::GetGroundAlignedLocation(const FVector& GroundLocation) const
{
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	if (!Capsule)
	{
		return GroundLocation;
	}

	FVector AdjustedLocation = GroundLocation;
	AdjustedLocation.Z += Capsule->GetScaledCapsuleHalfHeight();
	return AdjustedLocation;
}
