// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Night/NightTypes.h"

class UNightConfig;

// What a zombie sees of one barrier when it chooses.
struct FNightBarrierOption
{
	float Distance = 0.0f;

	bool bStanding = true;

	int32 Attackers = 0;

	// Somebody is at the post behind it.
	bool bManned = false;
};

// ---------------------------------------------------------------------------
// FNightCadence
//
// The time between two shots. What a frame leaves over after a shot was due
// counts for the next one, so the rate is the weapon's at any frame rate.
// Letting go of the trigger forgets it: nothing is saved up for a burst.
// ---------------------------------------------------------------------------
struct NEVERGONE_API FNightCadence
{
	void Advance(float DeltaTime, bool bHeld);

	bool IsReady() const { return Wait <= 0.0f; }

	void Fired(float Interval) { Wait += Interval; }

	// Not before this long from now, whatever it was waiting for.
	void Hold(float Seconds) { Wait = FMath::Max(Wait, Seconds); }

private:

	// Below zero, and only for the frame it happened in: how late that is.
	float Wait = 0.0f;
};

// ---------------------------------------------------------------------------
// FNightProgress
//
// Whether a body gets anywhere. Walking is not enough: what counts is the way
// left to its target getting shorter than it ever was since the last time it
// did, so going back and forth between two targets is not getting anywhere.
// ---------------------------------------------------------------------------
struct NEVERGONE_API FNightProgress
{
	// Left is the way still to go to Target; Step, how much shorter it has to
	// get to count. A target left alone for Memory seconds is a new one.
	void Walk(uint32 Target, float Left, float Step, float Memory, float DeltaTime);

	// No way to be had: only time goes by.
	void Wait(float DeltaTime);

	// The target went this much farther, or nearer: not the body's doing. Nothing
	// when it is not the one of the last Walk.
	void Shift(uint32 Target, float By);

	void Restart();

	float Idle = 0.0f;

private:

	struct FKnown
	{
		// The least that was ever left to it.
		float Least = 0.0f;

		float Seen = 0.0f;
	};

	TMap<uint32, FKnown> Known;

	uint32 Last = 0;

	float Clock = 0.0f;
};

// A spot of a post an ally could fight from.
struct FNightSpot
{
	// Something to shoot at can be seen from it.
	bool bClearLine = false;

	// Somebody else's shots pass through it, or its own through somebody.
	bool bInTheWay = false;

	// To the nearest zombie that could take hold of somebody there.
	float Threat = 10000.0f;

	// To the nearest other person.
	float Company = 10000.0f;

	float Walk = 0.0f;
};

// ---------------------------------------------------------------------------
// NightRules
//
// The night's decisions with no world behind them, so they can be tested.
// ---------------------------------------------------------------------------
namespace NightRules
{
	// What one pellet takes from a zombie.
	NEVERGONE_API float ShotDamage(const FNightWeaponSpec& Weapon, ENightZombieType Type, float Distance, bool bHead);

	// The stretch of perimeter a zombie outside goes for: the nearest one,
	// standing (to break) or down (to walk through). A standing one with no
	// room left only counts when nothing else does. INDEX_NONE with no options.
	NEVERGONE_API int32 PickPerimeter(TConstArrayView<FNightBarrierOption> Options, int32 MaxAttackers);

	// The post a zombie inside the yard goes for, among the barriers still
	// standing: the nearest one, or for a leaper the nearest manned one. A Brute
	// chooses by the way there (ANightGameMode::FindPostByWay). INDEX_NONE when
	// every post is down.
	NEVERGONE_API int32 PickPost(TConstArrayView<FNightBarrierOption> Options, ENightZombieType Type, int32 MaxAttackers);

	// The standing barrier with the fewest at it, the nearest of those alike: how
	// the ones that insist on the posts share them. INDEX_NONE with none standing.
	NEVERGONE_API int32 PickLeastPressed(TConstArrayView<FNightBarrierOption> Options);

	// Whether a zombie can walk from one zone to another. One stretch of the
	// perimeter down opens the whole yard, and one post the whole shelter.
	NEVERGONE_API bool IsOpen(ENightZone From, ENightZone To, bool bPerimeterBreached, bool bPostBreached);

	// What a charge does to somebody at that distance from its centre.
	NEVERGONE_API ENightBlast BlastAt(float Distance, bool bWallBetween, float KillRadius, float DownRadius);

	// Whether somebody whose time has come begins to turn now: never the last
	// one on their feet.
	NEVERGONE_API bool MayTurn(bool bTurning, float Killed, float AtShare, int32 OthersStanding);

