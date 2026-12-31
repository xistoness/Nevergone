// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "AnimNotify_Footstep.generated.h"

class UNoiseDefinition;

// ---------------------------------------------------------------------------
// UAnimNotify_Footstep
//
// Placed on the frame a foot touches the ground. Traces down from the foot
// bone to find the surface, then emits the noise through
// UExcursionNoiseSubsystem, which plays the surface's sound variant and
// reports the noise to enemy hearing.
//
// Each instance references its own definition: the notifies on the walk
// animation point at a walk footstep, the ones on the run animation at a run
// footstep. How far the noise goes is asked of the character: a crouched one
// makes none for the AI, and a walk carries less than a run.
//
// On an exploration enemy the notify plays only the sound, never a noise for
// the AI, and takes it from the enemy's definition
// (UExplorationEnemyDefinition::FootstepNoise): Noise is ignored there.
//
// In blend spaces set Notify Trigger Mode to Highest Weighted Animation when
// more than one animation has footsteps, otherwise each fires its own. When
// only one has them, set All Animations, so its steps still play while another
// (an idle) weighs more.
// ---------------------------------------------------------------------------
UCLASS(meta = (DisplayName = "Footstep (Nevergone)"))
class NEVERGONE_API UAnimNotify_Footstep : public UAnimNotify
{
	GENERATED_BODY()

public:

	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
		const FAnimNotifyEventReference& EventReference) override;

	virtual FString GetNotifyName_Implementation() const override;

	UPROPERTY(EditAnywhere, Category = "Footstep")
	TObjectPtr<UNoiseDefinition> Noise;

	// Bone the surface trace starts from. Falls back to the mesh origin when
	// the bone does not exist on this skeleton.
	UPROPERTY(EditAnywhere, Category = "Footstep")
	FName FootBone = TEXT("foot_l");

	// How far below the bone the trace looks for ground, in centimetres.
	UPROPERTY(EditAnywhere, Category = "Footstep", meta = (ClampMin = "1.0"))
	float TraceDepth = 60.0f;
};
