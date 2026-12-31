// Copyright Xyzto Works

#include "Characters/ExcursionSurvivorNPC.h"

#include "Nevergone.h"
#include "Characters/PlayerControllers/ExcursionSurvivorController.h"

#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

AExcursionSurvivorNPC::AExcursionSurvivorNPC()
{
	// Placed survivors must be possessed in the level, not only when spawned.
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	AIControllerClass = AExcursionSurvivorController::StaticClass();
}

void AExcursionSurvivorNPC::BeginPlay()
{
	Super::BeginPlay();

	// Entering the mode is what applies the speeds and the crouched height to
	// the movement component and starts stamina full, exactly as it does for
	// the player's survivor.
	EnableExplorationMode();

	// The navigation agent has to cover the biggest capsule that walks the navmesh,
	// and Blueprints can override the C++ default.
	UE_LOG(LogNevergone, Verbose,
		TEXT("[ExcursionSurvivorNPC] %s capsule: radius %.1f, half height %.1f"),
		*GetNameSafe(this),
		GetCapsuleComponent()->GetScaledCapsuleRadius(), GetCapsuleComponent()->GetScaledCapsuleHalfHeight());

	UE_LOG(LogNevergone, Log,
		TEXT("[ExcursionSurvivorNPC] %s ready, waiting to be recruited"),
		*GetNameSafe(this));
}

void AExcursionSurvivorNPC::Interact_Implementation(AActor* Interactor)
{
	if (SurvivorState == EExcursionSurvivorState::Dead)
	{
		return;
	}

	if (!IsRecruited())
	{
		if (AExcursionSurvivorController* Mind = Cast<AExcursionSurvivorController>(GetController()))
		{
			Mind->HandleSpokenTo();
		}

		// Not recruited yet: talking is the only way in.
		Super::Interact_Implementation(Interactor);

		return;
	}

	ToggleFollow();
}

void AExcursionSurvivorNPC::Recruit()
{
	if (IsRecruited())
	{
		UE_LOG(LogNevergone, Verbose,
			TEXT("[ExcursionSurvivorNPC] %s is already recruited; Recruit ignored"),
			*GetNameSafe(this));

		return;
	}

	SetSurvivorState(EExcursionSurvivorState::Following);
}

void AExcursionSurvivorNPC::ToggleFollow()
{
	switch (SurvivorState)
	{
	case EExcursionSurvivorState::Following:
		SetSurvivorState(EExcursionSurvivorState::Waiting);
		break;

	case EExcursionSurvivorState::Waiting:
	case EExcursionSurvivorState::Ordered:
		SetSurvivorState(EExcursionSurvivorState::Following);
		break;

	default:
		UE_LOG(LogNevergone, Warning,
			TEXT("[ExcursionSurvivorNPC] %s cannot toggle follow before being recruited"),
			*GetNameSafe(this));
		break;
	}
}

void AExcursionSurvivorNPC::FollowAgain()
{
	if (!IsRecruited())
	{
		UE_LOG(LogNevergone, Warning,
			TEXT("[ExcursionSurvivorNPC] %s cannot be called before being recruited"),
			*GetNameSafe(this));

		return;
	}

	SetSurvivorState(EExcursionSurvivorState::Following);
}

void AExcursionSurvivorNPC::GiveOrder(const FFollowerOrder& Order)
{
	if (!IsRecruited())
	{
		UE_LOG(LogNevergone, Warning,
			TEXT("[ExcursionSurvivorNPC] %s cannot take orders before being recruited"),
			*GetNameSafe(this));

		return;
	}

	SetSurvivorState(EExcursionSurvivorState::Ordered);

	OnOrderGiven.Broadcast(this, Order);
}

void AExcursionSurvivorNPC::FinishOrder(bool bFollow)
{
	if (SurvivorState == EExcursionSurvivorState::Ordered)
	{
		SetSurvivorState(bFollow ? EExcursionSurvivorState::Following : EExcursionSurvivorState::Waiting);
	}
}

void AExcursionSurvivorNPC::MarkDead()
{
	if (SurvivorState == EExcursionSurvivorState::Dead)
	{
		return;
	}

	// Leaving the mode stops the stamina tick, so a corpse never pants.
	SetMode(nullptr);

	SetSurvivorState(EExcursionSurvivorState::Dead);
}

void AExcursionSurvivorNPC::SetHoldingDoor(bool bHolding)
{
	bHoldingDoor = bHolding;

	if (!HoldDoorMontage)
	{
		if (bHolding)
		{
			UE_LOG(LogNevergone, Verbose,
				TEXT("[ExcursionSurvivorNPC] %s has no HoldDoorMontage; holds the door without animation"),
				*GetNameSafe(this));
		}

		return;
	}

	if (bHolding)
	{
		PlayAnimMontage(HoldDoorMontage);
	}
	else
	{
		StopAnimMontage(HoldDoorMontage);
	}
}

bool AExcursionSurvivorNPC::IsSurvivorBody(const AActor* Actor)
{
	if (const AExcursionSurvivorNPC* Survivor = Cast<AExcursionSurvivorNPC>(Actor))
	{
		return Survivor->IsRecruited();
	}

	const APawn* Pawn = Cast<APawn>(Actor);

	return Pawn && Pawn->IsPlayerControlled();
}

bool AExcursionSurvivorNPC::IsPlaceTaken(const FVector& Place) const
{
	// Two bodies side by side.
	constexpr float Room = 90.0f;

	TArray<AActor*> Bodies;

	GatherSurvivorBodies(GetWorld(), Bodies);

	return Bodies.ContainsByPredicate([this, &Place](const AActor* Body)
	{
		return Body != this && FVector::Dist2D(Body->GetActorLocation(), Place) < Room;
	});
}

void AExcursionSurvivorNPC::GatherSurvivorBodies(const UWorld* World, TArray<AActor*>& OutBodies)
{
	OutBodies.Reset();

	if (!World)
	{
		return;
	}

	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PlayerController = It->Get();

		if (APawn* PlayerPawn = PlayerController ? PlayerController->GetPawn() : nullptr)
		{
			OutBodies.Add(PlayerPawn);
		}
	}

	for (TActorIterator<AExcursionSurvivorNPC> It(World); It; ++It)
	{
		if (It->IsRecruited())
		{
			OutBodies.Add(*It);
		}
	}
}

void AExcursionSurvivorNPC::SetSurvivorState(EExcursionSurvivorState NewState)
{
	if (SurvivorState == NewState)
	{
		return;
	}

	const EExcursionSurvivorState OldState = SurvivorState;

	SurvivorState = NewState;

	UE_LOG(LogNevergone, Log,
		TEXT("[ExcursionSurvivorNPC] %s state %s -> %s"),
		*GetNameSafe(this),
		*UEnum::GetValueAsString(OldState),
		*UEnum::GetValueAsString(NewState));

	OnSurvivorStateChanged.Broadcast(this, NewState);
}
