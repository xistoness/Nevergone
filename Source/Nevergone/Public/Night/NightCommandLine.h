// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"

// ---------------------------------------------------------------------------
// FNightCommandLine
//
// What the scripts ask of a night run, read once from the command line:
//   -NightScenario=Fake|Bot|NoFire|Idle|Allies   who plays (empty: a person)
//   -NightSeed=N                                 seed of every roll
//   -NightNumber=N                               which night in the city (1)
//   -NightPrep=Good                              with what a well played campaign
//                                                has by then (UNightConfig::GoodPreps)
//   -NightWeapons=A,B,C                          what each person has besides the pistol,
//                                                by UWeaponDefinition::Id (None: nothing)
//   -NightHorde=F                                share of the zombies that comes (1)
//   -NightReport=<file.json>                     write the result and quit
//   -NightShots=<folder>                         photograph the level and quit
//   -NightShotSet=<name>                         which list of photographs
//   -NightShotSeconds=<n>                        look that long, and log what a frame costs
// ---------------------------------------------------------------------------
struct NEVERGONE_API FNightCommandLine
{
	FString Scenario;

	int32 Seed = 0;

	// Which night in the city, from 1 on.
	int32 Night = 1;

	bool bGoodPrep = false;

	TArray<FName> Weapons;

	float Horde = 1.0f;

	FString ReportPath;

	FString ShotFolder;

	FString ShotSet;

	float ShotSeconds = 0.0f;

	static FNightCommandLine Read();
};
