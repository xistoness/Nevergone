// Copyright Xyzto Works


#include "ActorComponents/ExplorationModeComponent.h"
#include "ActorComponents/ExcursionCommandComponent.h"
#include "ActorComponents/ExcursionCoverComponent.h"
#include "ActorComponents/ExcursionStrikeComponent.h"
#include "ActorComponents/ExcursionPistolComponent.h"
#include "ActorComponents/ExcursionThrowComponent.h"

#include "Nevergone.h"
#include "ActorComponents/InteractableComponent.h"
#include "Characters/CharacterBase.h"
#include "EngineTools/CollisionChannels.h"
#include "Localization/NevergoneGameUserSettings.h"
#include "World/ExcursionNoiseSubsystem.h"

#include "GameFramework/CharacterMovementComponent.h"

UExplorationModeComponent::UExplorationModeComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UExplorationModeComponent::EnterMode()
{
	Super::EnterMode();

	SetComponentTickEnabled(true);

	bSprintRequested = false;
	bSprinting = false;
	bInputSuspended = false;
	RecoveryDelayLeft = 0.0f;
	PantingTimeLeft = 0.0f;

	// A fresh excursion starts rested. Stamina is never saved.
	Stamina = MaxStamina;

	if (UCharacterMovementComponent* Movement = GetMovement())
	{
		Movement->NavAgentProps.bCanCrouch = true;
		Movement->MaxWalkSpeedCrouched = CrouchSpeed;
		Movement->SetCrouchedHalfHeight(CrouchedHalfHeight);
	}

	ApplyMovementSpeed();

	UE_LOG(LogNevergone, Log,
		TEXT("[ExplorationModeComponent] %s entered exploration mode"),
		*GetNameSafe(GetOwner()));
}

void UExplorationModeComponent::ExitMode()
{
	Super::ExitMode();

	SetComponentTickEnabled(false);

	bSprintRequested = false;
	SetSprinting(false);

	bInputSuspended = false;

	if (UExcursionCoverComponent* Cover = GetCoverComponent())
	{
		Cover->ExitCover(ECoverExitReason::ModeEnded);
	}

	CancelHeldAims();

	CancelInteractHold();

	PantingTimeLeft = 0.0f;

	if (ACharacter* Character = GetCharacter())
	{
		if (Character->bIsCrouched)
		{
			Character->UnCrouch();
		}
	}

	if (HighlightedInteractable)
	{
		HighlightedInteractable->SetHighlighted(false);
		HighlightedInteractable = nullptr;
	}

	UE_LOG(LogNevergone, Log,
		TEXT("[ExplorationModeComponent] %s left exploration mode"),
		*GetNameSafe(GetOwner()));
}

void UExplorationModeComponent::TickComponent(float DeltaTime, ELevelTick TickType,
                                              FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bInputSuspended)
	{
		UpdateInteractionTrace();

		UpdateInteractHold(DeltaTime);
	}

	UpdatePeekThrow();

	UpdateStamina(DeltaTime);
	UpdatePanting(DeltaTime);
}

// ---------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------

void UExplorationModeComponent::Input_Move(float Right, float Forward)
{
	// In cover the stick slides, switches or leaves: the cover takes it, and
	// out of cover it only keeps it for the push that enters.
	if (UExcursionCoverComponent* Cover = GetCoverComponent())
	{
		if (Cover->HandleMoveInput(Right, Forward))
		{
			return;
		}
	}

	if (ANevergoneCharacter* Character = Cast<ANevergoneCharacter>(GetOwner()))
	{
		Character->DoMove(Right, Forward);
	}
}

void UExplorationModeComponent::Input_JumpStart()
{
	if (UExcursionCoverComponent* Cover = GetCoverComponent())
	{
		Cover->ExitCover(ECoverExitReason::Jump);
	}

	if (ANevergoneCharacter* Character = Cast<ANevergoneCharacter>(GetOwner()))
	{
		Character->DoJumpStart();
	}
}

void UExplorationModeComponent::Input_JumpStop()
{
	if (ANevergoneCharacter* Character = Cast<ANevergoneCharacter>(GetOwner()))
	{
		Character->DoJumpEnd();
	}
}

