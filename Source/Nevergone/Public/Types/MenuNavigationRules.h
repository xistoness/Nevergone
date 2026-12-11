// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"

// ---------------------------------------------------------------------------
// MenuNavigationRules
//
// The pure part of gamepad navigation inside the exploration screens' small
// popups (the container's quantity prompt and the inventory's context menu),
// kept free of widgets so it can be tested. At the ends they stop, like the
// inventory and container grids.
// ---------------------------------------------------------------------------
namespace MenuNavigationRules
{
	// Moves Current by Delta, kept inside [Min, Max]. With Max below Min the
	// result is Min.
	NEVERGONE_API int32 StepQuantity(int32 Current, int32 Delta, int32 Min, int32 Max);

	// Moves a highlight by Delta over Count options, stopping at the first
	// and the last. A Current outside the list starts from the first option.
	// Without options the result is INDEX_NONE.
	NEVERGONE_API int32 MoveHighlight(int32 Current, int32 Delta, int32 Count);
}
