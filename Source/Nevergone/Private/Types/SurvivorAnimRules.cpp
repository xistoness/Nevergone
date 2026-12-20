// Copyright Xyzto Works

#include "Types/SurvivorAnimRules.h"

float SurvivorAnimRules::MovementDirection(const FVector& Velocity, float FacingYawDegrees, float MinSpeed)
{
	const FVector2D Flat(Velocity.X, Velocity.Y);

	if (Flat.Size() <= FMath::Max(MinSpeed, UE_KINDA_SMALL_NUMBER))
	{
		return 0.0f;
	}

	const double MoveYaw = FMath::RadiansToDegrees(FMath::Atan2(Flat.Y, Flat.X));

	return static_cast<float>(FMath::UnwindDegrees(MoveYaw - FacingYawDegrees));
}