void UExplorationModeComponent::Input_SprintPressed()
{
	bSprintRequested = true;

	// Sprint leaves the cover and runs on the same press.
	if (UExcursionCoverComponent* Cover = GetCoverComponent())
	{
		Cover->ExitCover(ECoverExitReason::Sprint);
	}
}

void UExplorationModeComponent::Input_SprintReleased()
{
	bSprintRequested = false;
}

void UExplorationModeComponent::Input_CrouchPressed()
{
	ACharacter* Character = GetCharacter();

	if (!Character)
	{
		return;
	}

	const UNevergoneGameUserSettings* Settings = UNevergoneGameUserSettings::GetNevergoneGameUserSettings();

	// Toggle is the default, and the only behaviour when settings are missing.
	const bool bToggle = !Settings || Settings->IsCrouchToggle();

	// In cover the stance is the cover's height, not the player's. A held
	// button only changes the stance that comes back when the cover ends.
	if (UExcursionCoverComponent* Cover = GetCoverComponent(); Cover && Cover->IsInCover())
	{
		if (!bToggle)
		{
			Cover->SetStanceAfterCover(true);
		}

		return;
	}

	if (bToggle && Character->bIsCrouched)
	{
		Character->UnCrouch();
	}
	else
	{
		Character->Crouch();
	}
}

void UExplorationModeComponent::Input_CrouchReleased()
{
	const UNevergoneGameUserSettings* Settings = UNevergoneGameUserSettings::GetNevergoneGameUserSettings();

	if (UExcursionCoverComponent* Cover = GetCoverComponent(); Cover && Cover->IsInCover())
	{
		if (Settings && !Settings->IsCrouchToggle())
		{
			Cover->SetStanceAfterCover(false);
		}

		return;
	}

	if (Settings && !Settings->IsCrouchToggle())
	{
		if (ACharacter* Character = GetCharacter())
		{
			Character->UnCrouch();
		}
	}
}

void UExplorationModeComponent::Input_InteractPressed()
{
	CancelInteractHold();

	if (!HighlightedInteractable)
	{
		return;
	}

	// A target with a hold action waits for the release or the hold time
	// to know which one the player meant.
	if (HighlightedInteractable->CanInteractHold(GetOwner()))
	{
		PendingHoldTarget = HighlightedInteractable;
		InteractHoldElapsed = 0.0f;

		return;
	}

	HighlightedInteractable->Interact(GetOwner());
}

void UExplorationModeComponent::Input_InteractReleased()
{
	UInteractableComponent* Target = PendingHoldTarget;

	if (!Target)
	{
		return;
	}

	// Released before the hold time: a tap.
	CancelInteractHold();

	Target->Interact(GetOwner());
}

void UExplorationModeComponent::UpdateInteractHold(float DeltaTime)
{
	UInteractableComponent* Target = PendingHoldTarget;

	if (!Target)
	{
		return;
	}

	// Looking away while holding drops the press: neither tap nor hold.
	if (Target != HighlightedInteractable)
	{
		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExplorationModeComponent] %s held interact off %s; dropped"),
			*GetNameSafe(GetOwner()), *GetNameSafe(Target->GetOwner()));

		CancelInteractHold();

		return;
	}

	InteractHoldElapsed += DeltaTime;

	if (InteractHoldElapsed < InteractHoldSeconds)
	{
		return;
	}

	CancelInteractHold();

	Target->InteractHold(GetOwner());
}

void UExplorationModeComponent::CancelInteractHold()
{
	PendingHoldTarget = nullptr;
	InteractHoldElapsed = 0.0f;
}

void UExplorationModeComponent::Input_ThrowPressed()
{
	// One aim at a time: the first one held wins.
	if (const UExcursionCommandComponent* Command = GetCommandComponent(); IsPistolAimed() || (Command && Command->IsAiming()))
	{
		return;
	}

	UExcursionThrowComponent* Throw = GetThrowComponent();

	// In cover the button peeks, wherever there is something to peek from, and
	// does nothing elsewhere. The aim comes with the hold (UpdatePeekThrow).
	if (UExcursionCoverComponent* Cover = GetCoverComponent(); Cover && Cover->IsInCover())
	{
		bPeekThrowRequested = !(Throw && Throw->IsRingOpen()) && Cover->BeginPeek();

		return;
	}

	if (Throw)
	{
		Throw->BeginAim();
	}
}

