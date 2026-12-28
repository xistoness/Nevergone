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

ECoverEntry CoverRules::ResolveEntry(float ArrivalSpeed, float NoisySpeed, bool bKnockable)
{
	if (ArrivalSpeed < NoisySpeed)
	{
		return ECoverEntry::Silent;
	}

	return bKnockable ? ECoverEntry::Knocks : ECoverEntry::Noisy;
}

void FCoverArrivalLog::Add(float Speed, double Now)
{
	Samples.RemoveAll([Now](const FSample& Sample)
	{
		return Now - Sample.Time > LifetimeSeconds;
	});

	Samples.Add({ Now, Speed });
}

float FCoverArrivalLog::GetPeak(double Now, double Window) const
{
	float Peak = 0.0f;

	for (int32 Index = Samples.Num() - 1; Index >= 0 && Now - Samples[Index].Time <= Window; --Index)
	{
		Peak = FMath::Max(Peak, Samples[Index].Speed);
	}

	return Peak;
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

float CoverRules::SlideShare(float Room, float SlowDistance, float Least)
{
	if (Room <= 0.0f)
	{
		return 0.0f;
	}

	return SlowDistance > 0.0f ? FMath::Clamp(Room / SlowDistance, FMath::Min(Least, 1.0f), 1.0f) : 1.0f;
}

TOptional<float> CoverRules::Median(TArray<float, TInlineAllocator<8>> Values)
{
	if (Values.IsEmpty())
	{
		return TOptional<float>();
	}

	Values.Sort();

	return Values[(Values.Num() - 1) / 2];
}

FVector CoverRules::CameraShift(const FVector& Normal, const FVector& CameraRight, float Along, float Up)
{
	const FVector Tangent = SlideTangent(Normal);

	return Tangent * (Along * FMath::Abs(FVector::DotProduct(Tangent, CameraRight))) + FVector(0.0, 0.0, Up);
}

FRotator CoverRules::LookStep(const FRotator& Current, const FRotator& Target, float DeltaTime, float Speed, float MaxRate)
{
	const FRotator Left = (Target - Current).GetNormalized();

	const double Share = FMath::Clamp(DeltaTime * Speed, 0.0f, 1.0f);

	const double Most = FMath::Max(0.0f, MaxRate * DeltaTime);

	return FRotator(FMath::Clamp(Left.Pitch * Share, -Most, Most), FMath::Clamp(Left.Yaw * Share, -Most, Most), 0.0);
}

bool CoverRules::IsSameStick(const FVector2D& Held, const FVector2D& Now, float MaxAngle)
{
	return FVector2D::DotProduct(Held.GetSafeNormal(), Now.GetSafeNormal()) >= FMath::Cos(FMath::DegreesToRadians(MaxAngle));
}

float CoverRules::HiddenCameraUp(float Wanted, float CameraZ, float Top, float BelowTop, float Lowest)
{
	return FMath::Min(Wanted, FMath::Max(Top - BelowTop, Lowest) - CameraZ);
}

float CoverRules::FitClearance(float Radius, float Penetration, float MinStep, float Least)
{
	return FMath::Max(Least, Radius - FMath::Max(Penetration, MinStep));
}

bool CoverRules::IsPressedAgainst(float SpeedInto, float MaxSpeed)
{
	return SpeedInto <= MaxSpeed;
}

int32 CoverRules::PickSlit(const FVector& Origin, const FVector& Tangent, const TArray<FVector>& Points,
	const TArray<float>& HalfWidths, float Reach, float MaxDepth, float& OutOffset)
{
	OutOffset = 0.0f;

	const FVector Along = FVector(Tangent.X, Tangent.Y, 0.0).GetSafeNormal();

	if (Along.IsNearlyZero() || Points.Num() != HalfWidths.Num())
	{
		return INDEX_NONE;
	}

	int32 Best = INDEX_NONE;

	for (int32 Index = 0; Index < Points.Num(); ++Index)
	{
		const FVector Offset(Points[Index].X - Origin.X, Points[Index].Y - Origin.Y, 0.0);

		const double Side = FVector::DotProduct(Offset, Along);

		const double Depth = (Offset - Along * Side).Size();

		if (FMath::Abs(Side) - HalfWidths[Index] > Reach || Depth > MaxDepth)
		{
			continue;
		}

		if (Best == INDEX_NONE || FMath::Abs(Side) < FMath::Abs(OutOffset))
		{
			Best = Index;

			OutOffset = static_cast<float>(Side);
		}
	}

	return Best;
}

FCoverPeekSpot CoverRules::ResolvePeek(ECoverHeight Height, float RightEdge, float LeftEdge, float EdgeReach,
	const TOptional<float>& SlitOffset, float PushedSide)
{
	FCoverPeekSpot Spot;

	if (Height == ECoverHeight::None)
	{
		return Spot;
	}

	const float NearestEdge = FMath::Min(RightEdge, LeftEdge);

	const bool bAtEdge = Height == ECoverHeight::High && NearestEdge <= EdgeReach;

	if (SlitOffset.IsSet() && (!bAtEdge || FMath::Abs(SlitOffset.GetValue()) < NearestEdge))
	{
		Spot.Type = ECoverPeekType::Slit;
		Spot.Side = SlitOffset.GetValue() >= 0.0f ? 1.0f : -1.0f;
	}
	else if (bAtEdge)
	{
		Spot.Type = ECoverPeekType::Edge;

		const bool bChooses = PushedSide != 0.0f && FMath::Max(RightEdge, LeftEdge) <= EdgeReach;

		Spot.Side = (bChooses ? PushedSide > 0.0f : RightEdge <= LeftEdge) ? 1.0f : -1.0f;
	}
	else if (Height == ECoverHeight::Low)
	{
		Spot.Type = ECoverPeekType::Over;
	}

	return Spot;
}

ECoverPeekPhase CoverRules::PeekPhase(float Elapsed, const TOptional<float>& ReleasedAt, float TapSeconds,
	float QuickSeconds)
{
	if (!ReleasedAt.IsSet())
	{
		return Elapsed < TapSeconds ? ECoverPeekPhase::Pressed : ECoverPeekPhase::Held;
	}

	if (ReleasedAt.GetValue() < TapSeconds && Elapsed < QuickSeconds)
	{
		return ECoverPeekPhase::Quick;
	}

	return ECoverPeekPhase::Done;
}

float CoverRules::CameraSide(float RightEdge, float LeftEdge, float Distance, float CurrentSide, float Hysteresis)
{
	// On the left shoulder it is the right edge that is near, and the other way
	// around: the edge already avoided counts as nearer than it is.
	const float Right = RightEdge - (CurrentSide < 0.0f ? Hysteresis : 0.0f);

	const float Left = LeftEdge - (CurrentSide > 0.0f ? Hysteresis : 0.0f);

	if (FMath::Min(Right, Left) > Distance)
	{
		return 0.0f;
	}

	return Right <= Left ? -1.0f : 1.0f;
}

float CoverRules::HiddenShift(float RightEdge, float LeftEdge, float Inset)
{
	const float Lowest = Inset - LeftEdge;

	const float Highest = RightEdge - Inset;

	return Lowest > Highest ? (RightEdge - LeftEdge) * 0.5f : FMath::Clamp(0.0f, Lowest, Highest);
}

bool CoverRules::IsAcrossCover(const FVector& Viewer, const FVector& SurfacePoint, const FVector& Normal)
{
	const FVector Offset(Viewer.X - SurfacePoint.X, Viewer.Y - SurfacePoint.Y, 0.0);

	return FVector::DotProduct(Offset, FVector(Normal.X, Normal.Y, 0.0)) < 0.0;
}

float CoverRules::PeekExposure(ECoverPeekType Type, float HeldSeconds, float MinExposure, float GrowSeconds)
{
	if (Type != ECoverPeekType::Edge && Type != ECoverPeekType::Over)
	{
		return 1.0f;
	}

	const float Least = FMath::Clamp(MinExposure, 0.0f, 1.0f);

	if (HeldSeconds <= 0.0f)
	{
		return Least;
	}

	return GrowSeconds > 0.0f ? FMath::Lerp(Least, 1.0f, FMath::Min(HeldSeconds / GrowSeconds, 1.0f)) : 1.0f;
}

const TCHAR* CoverRules::PeekTypeName(ECoverPeekType Type)
{
	switch (Type)
	{
	case ECoverPeekType::Edge:
		return TEXT("edge");

	case ECoverPeekType::Over:
		return TEXT("over the top");

	case ECoverPeekType::Slit:
		return TEXT("slit");

	default:
		return TEXT("none");
	}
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

	case ECoverExitReason::Called:
		return TEXT("called");

	default:
		return TEXT("forced");
	}
}
