// Copyright Xyzto Works

#include "Types/MenuNavigationRules.h"

namespace MenuNavigationRules
{
	int32 StepQuantity(int32 Current, int32 Delta, int32 Min, int32 Max)
	{
		if (Max < Min)
		{
			return Min;
		}

		// 64-bit sum so a large Delta cannot overflow before the clamp.
		const int64 Sum = (int64)Current + (int64)Delta;

		return (int32)FMath::Clamp<int64>(Sum, Min, Max);
	}

	int32 MoveHighlight(int32 Current, int32 Delta, int32 Count)
	{
		if (Count <= 0)
		{
			return INDEX_NONE;
		}

		if (Current < 0 || Current >= Count)
		{
			return 0;
		}

		return StepQuantity(Current, Delta, 0, Count - 1);
	}
}