void UExplorationModeComponent::Input_ThrowReleased()
{
	bPeekThrowRequested = false;

	UExcursionCoverComponent* Cover = GetCoverComponent();

	if (UExcursionThrowComponent* Throw = GetThrowComponent())
	{
		// The peek may have ended on this same frame, before the aim noticed:
		// then there is no point to throw from.
		if (Throw->IsAimingFromPeek() && !(Cover && Cover->CanThrowFromPeek()))
		{
			Throw->CancelAim();
		}
		else
		{
			Throw->ReleaseAim();
		}
	}

	// After the throw, which leaves from the peek. The pistol's own goes on.
	if (Cover && !IsPistolAimed())
	{
		Cover->ReleasePeek();
	}
}

void UExplorationModeComponent::UpdatePeekThrow()
{
	UExcursionThrowComponent* Throw = GetThrowComponent();

	const UExcursionCoverComponent* Cover = GetCoverComponent();

	if (!Throw || !Cover)
	{
		return;
	}

	if (Throw->IsAimingFromPeek())
	{
		if (!Cover->CanThrowFromPeek())
		{
			Throw->CancelAim();
		}

		return;
	}

	if (!Cover->IsPeeking())
	{
		bPeekThrowRequested = false;
	}
	else if (bPeekThrowRequested && Cover->CanThrowFromPeek())
	{
		// Once per press: with nothing to throw it goes on as a peek.
		bPeekThrowRequested = false;

		Throw->BeginAim(EThrowStance::CoverPeek);
	}
}

void UExplorationModeComponent::Input_CommandPressed()
{
	// One aim at a time: the first one held wins.
	if (const UExcursionThrowComponent* Throw = GetThrowComponent(); IsPistolAimed() || (Throw && (Throw->IsAiming() || Throw->IsRingOpen())))
	{
		return;
	}

	if (UExcursionCommandComponent* Command = GetCommandComponent())
	{
		Command->BeginAim();

		if (Command->IsAiming())
		{
			if (UExcursionCoverComponent* Cover = GetCoverComponent())
			{
				Cover->ExitCover(ECoverExitReason::Aim);
			}
		}
	}
}

void UExplorationModeComponent::Input_CommandReleased()
{
	if (UExcursionCommandComponent* Command = GetCommandComponent())
	{
		Command->ReleaseAim();
	}
}

void UExplorationModeComponent::Input_StrikePressed()
{
	const ACharacter* Character = GetCharacter();

	UExcursionStrikeComponent* Strike = Character ? Character->FindComponentByClass<UExcursionStrikeComponent>() : nullptr;

	if (!Strike)
	{
		return;
	}

	const UExcursionThrowComponent* Throw = GetThrowComponent();

	const UExcursionCommandComponent* Command = GetCommandComponent();

	const UCharacterMovementComponent* Movement = GetMovement();

	FStrikeSituation Situation;
	Situation.bInputSuspended = bInputSuspended;
	Situation.bInCover = IsInCover();
	Situation.bAiming = IsPistolAimed() || (Throw && Throw->IsAiming()) || (Command && Command->IsAiming());
	Situation.bRingOpen = Throw && Throw->IsRingOpen();
	Situation.bInAir = Movement && Movement->IsFalling();
	Situation.Stamina = Stamina;

	Strike->Describe(Situation);

	const EStrikeRefusal Refusal = StrikeRules::GetRefusal(Situation);

	if (Refusal != EStrikeRefusal::None)
	{
		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExplorationModeComponent] %s cannot strike: %s"),
			*GetNameSafe(GetOwner()), *UEnum::GetValueAsString(Refusal));

		return;
	}

	SpendStamina(Situation.StaminaCost);

	Strike->Strike();
}

// ---------------------------------------------------------------------------
// The pistol
// ---------------------------------------------------------------------------

UExcursionPistolComponent* UExplorationModeComponent::GetPistol() const
{
	return GetOwner() ? GetOwner()->FindComponentByClass<UExcursionPistolComponent>() : nullptr;
}

bool UExplorationModeComponent::IsPistolAimed() const
{
	const UExcursionPistolComponent* Pistol = GetPistol();

	return Pistol && Pistol->IsAimHeld();
}

