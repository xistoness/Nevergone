// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Cycle/CycleTypes.h"
#include "Night/NightTypes.h"

class ANightGameMode;
class UCycleConfig;
class UNightConfig;
struct FCycleNumbers;

// ---------------------------------------------------------------------------
// CycleNightLink
//
// The one place that knows both the campaign and the night: turns the state
// into what a night begins with, and a night that is over into its result.
// ---------------------------------------------------------------------------
namespace CycleNightLink
{
	NEVERGONE_API FNightSetup MakeSetup(const FCycleState& State, const UCycleConfig& Config, const UNightConfig& Night);

	// What the depot has for every weapon of the night, by its kind.
	NEVERGONE_API TMap<FName, int32> GetAmmo(const FCycleState& State, const UNightConfig& Night);

	// Attributes, hunger and infection as the night's own numbers. Somebody
	// with a 4 is as good as the night's own specialist.
	NEVERGONE_API FNightPerson MakePerson(const FCycleSurvivor& Survivor, const FCycleNumbers& Numbers, const UNightConfig& Night);

	NEVERGONE_API FCycleNightResult ReadResult(const ANightGameMode& Mode);

	// Traps and charges on show as the campaign has them.
	NEVERGONE_API void ShowDefences(const ANightGameMode& Mode, const FCycleState& State);
}
