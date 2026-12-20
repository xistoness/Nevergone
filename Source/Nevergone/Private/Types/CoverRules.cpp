// Copyright Xyzto Works

#include "Types/CoverRules.h"

namespace
{
	// The horizontal part of V, with its length. Zero stays zero.
	FVector2D Flat(const FVector& V, double& OutLength)
	{
		const FVector2D Flat2D(V.X, V.Y);

		OutLength = Flat2D.Size();

		return Flat2D;
	}
}

float CoverRules::AccumulatePush(float Elapsed, bool bPushing, float DeltaTime)
{
	return bPushing ? Elapsed + FMath::Max(0.0f, DeltaTime) : 0.0f;
}

bool CoverRules::HasPushedLongEnough(float Elapsed, float RequiredSeconds)
{
	return Elapsed >= RequiredSeconds;
}

bool CoverRules::IsPushingIntoSurface(const FVector& Move, const FVector& Normal, float MinDot)
{
	double MoveLength = 0.0;
	double NormalLength = 0.0;

	const FVector2D MoveFlat = Flat(Move, MoveLength);
	const FVector2D NormalFlat = Flat(Normal, NormalLength);

	if (MoveLength < UE_KINDA_SMALL_NUMBER || NormalLength < UE_KINDA_SMALL_NUMBER)
	{
		return false;
	}

	const double Dot = FVector2D::DotProduct(MoveFlat, NormalFlat) / (MoveLength * NormalLength);

	return -Dot >= MinDot;
}

bool CoverRules::ShouldExitByStick(const FVector& Move, const FVector& Normal, float Threshold)
{
	double MoveLength = 0.0;
	double NormalLength = 0.0;

	const FVector2D MoveFlat = Flat(Move, MoveLength);
	const FVector2D NormalFlat = Flat(Normal, NormalLength);

	if (MoveLength < UE_KINDA_SMALL_NUMBER || NormalLength < UE_KINDA_SMALL_NUMBER)
	{
		return false;
	}

	return FVector2D::DotProduct(MoveFlat, NormalFlat) / (MoveLength * NormalLength) >= Threshold;
}

FVector CoverRules::SlideTangent(const FVector& Normal)
{
	// Z cross Normal: a quarter turn to the left of the normal, seen from above.
	const FVector Tangent(-Normal.Y, Normal.X, 0.0);

	return Tangent.GetSafeNormal();
}

float CoverRules::SlideAxis(const FVector& Move, const FVector& Normal)
{
	const FVector Tangent = SlideTangent(Normal);

	return static_cast<float>(FVector::DotProduct(FVector(Move.X, Move.Y, 0.0), Tangent));
}

ECoverHeight CoverRules::ClassifyHeight(bool bBlocksStanding, bool bBlocksCrouched)
{
	if (bBlocksStanding)
	{
		return ECoverHeight::High;
	}

	return bBlocksCrouched ? ECoverHeight::Low : ECoverHeight::None;
}

ECoverHeight CoverRules::ResolveHeight(ECoverHeight Detected, ECoverHeightOverride Override, bool bExcluded)
{
	if (bExcluded)
	{
		return ECoverHeight::None;
	}

	switch (Override)
	{
	case ECoverHeightOverride::Low:
		return ECoverHeight::Low;

	case ECoverHeightOverride::High:
		return ECoverHeight::High;

	default:
		return Detected;
	}
}

bool CoverRules::IsSurfaceUsable(const FVector& Normal, float MaxNormalZ)
{
	return FMath::Abs(Normal.GetSafeNormal().Z) <= MaxNormalZ;
}

bool CoverRules::CanEnter(ECoverHeight Height, bool bSurfaceUsable, bool bBigEnough, bool bInDoorway)
{
	return Height != ECoverHeight::None && bSurfaceUsable && bBigEnough && !bInDoorway;
}

float CoverRules::SpeedIntoSurface(const FVector& Velocity, const FVector& Normal)
{
	const FVector Flat(Normal.X, Normal.Y, 0.0);

	if (Flat.IsNearlyZero())
	{
		return 0.0f;
	}

	return static_cast<float>(FMath::Max(0.0, -FVector::DotProduct(FVector(Velocity.X, Velocity.Y, 0.0), Flat.GetSafeNormal())));
}