bool UExplorationModeComponent::IsToolInHand() const
{
	const UExcursionThrowComponent* Throw = GetThrowComponent();
	const UExcursionCommandComponent* Command = GetCommandComponent();

	return bPeekThrowRequested || (Throw && (Throw->IsAiming() || Throw->IsRingOpen())) || (Command && Command->IsAiming());
}

void UExplorationModeComponent::Input_DrawPressed()
{
	if (UExcursionPistolComponent* Pistol = GetPistol(); Pistol && !bInputSuspended && !IsToolInHand())
	{
		Pistol->SetDrawn(!Pistol->IsDrawn());
	}
}

void UExplorationModeComponent::Input_FirePressed()
{
	if (UExcursionPistolComponent* Pistol = GetPistol(); Pistol && !bInputSuspended && !IsToolInHand())
	{
		Pistol->SetTrigger(true);
	}
}

void UExplorationModeComponent::Input_FireReleased()
{
	if (UExcursionPistolComponent* Pistol = GetPistol())
	{
		Pistol->SetTrigger(false);
	}
}

void UExplorationModeComponent::Input_AimPressed()
{
	if (UExcursionPistolComponent* Pistol = GetPistol(); Pistol && !bInputSuspended && !IsToolInHand())
	{
		Pistol->SetAiming(true);
	}
}

void UExplorationModeComponent::Input_AimReleased()
{
	if (UExcursionPistolComponent* Pistol = GetPistol())
	{
		Pistol->SetAiming(false);
	}
}

void UExplorationModeComponent::Input_ReloadPressed()
{
	if (UExcursionPistolComponent* Pistol = GetPistol(); Pistol && !bInputSuspended)
	{
		Pistol->Reload();
	}
}

void UExplorationModeComponent::Input_ToolRingPressed()
{
	if (IsPistolAimed())
	{
		return;
	}

	// The ring ends an aim in progress, the throw's and the command's.
	if (UExcursionCommandComponent* Command = GetCommandComponent())
	{
		Command->CancelAim();
	}

	// Which is how a held peek ends without throwing.
	if (UExcursionCoverComponent* Cover = GetCoverComponent())
	{
		Cover->EndPeek();
	}

	if (UExcursionThrowComponent* Throw = GetThrowComponent())
	{
		Throw->OpenRing();
	}
}

void UExplorationModeComponent::Input_ToolRingReleased()
{
	if (UExcursionThrowComponent* Throw = GetThrowComponent())
	{
		Throw->CloseRing();
	}
}

void UExplorationModeComponent::Input_ToolRingPoint(const FVector2D& Delta)
{
	if (UExcursionThrowComponent* Throw = GetThrowComponent())
	{
		Throw->PointRing(Delta);
	}
}

void UExplorationModeComponent::Input_ToolRingStick(const FVector2D& Stick)
{
	if (UExcursionThrowComponent* Throw = GetThrowComponent())
	{
		Throw->PointRingStick(Stick);
	}
}

UExcursionThrowComponent* UExplorationModeComponent::GetThrowComponent() const
{
	const AActor* Owner = GetOwner();

	return Owner ? Owner->FindComponentByClass<UExcursionThrowComponent>() : nullptr;
}

UExcursionCommandComponent* UExplorationModeComponent::GetCommandComponent() const
{
	const AActor* Owner = GetOwner();

	return Owner ? Owner->FindComponentByClass<UExcursionCommandComponent>() : nullptr;
}

UExcursionCoverComponent* UExplorationModeComponent::GetCoverComponent() const
{
	const AActor* Owner = GetOwner();

	return Owner ? Owner->FindComponentByClass<UExcursionCoverComponent>() : nullptr;
}

bool UExplorationModeComponent::IsInCover() const
{
	const UExcursionCoverComponent* Cover = GetCoverComponent();

	return Cover && Cover->IsInCover();
}

void UExplorationModeComponent::CancelHeldAims()
{
	if (UExcursionPistolComponent* Pistol = GetPistol())
	{
		Pistol->LetGo();
	}

	if (UExcursionThrowComponent* Throw = GetThrowComponent())
	{
		Throw->CancelAim();
	}

	if (UExcursionCommandComponent* Command = GetCommandComponent())
	{
		Command->CancelAim();
	}
}

