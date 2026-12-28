// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"

class APlayerController;
class ULookSettings;

// What the player chose for looking around.
struct FLookPreferences
{
	float Mouse = 1.0f;

	float Gamepad = 1.0f;

	// Share of the sensitivity left while aiming.
	float Aim = 1.0f;
};

namespace LookRules
{
	// How fast to turn, from 0 to 1, for how far the stick is pushed.
	NEVERGONE_API float StickSpeed(float Travel, float DeadZone, float Curve);

	// Gains speed little by little, loses it at once.
	NEVERGONE_API float Accelerate(float Now, float Wanted, float DeltaTime, float Seconds);

	// Share of the movement still held that goes out this frame.
	NEVERGONE_API float SmoothingShare(float DeltaTime, float Seconds);
}

// ---------------------------------------------------------------------------
// FLookInput
//
// From the mouse and the stick to degrees, for the controllers of every mode.
// Read() when the look action fires, Take() once a frame after the input.
//
// The devices are read apart, straight from their keys: the action gives both
// as one value, and only the stick is a speed.
// ---------------------------------------------------------------------------
struct NEVERGONE_API FLookInput
{
	void Read(const APlayerController& Player);

	void Add(const FVector2D& MouseCounts, const FVector2D& StickPosition);

	// Yaw to the right and pitch up, in degrees.
	FVector2D Take(float DeltaTime, bool bAiming);

	FVector2D Take(float DeltaTime, bool bAiming, const ULookSettings& Settings, const FLookPreferences& Preferences);

	// Nothing read before counts any more.
	void Clear();

private:

	// Movement of the mouse not turned into view yet, in counts.
	FVector2D Mouse = FVector2D::ZeroVector;

	FVector2D Stick = FVector2D::ZeroVector;

	float StickNow = 0.0f;
};

// ---------------------------------------------------------------------------
// FLookRecoil
//
// The view kicked up by a shot: up over a few frames, then back by itself. What
// the player does against the kick counts as the way back, so the return never
// goes past where he aimed.
// ---------------------------------------------------------------------------
struct NEVERGONE_API FLookRecoil
{
	// Yaw and pitch, in degrees.
	void Kick(const FVector2D& Degrees);

	// The player turned the view.
	void Correct(const FVector2D& Turn);

	// How much to turn the view this frame.
	FVector2D Take(float DeltaTime, float RiseSeconds, float ReturnSeconds);

	// Part of the last rise the view had no room for: there is nothing to return.
	void Forgive(const FVector2D& Turn);

	void Clear();

private:

	// Still to rise.
	FVector2D Rising = FVector2D::ZeroVector;

	// Still to return, the part to rise included.
	FVector2D Owed = FVector2D::ZeroVector;

	// Time left of the rise.
	float RiseLeft = 0.0f;
};
