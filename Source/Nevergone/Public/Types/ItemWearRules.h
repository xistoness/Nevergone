// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"

// ---------------------------------------------------------------------------
// ItemWearRules
//
// How worn units travel with their stack. A stack keeps one number per worn
// unit (how many strikes it has taken), highest first; units not listed are
// new. Whatever leaves a stack takes its most worn units with it, so moving,
// storing or dropping an item never makes it new again. Pure: no world and
// no inventory.
// ---------------------------------------------------------------------------
namespace ItemWearRules
{
	// Takes Count units out of a stack: returns the wear of the ones that had
	// any, removed from StackWear.
	NEVERGONE_API TArray<int32> Take(TArray<int32>& StackWear, int32 Count);

	// Puts units into a stack. Zeroes (new units) are not kept.
	NEVERGONE_API void Give(TArray<int32>& StackWear, const TArray<int32>& Units);

	// One more strike on the most worn unit of a stack. True when that breaks
	// it: its wear is gone from the list, and the caller removes the unit.
	NEVERGONE_API bool Strike(TArray<int32>& StackWear, int32 StrikesToBreak, int32& OutStrikesLeft);

	// How close to breaking the most worn unit is, 0 (new) to 1.
	NEVERGONE_API float GetWornFraction(const TArray<int32>& StackWear, int32 StrikesToBreak);
}