void UExplorationModeComponent::SetInputSuspended(bool bSuspended)
{
	if (bInputSuspended == bSuspended)
	{
		return;
	}

	bInputSuspended = bSuspended;

	if (bInputSuspended)
	{
		// A sprint held when the UI opened must not resume by itself when it
		// closes.
		bSprintRequested = false;
		SetSprinting(false);

		// A screen or a capture takes the body from the player: no cover.
		if (UExcursionCoverComponent* Cover = GetCoverComponent())
		{
			Cover->ExitCover(ECoverExitReason::InputSuspended);
		}

		// Same for a held aim: its release would never arrive, and a screen
		// or a capture is no moment to throw or to give an order.
		CancelHeldAims();

		CancelInteractHold();

		if (HighlightedInteractable)
		{
			HighlightedInteractable->SetHighlighted(false);
			HighlightedInteractable = nullptr;
		}
	}

	UE_LOG(LogNevergone, Log,
		TEXT("[ExplorationModeComponent] %s input %s"),
		*GetNameSafe(GetOwner()), bInputSuspended ? TEXT("suspended") : TEXT("resumed"));
}

// ---------------------------------------------------------------------------
// Stamina
// ---------------------------------------------------------------------------

float UExplorationModeComponent::GetStaminaFraction() const
{
	return MaxStamina > 0.0f ? Stamina / MaxStamina : 0.0f;
}

void UExplorationModeComponent::UpdateStamina(float DeltaTime)
{
	ACharacter* Character = GetCharacter();

	if (!Character)
	{
		return;
	}

	// A sprint held when the survivor took cover is not a sprint until it
	// leaves: pressing it again is what leaves and runs.
	const bool bSprintWanted = bSprintRequested && !IsInCover() && !IsPistolAimed();

	// Sprinting out of a crouch stands the survivor up first.
	if (bSprintWanted && Character->bIsCrouched && Stamina >= MinStaminaToSprint)
	{
		Character->UnCrouch();
	}

	// Holding the button while standing still neither sprints nor drains.
	const bool bMoving = Character->GetVelocity().Size2D() > 10.0f;

	const bool bWantsSprint = bSprintWanted && bMoving && !Character->bIsCrouched;

	if (!bSprinting && bWantsSprint && Stamina >= MinStaminaToSprint)
	{
		SetSprinting(true);
	}
	else if (bSprinting && !bWantsSprint)
	{
		SetSprinting(false);
	}

	if (bSprinting)
	{
		Stamina -= StaminaDrainPerSecond * DeltaTime;

		RecoveryDelayLeft = StaminaRecoveryDelaySeconds;

		if (Stamina <= 0.0f)
		{
			Stamina = 0.0f;

			SetSprinting(false);

			StartPanting();
		}

		return;
	}

	if (RecoveryDelayLeft > 0.0f)
	{
		RecoveryDelayLeft -= DeltaTime;

		return;
	}

	Stamina = FMath::Min(MaxStamina, Stamina + StaminaRecoveryPerSecond * DeltaTime);
}

void UExplorationModeComponent::SetMaxStamina(float Amount)
{
	MaxStamina = FMath::Max(1.0f, Amount);
	Stamina = MaxStamina;
}

FExcursionAptitude UExplorationModeComponent::GetAptitudeOf(const AActor* Actor)
{
	const UExplorationModeComponent* Mode = Actor ? Actor->FindComponentByClass<UExplorationModeComponent>() : nullptr;

	return Mode ? Mode->Aptitude : FExcursionAptitude();
}

void UExplorationModeComponent::SpendStamina(float Amount)
{
	Stamina = FMath::Max(0.0f, Stamina - Amount);

	RecoveryDelayLeft = StaminaRecoveryDelaySeconds;

	if (Stamina <= 0.0f)
	{
		SetSprinting(false);

		StartPanting();
	}
}

void UExplorationModeComponent::StartPanting()
{
	PantingTimeLeft = PantingDurationSeconds;

	// Emit on the next tick rather than after a full interval.
	NextPantingIn = 0.0f;

	UE_LOG(LogNevergone, Log,
		TEXT("[ExplorationModeComponent] %s ran out of stamina and started panting"),
		*GetNameSafe(GetOwner()));
}

