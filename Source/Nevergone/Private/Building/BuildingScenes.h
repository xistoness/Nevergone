// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Night/NightScenes.h"

// ---------------------------------------------------------------------------
// BuildingScenes
//
// Photographs of the generated building that is open, to be judged by eye:
// Scripts/building-shot.sh <version> [seed]. Whole from above without its
// roof, from the street, every room, and what the player sees in its passages:
// walking, past a zombie, in cover and aiming.
// ---------------------------------------------------------------------------
namespace BuildingScenes
{
	// Part: All, Rooms, Passages, Marks or Top.
	TArray<FNightFrame> Build(UWorld& World, const FString& Part);
}