int32 CoverRules::PickAdjacent(const FVector& Origin, const FVector& Direction, const TArray<FVector>& Points,
	const TArray<FVector>& Normals, const FVector& CurrentNormal, float MaxDistance, float MinDot,
	float MinSameFacingDot)
{
	const FVector Wanted = FVector(Direction.X, Direction.Y, 0.0).GetSafeNormal();

	if (Wanted.IsNearlyZero())
	{
		return INDEX_NONE;
	}

	if (Normals.Num() != Points.Num())
	{
		return INDEX_NONE;
	}

	const FVector Current = FVector(CurrentNormal.X, CurrentNormal.Y, 0.0).GetSafeNormal();

	int32 Best = INDEX_NONE;

	double BestDistance = 0.0;

	bool bBestSameFacing = false;

	for (int32 Index = 0; Index < Points.Num(); ++Index)
	{
		const FVector Offset = FVector(Points[Index].X - Origin.X, Points[Index].Y - Origin.Y, 0.0);

		const double Distance = Offset.Size();

		if (Distance > MaxDistance || Distance < UE_KINDA_SMALL_NUMBER)
		{
			continue;
		}

		if (FVector::DotProduct(Offset / Distance, Wanted) < MinDot)
		{
			continue;
		}

		const bool bSameFacing = FVector::DotProduct(FVector(Normals[Index].X, Normals[Index].Y, 0.0).GetSafeNormal(), Current)
			>= MinSameFacingDot;

		// Facing like the cover left beats being nearer; between equals, the nearer.
		const bool bBetter = Best == INDEX_NONE
			|| (bSameFacing && !bBestSameFacing)
			|| (bSameFacing == bBestSameFacing && Distance < BestDistance);

		if (bBetter)
		{
			Best = Index;

			BestDistance = Distance;

			bBestSameFacing = bSameFacing;
		}
	}

	return Best;
}

bool CoverRules::IsCoverCandidate(bool bBlocksPawn, bool bPhysicsBody, bool bSpotCountsAsCover)
{
	return bBlocksPawn && (!bPhysicsBody || bSpotCountsAsCover);
}

bool CoverRules::HasSurfaceMoved(const FTransform& Anchor, const FTransform& Current, float MaxDistance,
	float MaxAngleDegrees)
{
	if (FVector::Dist(Anchor.GetLocation(), Current.GetLocation()) > MaxDistance)
	{
		return true;
	}

	const double AngleDegrees = FMath::RadiansToDegrees(Anchor.GetRotation().AngularDistance(Current.GetRotation()));

	return AngleDegrees > MaxAngleDegrees;
}

bool CoverRules::ShouldRestoreByProfile(bool bPreviousNamed, bool bStillCustom, bool bCollisionEnabledUnchanged,
	bool bObjectTypeUnchanged)
{
	return bPreviousNamed && bStillCustom && bCollisionEnabledUnchanged && bObjectTypeUnchanged;
}

float CoverRules::SlideAxisFromVelocity(const FVector& Velocity, const FVector& Normal, float MaxSpeed)
{
	if (MaxSpeed <= 0.0f)
	{
		return 0.0f;
	}

	return FMath::Clamp(SlideAxis(Velocity, Normal) / MaxSpeed, -1.0f, 1.0f);
}

float CoverRules::NextShoulderFraction(float Current, float Free, float DeltaTime, float Speed)
{
	const float Target = FMath::Clamp(Free, 0.0f, 1.0f);

	if (Target <= Current)
	{
		return Target;
	}

	return FMath::Min(Target, Current + FMath::Max(0.0f, DeltaTime) * FMath::Max(0.0f, Speed));
}

const TCHAR* CoverRules::HeightName(ECoverHeight Height)
{
	switch (Height)
	{
	case ECoverHeight::Low:
		return TEXT("low");

	case ECoverHeight::High:
		return TEXT("high");

	default:
		return TEXT("none");
	}
}

const TCHAR* CoverRules::ExitReasonName(ECoverExitReason Reason)
{
	switch (Reason)
	{
	case ECoverExitReason::Stick:
		return TEXT("stick");

	case ECoverExitReason::Sprint:
		return TEXT("sprint");

	case ECoverExitReason::Jump:
		return TEXT("jump");

	case ECoverExitReason::Aim:
		return TEXT("aim");

	case ECoverExitReason::ModeEnded:
		return TEXT("mode ended");

	case ECoverExitReason::InputSuspended:
		return TEXT("input suspended");

	case ECoverExitReason::SurfaceMoved:
		return TEXT("surface moved");

	default:
		return TEXT("forced");
	}
}