void UExplorationModeComponent::UpdatePanting(float DeltaTime)
{
	if (PantingTimeLeft <= 0.0f)
	{
		return;
	}

	PantingTimeLeft -= DeltaTime;

	NextPantingIn -= DeltaTime;

	if (NextPantingIn > 0.0f)
	{
		return;
	}

	NextPantingIn = PantingIntervalSeconds;

	AActor* Owner = GetOwner();

	if (UExcursionNoiseSubsystem* Noise = UExcursionNoiseSubsystem::Get(this))
	{
		// Breathing has no surface: it does not come off the floor.
		Noise->EmitNoise(PantingNoise, Owner->GetActorLocation(), Owner);
	}
}

bool UExplorationModeComponent::AllowsCover() const
{
	if (bInputSuspended || IsPistolAimed())
	{
		return false;
	}

	const UExcursionThrowComponent* Throw = GetThrowComponent();

	if (Throw && (Throw->IsAiming() || Throw->IsRingOpen()))
	{
		return false;
	}

	const UExcursionCommandComponent* Command = GetCommandComponent();

	return !(Command && Command->IsAiming());
}

void UExplorationModeComponent::EndSprint()
{
	SetSprinting(false);
}

void UExplorationModeComponent::SetSprinting(bool bNewSprinting)
{
	if (bSprinting == bNewSprinting)
	{
		return;
	}

	bSprinting = bNewSprinting;

	ApplyMovementSpeed();

	UE_LOG(LogNevergone, Verbose,
		TEXT("[ExplorationModeComponent] %s sprinting: %d (stamina %.0f)"),
		*GetNameSafe(GetOwner()), bSprinting ? 1 : 0, Stamina);
}

void UExplorationModeComponent::ApplyMovementSpeed()
{
	if (UCharacterMovementComponent* Movement = GetMovement())
	{
		Movement->MaxWalkSpeed = bSprinting ? SprintSpeed : WalkSpeed;
	}
}

ACharacter* UExplorationModeComponent::GetCharacter() const
{
	return Cast<ACharacter>(GetOwner());
}

UCharacterMovementComponent* UExplorationModeComponent::GetMovement() const
{
	const ACharacter* Character = GetCharacter();

	return Character ? Character->GetCharacterMovement() : nullptr;
}

// ---------------------------------------------------------------------------
// Interaction
// ---------------------------------------------------------------------------

void UExplorationModeComponent::UpdateInteractionTrace()
{
	// Get camera direction only
	ACharacter* Owner = Cast<ACharacter>(GetOwner());
	
	if (!Owner) { return; }

	// Only the player's survivor looks for things to interact with. A
	// follower runs this same component and would otherwise light up
	// everything it walks past.
	if (!Owner->IsPlayerControlled())
	{
		if (HighlightedInteractable)
		{
			HighlightedInteractable->SetHighlighted(false);
			HighlightedInteractable = nullptr;
		}

		return;
	}

	if (!Owner->GetController()) { return; }
	
	FVector CameraLocation;
	FRotator CameraRotation;
	Owner->GetController()->GetPlayerViewPoint(CameraLocation, CameraRotation);
	const FVector TraceDirection = CameraRotation.Vector();

	const FVector TraceStart = Owner->GetMesh()->GetSocketLocation(TEXT("HeadSocket"));
	const FVector TraceEnd = TraceStart + (TraceDirection * MaxInteractionDistance);

	FHitResult Hit;
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(Owner);

	const bool bHit = GetWorld()->LineTraceSingleByChannel(
		Hit,
		TraceStart,
		TraceEnd,
		NevergoneCollision::Interactable,
		Params
	);

	UInteractableComponent* NewInteractable = nullptr;

	if (bHit && Hit.GetActor())
	{
		NewInteractable =
			Hit.GetActor()->FindComponentByClass<UInteractableComponent>();
	}

	// If highlight target changed
	if (NewInteractable != HighlightedInteractable)
	{
		// Clear previous highlight
		if (HighlightedInteractable)
		{
			HighlightedInteractable->SetHighlighted(false);
		}

		HighlightedInteractable = NewInteractable;

		// Apply new highlight
		if (HighlightedInteractable)
		{
			HighlightedInteractable->SetHighlighted(true);
		}
	}
}
