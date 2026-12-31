// Copyright Xyzto Works


#include "Data/ExplorationEnemyDefinition.h"

float UExplorationEnemyDefinition::GetConfirmPace(float Distance, bool bCrouched) const
{
	const float Far = FMath::GetMappedRangeValueClamped(FVector2f(FullPaceDistance, FMath::Max(SightRadius, FullPaceDistance + 1.0f)), FVector2f(0.0f, 1.0f), Distance);

	return 1.0f / (FMath::Lerp(1.0f, FMath::Max(1.0f, FarConfirmScale), Far) * (bCrouched ? FMath::Max(1.0f, CrouchedConfirmScale) : 1.0f));
}

#if WITH_EDITOR
#include "Nevergone.h"
#include "Data/NoiseDefinition.h"
#include "Misc/DataValidation.h"

#define LOCTEXT_NAMESPACE "ExplorationEnemyDefinition"

EDataValidationResult UExplorationEnemyDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	if (LoseSightRadius < SightRadius)
	{
		Context.AddError(LOCTEXT("LoseSightTooSmall",
			"LoseSightRadius must be greater than or equal to SightRadius, otherwise the enemy flickers between Chase and Patrol."));

		Result = EDataValidationResult::Invalid;
	}

	if (ChaseSpeed < PatrolSpeed)
	{
		Context.AddWarning(LOCTEXT("ChaseSlowerThanPatrol",
			"ChaseSpeed is lower than PatrolSpeed. The enemy will slow down when it spots the survivor."));
	}

	if (TrackingGraceSeconds >= MemorySeconds)
	{
		Context.AddWarning(LOCTEXT("GraceExceedsMemory",
			"TrackingGraceSeconds is not shorter than MemorySeconds. The enemy will give up the chase while it still knows where the survivor is."));
	}
	
	for (int32 Index = 0; Index < VisualVariants.Num(); ++Index)
	{
		if (!VisualVariants[Index].IsUsable())
		{
			Context.AddError(FText::Format(
				LOCTEXT("EmptyVariant", "VisualVariants[{0}] has no mesh assigned."),
				FText::AsNumber(Index)));

			Result = EDataValidationResult::Invalid;
		}
	}

	if (ChaseSignal.Noise && !ChaseSignal.Noise->ReportsToAI())
	{
		Context.AddWarning(LOCTEXT("SilentScream",
			"ChaseSignal.Noise has zero Loudness. The scream is heard by the player but by no other enemy."));
	}

	if (ChaseSignal.Noise && ChaseSignal.Noise->NoiseTag != TAG_Noise_Scream.GetTag())
	{
		Context.AddWarning(LOCTEXT("ScreamWithoutTag",
			"ChaseSignal.Noise is not tagged Noise.Scream. Other enemies only react to enemy noise with that tag."));
	}

	if (KnockSignal.Noise && KnockSignal.Noise->NoiseTag != TAG_Noise_DoorKnock.GetTag())
	{
		Context.AddWarning(LOCTEXT("KnockWithoutTag",
			"KnockSignal.Noise is not tagged Noise.DoorKnock. Other enemies will not come to investigate the knocking."));
	}

	if (BreakSignal.Noise && BreakSignal.Noise->NoiseTag != TAG_Noise_DoorBreak.GetTag())
	{
		Context.AddWarning(LOCTEXT("BreakWithoutTag",
			"BreakSignal.Noise is not tagged Noise.DoorBreak. Other enemies will not come to investigate the broken door."));
	}

	return Result;
}

#undef LOCTEXT_NAMESPACE
#endif