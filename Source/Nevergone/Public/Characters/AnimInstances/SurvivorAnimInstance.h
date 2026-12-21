// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Types/CoverRules.h"
#include "SurvivorAnimInstance.generated.h"

class ACharacterBase;

// ---------------------------------------------------------------------------
// USurvivorAnimInstance
//
// Base class for the AnimBP of every survivor body: the one the player
// controls and AExcursionSurvivorNPC, both ACharacterBase. All the thinking
// happens here; the Blueprint that derives from it holds only the state
// machine, the blend space and the asset references, with nothing left in its
// Event Graph.
//
// The AnimBP of a survivor must be reparented to this class, otherwise the
// state machine has no variables to read and the survivor T-poses.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API USurvivorAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:

	virtual void NativeInitializeAnimation() override;

	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

protected:

	// --- Locomotion ---

	// Horizontal speed in cm/s. Drives the locomotion blend space.
	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	float GroundSpeed = 0.0f;

	// Whether the body moves at all, above the drift a stopped one keeps.
	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	bool bIsMoving = false;

	// The angle between where the body faces and where it moves, in degrees
	// from -180 to 180: 0 straight ahead, positive to the right.
	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	float Direction = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	bool bIsCrouched = false;

	// Whether the body is airborne (a jump or a fall).
	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	bool bIsFalling = false;

	// Whether the body is running: sprint on, and not in cover.
	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	bool bIsSprinting = false;

	// --- Cover ---

	// True from the moment the survivor is in cover, switching included.
	UPROPERTY(BlueprintReadOnly, Category = "Cover")
	bool bIsInCover = false;

	// High (a wall, standing) or Low (furniture, crouched). None out of cover.
	UPROPERTY(BlueprintReadOnly, Category = "Cover")
	ECoverHeight CoverHeight = ECoverHeight::None;

	// The same as CoverHeight == Low, for a state machine that wants a bool.
	UPROPERTY(BlueprintReadOnly, Category = "Cover")
	bool bIsLowCover = false;

	// How fast the survivor slides along the cover, -1 to 1, zero when still.
	// Positive is the survivor's right (it faces out of the cover).
	UPROPERTY(BlueprintReadOnly, Category = "Cover")
	float CoverSlideAxis = 0.0f;

	// True while the survivor walks to another cover.
	UPROPERTY(BlueprintReadOnly, Category = "Cover")
	bool bIsSwitchingCover = false;

	// True while the survivor peeks out of cover, quick or held.
	UPROPERTY(BlueprintReadOnly, Category = "Cover")
	bool bIsPeeking = false;

	// Past an edge, over the top or through a slit. None when not peeking.
	UPROPERTY(BlueprintReadOnly, Category = "Cover")
	ECoverPeekType PeekType = ECoverPeekType::None;

	// 1 to the survivor's right, -1 to its left, 0 over the top.
	UPROPERTY(BlueprintReadOnly, Category = "Cover")
	float PeekSide = 0.0f;

private:

	// Below this speed (cm/s) a body counts as stopped: above the residual drift
	// a stopped character keeps for a few frames, below anything a walk cycle
	// should play for.
	static constexpr float MovingSpeedThreshold = 3.0f;

	TWeakObjectPtr<ACharacterBase> OwningSurvivor;
};
