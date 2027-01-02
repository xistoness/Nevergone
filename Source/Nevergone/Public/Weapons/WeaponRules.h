// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"

struct FWeaponSpec;
struct FWeaponTactics;

// ---------------------------------------------------------------------------
// FWeaponCadence
//
// The time between two shots. What a frame leaves over after a shot was due
// counts for the next one, so the rate is the weapon's at any frame rate.
// Letting go of the trigger forgets it: nothing is saved up for a burst.
// ---------------------------------------------------------------------------
struct NEVERGONE_API FWeaponCadence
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
// WeaponRules
//
// A weapon's decisions with no world behind them, by day and by night.
// ---------------------------------------------------------------------------
namespace WeaponRules
{
	// What one pellet takes at that distance. Whatever else a body makes of it
	// is its own business.
	NEVERGONE_API float Damage(const FWeaponSpec& Weapon, float Distance, bool bHead);

	// What is left in the depot and goes to the magazine on a reload.
	NEVERGONE_API int32 RoundsToLoad(const FWeaponSpec& Weapon, int32 Loaded, int32 Depot);

	// Whether an empty weapon loads itself: something to load, and an ally does
	// not take what is kept for the player.
	NEVERGONE_API bool ShouldLoadItself(const FWeaponSpec& Weapon, int32 Loaded, int32 Depot, int32 Kept);

	// Boxes of ammunition for that many rounds: one for what is left of one, too.
	NEVERGONE_API int32 CountBoxes(int32 Rounds, int32 PerBox);

	// How far back a pump is, 0 to 1, for a share of the time between shots.
	// All the way back at PumpBack.
	inline constexpr float PumpBack = 0.45f;

	NEVERGONE_API float PumpTravel(float Share);

	// How far back the pistol's slide is, 0 to 1, for a share of the time
	// between shots: all the way at SlideBack, and home well before the next.
	inline constexpr float SlideBack = 0.12f;

	NEVERGONE_API float SlideTravel(float Share);

	// How far a bolt has turned, 0 to 1: all of it whenever it is not home.
	NEVERGONE_API float BoltTurn(float Share);

	// How far out of the grip the magazine is, 0 to 1, for a share of the
	// reload. At 1 it is all out, and nobody sees it.
	NEVERGONE_API float MagazineTravel(float Share);

	// Whether somebody with a choice takes this weapon. Crowd counts the
	// zombies within FWeaponTactics::CrowdRange.
	NEVERGONE_API bool IsWorthIt(const FWeaponTactics& Tactics, bool bBrute, bool bLeaper, float Distance, int32 Crowd);

	// Whether a ray passes within Radius of the segment A-B, and how far along
	// the ray. Distance is only written on a hit.
	NEVERGONE_API bool RayHitsCapsule(const FVector& Origin, const FVector& Direction, float Length,
		const FVector& A, const FVector& B, float Radius, float& OutDistance);
}
