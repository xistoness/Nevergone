// Copyright Xyzto Works

#include "Characters/AnimInstances/SurvivorAnimInstance.h"

#include "Nevergone.h"
#include "ActorComponents/ExcursionCoverComponent.h"
#include "ActorComponents/ExplorationModeComponent.h"
#include "Characters/CharacterBase.h"
#include "Types/SurvivorAnimRules.h"

#include "GameFramework/CharacterMovementComponent.h"

void USurvivorAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();

	OwningSurvivor = Cast<ACharacterBase>(TryGetPawnOwner());

	if (!OwningSurvivor.IsValid())
	{
		// Expected inside the AnimBP preview window, where there is no pawn.
		// A warning in PIE means the AnimBP was assigned to the wrong class.
		UE_LOG(LogNevergone, Verbose,
			TEXT("[SurvivorAnimInstance] %s has no ACharacterBase owner"),
			*GetNameSafe(this));
	}
}

void USurvivorAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	const ACharacterBase* Survivor = OwningSurvivor.Get();

	if (!Survivor)
	{
		return;
	}

	const FVector Velocity = Survivor->GetVelocity();

	GroundSpeed = Velocity.Size2D();

	bIsMoving = GroundSpeed > MovingSpeedThreshold;

	Direction = SurvivorAnimRules::MovementDirection(Velocity, Survivor->GetActorRotation().Yaw, MovingSpeedThreshold);

	bIsCrouched = Survivor->bIsCrouched;

	if (const UCharacterMovementComponent* Movement = Survivor->GetCharacterMovement())
	{
		bIsFalling = Movement->IsFalling();
	}

	const UExcursionCoverComponent* Cover = Survivor->GetCoverComponent();

	bIsInCover = Cover && Cover->IsInCover();

	CoverHeight = Cover ? Cover->GetHeight() : ECoverHeight::None;

	bIsLowCover = CoverHeight == ECoverHeight::Low;

	CoverSlideAxis = Cover ? Cover->GetSlideAxis() : 0.0f;

	bIsSwitchingCover = Cover && Cover->IsSwitching();

	bIsPeeking = Cover && Cover->IsPeeking();

	PeekType = Cover ? Cover->GetPeekType() : ECoverPeekType::None;

	PeekSide = Cover ? Cover->GetPeekSide() : 0.0f;

	// The follower has no input of its own, but it has the same moveset
	// component as the player, so sprint reads from the same place.
	const UExplorationModeComponent* Mode = Survivor->FindComponentByClass<UExplorationModeComponent>();

	bIsSprinting = Mode && Mode->IsSprinting() && !bIsInCover;
}
