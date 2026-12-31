// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Building/BuildingTypes.h"

class UBuildingConfig;

// What a building is asked for.
struct FBuildingOrder
{
	FName Version;

	int32 Seed = 1;

	// How infested the place is.
	int32 Zombies = 4;

	// How many containers share what the place holds. The last ones are the
	// locked ones, and go to what a padlock hangs on.
	int32 Crates = 6;

	// That many zombies, or as many as fit, whatever the version takes.
	bool bExact = false;
};

// To see one of them at will. What is not set is drawn.
struct FBuildingSurpriseOrder
{
	TOptional<EBuildingReturn> Return;
	TOptional<bool> Lying;
};

// ---------------------------------------------------------------------------
// BuildingPlanner
//
// Draws the plan of a building from a seed: no world, no clock, and the same
// seed gives the same plan. A plan that breaks a rule is not delivered: the
// next seed is tried, and after UBuildingConfig::Tries the version's own.
// ---------------------------------------------------------------------------
namespace BuildingPlanner
{
	// Always a plan somebody can go through, unless the version is broken: then
	// one that is not valid, and an Error.
	NEVERGONE_API FBuildingPlan Plan(const UBuildingConfig& Config, const FBuildingOrder& Order);

	// The version's own, or one that is not valid.
	NEVERGONE_API FBuildingPlan Reserve(const UBuildingConfig& Config, const FBuildingOrder& Order);

	// A single try with exactly that seed. OutWhy says what was wrong with it.
	NEVERGONE_API bool TryPlan(const UBuildingConfig& Config, const FBuildingOrder& Order, int32 Seed, FBuildingPlan& OutPlan, FString& OutWhy);

	// What only some visits have: what changes on the way back, and a zombie on the
	// floor like the dead. Drawn from the plan's own seed, and once for each plan.
	NEVERGONE_API void Surprise(const UBuildingConfig& Config, FBuildingPlan& Plan, const FBuildingSurpriseOrder& Order = FBuildingSurpriseOrder());

	// What breaks a rule in that plan, or nothing. Asked of every plan before it
	// is delivered.
	NEVERGONE_API TArray<FString> Check(const UBuildingConfig& Config, const FBuildingPlan& Plan);

	// The seed of a try, the first of which is the seed itself.
	NEVERGONE_API int32 GetTrySeed(int32 Seed, int32 Try);
}
