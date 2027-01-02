// Copyright Xyzto Works

#include "Weapons/WeaponRules.h"

#include "Weapons/WeaponDefinition.h"

void FWeaponCadence::Advance(float DeltaTime, bool bHeld)
{
	Wait = Wait > 0.0f ? Wait - DeltaTime : 0.0f;

	if (!bHeld)
	{
		Wait = FMath::Max(0.0f, Wait);
	}
}

float WeaponRules::Damage(const FWeaponSpec& Weapon, float Distance, bool bHead)
{
	if (Distance > Weapon.Range)
	{
		return 0.0f;
	}

	return Weapon.Damage * (bHead ? Weapon.HeadMultiplier : 1.0f)
		* FMath::GetMappedRangeValueClamped(FVector2f(Weapon.FalloffStart, Weapon.Range), FVector2f(1.0f, 0.25f), Distance);
}

int32 WeaponRules::RoundsToLoad(const FWeaponSpec& Weapon, int32 Loaded, int32 Depot)
{
	const int32 Missing = FMath::Max(0, Weapon.Magazine - Loaded);

	return Weapon.bInfiniteAmmo ? Missing : FMath::Clamp(Depot, 0, Missing);
}

bool WeaponRules::ShouldLoadItself(const FWeaponSpec& Weapon, int32 Loaded, int32 Depot, int32 Kept)
{
	return Loaded <= 0 && (Weapon.bInfiniteAmmo || Depot > Kept) && RoundsToLoad(Weapon, Loaded, Depot) > 0;
}

int32 WeaponRules::CountBoxes(int32 Rounds, int32 PerBox)
{
	return FMath::DivideAndRoundUp(FMath::Max(0, Rounds), FMath::Max(1, PerBox));
}

float WeaponRules::PumpTravel(float Share)
{
	// The recoil first, then back, then home before the next shot.
	return FMath::SmoothStep(0.2f, PumpBack, Share) * (1.0f - FMath::SmoothStep(PumpBack, 0.8f, Share));
}

float WeaponRules::SlideTravel(float Share)
{
	return FMath::Clamp(Share / SlideBack, 0.0f, 1.0f) * (1.0f - FMath::SmoothStep(0.2f, 0.6f, Share));
}

float WeaponRules::BoltTurn(float Share)
{
	return FMath::SmoothStep(0.1f, 0.2f, Share) * (1.0f - FMath::SmoothStep(0.8f, 0.9f, Share));
}

float WeaponRules::MagazineTravel(float Share)
{
	return FMath::SmoothStep(0.12f, 0.36f, Share) * (1.0f - FMath::SmoothStep(0.58f, 0.82f, Share));
}

bool WeaponRules::IsWorthIt(const FWeaponTactics& Tactics, bool bBrute, bool bLeaper, float Distance, int32 Crowd)
{
	return (bBrute && Distance >= Tactics.BruteFrom && Distance < Tactics.BruteTo)
		|| (bLeaper && Distance >= Tactics.LeaperFrom && Distance < Tactics.LeaperTo)
		|| (Tactics.Crowd > 0 && Crowd >= Tactics.Crowd && Distance < Tactics.CrowdRange);
}

bool WeaponRules::RayHitsCapsule(const FVector& Origin, const FVector& Direction, float Length,
	const FVector& A, const FVector& B, float Radius, float& OutDistance)
{
	FVector OnRay;
	FVector OnAxis;

	FMath::SegmentDistToSegmentSafe(Origin, Origin + Direction * Length, A, B, OnRay, OnAxis);

	if (FVector::DistSquared(OnRay, OnAxis) > FMath::Square(Radius))
	{
		return false;
	}

	OutDistance = FVector::Dist(Origin, OnRay);

	return true;
}
