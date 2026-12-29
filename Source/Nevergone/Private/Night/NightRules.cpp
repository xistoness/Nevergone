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

void FNightProgress::Walk(uint32 Target, float Left, float Step, float Memory, float DeltaTime)
{
	Wait(DeltaTime);

	FKnown* Its = Known.Find(Target);

	if (!Its || Clock - Its->Seen > Memory)
	{
		Its = &Known.Add(Target, { Left, Clock });
	}

	Its->Seen = Clock;
	Last = Target;

	if (Left < Its->Least - Step)
	{
		Its->Least = Left;

		Idle = 0.0f;
	}
}

void FNightProgress::Wait(float DeltaTime)
{
	Clock += DeltaTime;
	Idle += DeltaTime;
}

void FNightProgress::Shift(uint32 Target, float By)
{
	// To the one it was not after a moment ago, By is how far apart the two are.
	if (FKnown* Its = Target == Last ? Known.Find(Target) : nullptr)
	{
		Its->Least += By;
	}
}

void FNightProgress::Restart()
{
	Idle = 0.0f;

	Known.Reset();

	Last = 0;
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
	// distance.
	auto Rank = [&](const FNightBarrierOption& Option)
	{
		float Value = Option.Distance;

		if (Option.Attackers >= MaxAttackers)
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

int32 NightRules::PickLeastPressed(TConstArrayView<FNightBarrierOption> Options)
{
	int32 Best = INDEX_NONE;

	for (int32 Index = 0; Index < Options.Num(); ++Index)
	{
		const FNightBarrierOption& Option = Options[Index];

		if (Option.bStanding && (Best == INDEX_NONE || Option.Attackers < Options[Best].Attackers
			|| (Option.Attackers == Options[Best].Attackers && Option.Distance < Options[Best].Distance)))
		{
			Best = Index;
		}
	}

	return Best;
}

bool NightRules::IsOpen(ENightZone From, ENightZone To, bool bPerimeterBreached, bool bPostBreached)
{
	const auto Crosses = [From, To](ENightZone Side) { return (From == Side) != (To == Side); };

	return (bPerimeterBreached || !Crosses(ENightZone::Outside)) && (bPostBreached || !Crosses(ENightZone::Interior));
}

ENightBlast NightRules::BlastAt(float Distance, bool bWallBetween, float KillRadius, float DownRadius)
{
	return bWallBetween || Distance > DownRadius ? ENightBlast::None : Distance > KillRadius ? ENightBlast::Down : ENightBlast::Killed;
}

bool NightRules::MayTurn(bool bTurning, float Killed, float AtShare, int32 OthersStanding)
{
	return bTurning || (Killed >= AtShare && OthersStanding > 0);
}

bool NightRules::ShouldChangePrey(float LengthNow, float LengthThere)
{
	// The metre is for when both are at arm's length.
	return LengthThere < LengthNow * 0.7f - 100.0f;
}

ENightGrabEnd NightRules::UnansweredGrab(float Roll, float DeathChance)
{
	return Roll < DeathChance ? ENightGrabEnd::Killed : ENightGrabEnd::Bitten;
}

int32 NightRules::PickPatrol(TConstArrayView<float> Pressure, int32 Current, float Seconds, float Least, float Margin)
{
	int32 Best = INDEX_NONE;

	for (int32 Index = 0; Index < Pressure.Num(); ++Index)
	{
		if (Best == INDEX_NONE || Pressure[Index] > Pressure[Best])
		{
			Best = Index;
		}
	}

	if (!Pressure.IsValidIndex(Current))
	{
		return Best;
	}

	// The one unit keeps a first straggler from calling anybody away.
	return Seconds >= Least && Pressure[Best] > Pressure[Current] * Margin + 1.0f ? Best : Current;
}

bool NightRules::IsUnderBlow(const FVector& From, const FVector& Facing, const FVector& Point, float Reach, float HalfArc)
{
	const FVector To = (Point - From) * FVector(1.0f, 1.0f, 0.0f);

	// On top of it there is no being beside it.
	return To.Size() <= Reach && FMath::Abs(Point.Z - From.Z) < 120.0f
		&& (To.Size() < 45.0f || (To.GetSafeNormal() | Facing.GetSafeNormal2D()) >= FMath::Cos(FMath::DegreesToRadians(HalfArc)));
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

bool NightRules::IsInBurst(float Seconds)
{
	return Seconds >= 0.0f && FMath::Fmod(Seconds, BurstEvery) < BurstSeconds;
}

bool NightRules::ShouldLoadItself(const FNightWeaponSpec& Weapon, int32 Loaded, int32 Depot, int32 Kept)
{
	return Loaded <= 0 && (Weapon.bInfiniteAmmo || Depot > Kept) && RoundsToLoad(Weapon, Loaded, Depot) > 0;
}

int32 NightRules::ShellBoxes(int32 Shells)
{
	return FMath::DivideAndRoundUp(FMath::Max(0, Shells), 5);
}

float NightRules::SpotScore(const FNightSpot& Spot)
{
	// Being out of reach stops mattering a few steps away; so does company.
	const float Safe = FMath::Clamp(Spot.Threat / 450.0f, 0.0f, 1.0f);
	const float Room = FMath::Clamp(Spot.Company / 130.0f, 0.0f, 1.0f);

	return (Spot.bClearLine ? 100.0f : 0.0f) - (Spot.bInTheWay ? 70.0f : 0.0f) + 90.0f * Safe + 40.0f * Room - Spot.Walk * 0.05f;
}

bool NightRules::ShouldChangeSpot(float Here, float There, float Seconds, float Least, float Gain, bool bDanger)
{
	return bDanger ? There > Here + 5.0f : Seconds >= Least && There > Here + Gain;
}

namespace
{
	// What a list says of a night: the last one, past its end.
	float OfNight(const TArray<float>& List, int32 Night, float Otherwise)
	{
		return List.IsEmpty() ? Otherwise : List[FMath::Clamp(Night - 1, 0, List.Num() - 1)];
	}
}

const FNightPrep* NightRules::FindPrep(TConstArrayView<FNightPrep> Preps, int32 Night)
{
	const FNightPrep* Best = nullptr;

	for (const FNightPrep& Each : Preps)
	{
		if (Each.Night <= Night && (!Best || Each.Night > Best->Night))
		{
			Best = &Each;
		}
	}

	return Best;
}

TArray<FNightWave> NightRules::PlanNight(const FNightGrowth& Growth, int32 Night, float Horde)
{
	const float Past = FMath::Max(0, Night - 1);

	const int32 Count = FMath::Clamp(FMath::RoundToInt(Growth.Waves + Growth.WavesANight * Past), 2, FMath::Max(2, Growth.MostWaves));
	const int32 Listed = Growth.Zombies.Num();
	const int32 Whole = (Listed > 0 ? Growth.Zombies[FMath::Clamp(Night - 1, 0, Listed - 1)] : 0) + FMath::Max(0, Night - Listed) * Growth.ZombiesANight;
	const int32 Total = FMath::Max(Count, FMath::RoundToInt(Whole * Horde));

	const int32 Brutes = FMath::RoundToInt(Total * FMath::Min(Growth.MostShare, Growth.BruteShare + Growth.BruteShareANight * Past));
	const int32 Leapers = FMath::RoundToInt(Total * FMath::Min(Growth.MostShare, OfNight(Growth.LeaperShares, Night, 0.0f)));

	const int32 Sides = FMath::Clamp(FMath::FloorToInt(Growth.Sides + Growth.SidesANight * Past), 1, 4);

	const float Tighter = FMath::Pow(Growth.IntervalANight, static_cast<float>(FMath::Max(0, Night - Growth.Intervals.Num())));

	const float First = OfNight(Growth.Intervals, Night, 3.0f) * Tighter;
	const float Worst = OfNight(Growth.WorstIntervals, Night, First) * Tighter;

	TArray<FNightWave> Waves;

	Waves.SetNum(Count);

	// It grows until the one before the last, and thins out there.
	const int32 Peak = Count - 2;

	// Shares Amount among the waves by weight, none lost to rounding.
	auto Share = [&](int32 Amount, TFunctionRef<float(int32)> Weight, int32 FNightWave::* Field)
	{
		float Whole = 0.0f;

		for (int32 Index = 0; Index <= Peak; ++Index)
		{
			Whole += Weight(Index);
		}

		float Sum = 0.0f;

		int32 Given = 0;

		for (int32 Index = 0; Index <= Peak; ++Index)
		{
			Sum += Weight(Index);

			const int32 UpTo = FMath::RoundToInt(Amount * Sum / Whole);

			Waves[Index].*Field = UpTo - Given;

			Given = UpTo;
		}
	};

	const int32 Last = FMath::Max(1, FMath::RoundToInt(Total * Growth.LastShare));

	// The special ones are held back for the later waves.
	Share(Total - Last - Brutes - Leapers, [&](int32 Index) { return 1.0f + float(Index) / FMath::Max(1, Peak); }, &FNightWave::Common);
	Share(Brutes, [&](int32 Index) { return FMath::Square(float(Index)) + (Peak == 0 ? 1.0f : 0.0f); }, &FNightWave::Brute);
	Share(Leapers, [&](int32 Index) { return float(Index) + (Peak == 0 ? 1.0f : 0.0f); }, &FNightWave::Leaper);

	for (int32 Index = 0; Index <= Peak; ++Index)
	{
		const float Alpha = Peak > 0 ? float(Index) / Peak : 1.0f;

		Waves[Index].SpawnInterval = FMath::Lerp(First, Worst, Alpha);
		Waves[Index].LullSeconds = FMath::Lerp(Growth.Lull, Growth.WorstLull, Alpha);
		Waves[Index].Sides = FMath::RoundToInt(FMath::Lerp(1.0f, float(Sides), Alpha));

		if (Night >= Growth.LeaperPairsFrom)
		{
			Waves[Index].LeaperPairs = FMath::Min(Waves[Index].Leaper / 2, FMath::CeilToInt(Waves[Index].Leaper * Growth.LeaperPairShare * 0.5f));
		}
	}

	Waves[Count - 1].Common = Last;
	Waves[Count - 1].Brute = 0;
	Waves[Count - 1].Leaper = 0;
	Waves[Count - 1].SpawnInterval = Growth.LastInterval;
	Waves[Count - 1].LullSeconds = 0.0f;
	Waves[Count - 1].Sides = Sides;

	return Waves;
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

	Spread(ENightZombieType::Leaper, Wave.Leaper - Wave.LeaperPairs * 2);
	Spread(ENightZombieType::Brute, Wave.Brute);

	// Last, so that nothing comes between the two.
	for (int32 Pair = 0; Pair < Wave.LeaperPairs; ++Pair)
	{
		const ENightZombieType Two[] = { ENightZombieType::Leaper, ENightZombieType::Leaper };

		Out.Insert(Two, UE_ARRAY_COUNT(Two), Random.RandRange(Out.Num() / 4, Out.Num() * 3 / 4));
	}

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
