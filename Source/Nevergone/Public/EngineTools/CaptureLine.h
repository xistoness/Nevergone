// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Types/CaptureTypes.h"

namespace CaptureLine
{
	// What stands between two bodies, centre to centre: a closed door, the
	// solid leaf of an open one or fixed scenery. The one rule for reaching
	// a body, shared by the enemy's catch and the survivor's strike.
	NEVERGONE_API ECaptureLineBlock FindBlock(const AActor* From, const AActor* To, const AActor*& OutBlocker);
}
