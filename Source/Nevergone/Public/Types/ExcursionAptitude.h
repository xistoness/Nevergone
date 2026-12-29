// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"

// ---------------------------------------------------------------------------
// FExcursionAptitude
//
// What the attributes of whoever goes out are worth on the excursion, already
// worked out (CycleRules::GetAptitude). As it comes, somebody average: the
// excursion opened by itself, and everybody the player does not drive.
// ---------------------------------------------------------------------------
struct FExcursionAptitude
{
	// Of the loudness of a step, for whoever hears it.
	float StepLoudness = 1.0f;

	// Of the time a zombie looks before it is sure.
	float SightConfirm = 1.0f;

	// Of the loudness of a door and its latch.
	float DoorLoudness = 1.0f;

	// Strikes a melee item takes before it breaks, on top of its own.
	int32 ExtraStrikes = 0;

	// On the campaign's scale, for what asks for a level of it.
	int32 Skill = 2;
};
