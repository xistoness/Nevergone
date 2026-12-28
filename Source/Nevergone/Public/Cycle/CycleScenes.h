// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Night/NightScenes.h"

class UCycleSubsystem;

// ---------------------------------------------------------------------------
// CycleScenes
//
// The campaign's screens and the shelter by day, photographed to be judged by
// eye: Scripts/cycle-shot.sh Morning|Dusk|Dawn
// ---------------------------------------------------------------------------
namespace CycleScenes
{
	// Brings the campaign to the part of the day a scene shows, with something
	// of everything to tell. False when Scene is none of them.
	bool Arrange(UCycleSubsystem& Cycle, const FString& Scene);

	TArray<FNightFrame> Build(UWorld& World, const FString& Scene);
}
