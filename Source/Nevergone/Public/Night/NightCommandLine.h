// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"

// ---------------------------------------------------------------------------
// FNightCommandLine
//
// What the scripts ask of a night run, read once from the command line:
//   -NightScenario=Fake|Bot|NoFire|Idle|Allies   who plays (empty: a person)
//   -NightSeed=N                                 seed of every roll
//   -NightReport=<file.json>                     write the result and quit
//   -NightShots=<folder>                         photograph the level and quit
//   -NightShotSet=<name>                         which list of photographs
// ---------------------------------------------------------------------------
struct NEVERGONE_API FNightCommandLine
{
	FString Scenario;

	int32 Seed = 0;

	FString ReportPath;

	FString ShotFolder;

	FString ShotSet;

	static FNightCommandLine Read();
};
