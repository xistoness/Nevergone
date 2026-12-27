// Copyright Xyzto Works

#include "Night/NightRules.h"

void FNightCadence::Advance(float DeltaTime, bool bHeld)
{
	Wait = Wait > 0.0f ? Wait - DeltaTime : 0.0f;

	if (!bHeld)
	{
		Wait = FMath::Max(0.0f, Wait);
	}
}

float NightRules::ShotDamage(const FNightWeaponSpec& Weapon, ENightZombieType Type, float Distance, bool bHead)
{
	if (Distance > Weapon.Range)
	{
		return 0.0f;
	}

	float Damage = Weapon.Damage;

	if (bHead)
	{
		Damage *= Weapon.HeadMultiplier;
	}

	if (Type == ENightZombieType::Brute)
	{
		Damage *= Weapon.BruteMultiplier;
	}

	return Damage * FMath::GetMappedRangeValueClamped(FVector2f(Weapon.FalloffStart, Weapon.Range), FVector2f(1.0f, 0.25f), Distance);
}

int32 NightRules::PickPerimeter(TConstArrayView<FNightBarrierOption> Options, int32 MaxAttackers)
{
	int32 Best = INDEX_NONE;
	int32 BestFull = INDEX_NONE;

	for (int32 Index = 0; Index < Options.Num(); ++Index)
	{
		const bool bFull = Options[Index].bStanding && Options[Index].Attackers >= MaxAttackers;

		int32& Slot = bFull ? BestFull : Best;

		if (Slot == INDEX_NONE || Options[Index].Distance < Options[Slot].Distance)
		{
			Slot = Index;
		}
	}

	return Best != INDEX_NONE ? Best : BestFull;
}

int32 NightRules::PickPost(TConstArrayView<FNightBarrierOption> Options, ENightZombieType Type, int32 MaxAttackers)
{
	int32 Best = INDEX_NONE;

	// Lower is better: a manned post first for a leaper, then room, then
	// distance. A brute never minds the crowd.
	auto Rank = [&](const FNightBarrierOption& Option)
	{
		float Value = Option.Distance;

		if (Type != ENightZombieType::Brute && Option.Attackers >= MaxAttackers)
		{
			Value += 1.0e5f;
		}

		if (Type == ENightZombieType::Leaper && !Option.bManned)
		{
			Value += 1.0e6f;
		}

		return Value;
	};

	for (int32 Index = 0; Index < Options.Num(); ++Index)
	{
		if (Options[Index].bStanding && (Best == INDEX_NONE || Rank(Options[Index]) < Rank(Options[Best])))
		{
			Best = Index;
		}
	}

	return Best;
}

bool NightRules::IsExposed(ENightZone Zone, bool bAtPost, bool bPostStanding, bool bAnyPostStanding)
{
	if (Zone != ENightZone::Interior)
	{
		return true;
	}

	return bAtPost ? !bPostStanding : !bAnyPostStanding;
}

ENightGrabEnd NightRules::UnansweredGrab(bool bAlreadyBitten, float Roll, float DeathChance)
{
	return bAlreadyBitten || Roll < DeathChance ? ENightGrabEnd::Killed : ENightGrabEnd::Bitten;
}

float NightRules::DawnAlpha(float KilledShare)
{
	return FMath::SmoothStep(0.45f, 0.97f, KilledShare);
}

int32 NightRules::RoundsToLoad(const FNightWeaponSpec& Weapon, int32 Loaded, int32 Depot)
{
	const int32 Missing = FMath::Max(0, Weapon.Magazine - Loaded);

	return Weapon.bInfiniteAmmo ? Missing : FMath::Clamp(Depot, 0, Missing);
}

float NightRules::PumpTravel(float Share)
{
	// The recoil first, then back, then home before the next shot.
	return FMath::SmoothStep(0.2f, PumpBack, Share) * (1.0f - FMath::SmoothStep(PumpBack, 0.8f, Share));
}

float NightRules::SlideTravel(float Share)
{
	return FMath::Clamp(Share / SlideBack, 0.0f, 1.0f) * (1.0f - FMath::SmoothStep(0.2f, 0.6f, Share));
}

float NightRules::MagazineTravel(float Share)
{
	return FMath::SmoothStep(0.12f, 0.36f, Share) * (1.0f - FMath::SmoothStep(0.58f, 0.82f, Share));
}

float NightRules::TurretShotHeat(float HeatPerShot, float CoolPerSecond, float Interval, float Climb)
{
	const float Lost = FMath::Min(HeatPerShot, CoolPerSecond * Interval);

	return Lost + (HeatPerShot - Lost) * Climb;
}

int32 NightRules::ShellBoxes(int32 Shells)
{
	return FMath::DivideAndRoundUp(FMath::Max(0, Shells), 5);
}

TArray<ENightZombieType> NightRules::BuildWave(const FNightWave& Wave, FRandomStream& Random)
{
	TArray<ENightZombieType> Out;

	Out.Init(ENightZombieType::Common, Wave.Common);

	auto Spread = [&](ENightZombieType Type, int32 Count)
	{
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const int32 First = FMath::Min(2, Out.Num());

			Out.Insert(Type, Random.RandRange(First, Out.Num()));
		}
	};

	Spread(ENightZombieType::Leaper, Wave.Leaper);
	Spread(ENightZombieType::Brute, Wave.Brute);

	return Out;
}

bool NightRules::RayHitsCapsule(const FVector& Origin, const FVector& Direction, float Length,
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