	// Whether to go after another person than the one already chosen: only when
	// clearly nearer, so that two alike never pull back and forth.
	NEVERGONE_API bool ShouldChangePrey(float LengthNow, float LengthThere);

	// How a grab ends when its window closes with the attacker alive.
	NEVERGONE_API ENightGrabEnd UnansweredGrab(float Roll, float DeathChance);

	// The post somebody on patrol goes to, by how hard each is pressed. Stays
	// at Current until Least seconds are over and another is Margin times worse,
	// so that two alike never pull back and forth. INDEX_NONE with no posts.
	NEVERGONE_API int32 PickPatrol(TConstArrayView<float> Pressure, int32 Current, float Seconds, float Least, float Margin);

	// Whether feet at Point are under a blow from From towards Facing.
	NEVERGONE_API bool IsUnderBlow(const FVector& From, const FVector& Facing, const FVector& Point, float Reach, float HalfArc);

	// How light the sky is, 0 to 1, for a share of the horde dead. Night holds
	// for the first half and the sun is out for the last ones.
	NEVERGONE_API float DawnAlpha(float KilledShare);

	// What is left in the depot and goes to the magazine on a reload.
	NEVERGONE_API int32 RoundsToLoad(const FNightWeaponSpec& Weapon, int32 Loaded, int32 Depot);

	// How far back a pump is, 0 to 1, for a share of the time between shots.
	// All the way back at PumpBack.
	inline constexpr float PumpBack = 0.45f;

	NEVERGONE_API float PumpTravel(float Share);

	// How far back the pistol's slide is, 0 to 1, for a share of the time
	// between shots: all the way at SlideBack, and home well before the next.
	inline constexpr float SlideBack = 0.12f;

	NEVERGONE_API float SlideTravel(float Share);

	// How far out of the grip the magazine is, 0 to 1, for a share of the
	// reload. At 1 it is all out, and nobody sees it.
	NEVERGONE_API float MagazineTravel(float Share);

	// Heat a shot of the fixed gun adds. Interval is the time since the last
	// shot. What the gun loses meanwhile is always made up, and Climb scales
	// only the rest, so that half the climb means twice as long at any frame rate.
	NEVERGONE_API float TurretShotHeat(float HeatPerShot, float CoolPerSecond, float Interval, float Climb);

	// Whether an ally at the fixed gun is in one of its bursts, this long after
	// it began to fire. The rhythm is the gun's: it goes on from target to target.
	inline constexpr float BurstSeconds = 0.6f;

	inline constexpr float BurstEvery = 1.3f;

	NEVERGONE_API bool IsInBurst(float Seconds);

	// Whether an empty weapon loads itself: something to load, and an ally does
	// not take what is kept for the player.
	NEVERGONE_API bool ShouldLoadItself(const FNightWeaponSpec& Weapon, int32 Loaded, int32 Depot, int32 Kept);

	// Boxes of shells on the depot's bench: one for every five, or what is left of five.
	NEVERGONE_API int32 ShellBoxes(int32 Shells);

	// The one of that night: the last that is not of a later one, or null.
	NEVERGONE_API const FNightPrep* FindPrep(TConstArrayView<FNightPrep> Preps, int32 Night);

	// The waves of the Nth night in a city, from 1 on. Every night is longer
	// than the one before, with more kinds and more sides at once. Horde: the
	// share of the zombies that comes, for the checks that want a light night.
	NEVERGONE_API TArray<FNightWave> PlanNight(const FNightGrowth& Growth, int32 Night, float Horde = 1.0f);

	// How good a spot is; a clear line to the threat is worth 100.
	NEVERGONE_API float SpotScore(const FNightSpot& Spot);

	// Whether to leave a spot for another: never before Least seconds on it
	// and only for one better by Gain. In danger, for anything better.
	NEVERGONE_API bool ShouldChangeSpot(float Here, float There, float Seconds, float Least, float Gain, bool bDanger);

	// The order of types of one wave: the special ones spread through it,
	// never the first to arrive.
	NEVERGONE_API TArray<ENightZombieType> BuildWave(const FNightWave& Wave, FRandomStream& Random);

	// Whether a ray passes within Radius of the segment A-B, and how far along
	// the ray. Distance is only written on a hit.
	NEVERGONE_API bool RayHitsCapsule(const FVector& Origin, const FVector& Direction, float Length,
		const FVector& A, const FVector& B, float Radius, float& OutDistance);
}
