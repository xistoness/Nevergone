#pragma once

#include "CoreMinimal.h"

namespace SaveKeys
{
	// Container actors (chests, barrels) — items + bHasBeenLooted flag.
	static const FName Container(TEXT("Container"));

	// Door actors — bIsUnlocked flag (Open is transient and never persisted).
	static const FName Door(TEXT("Door"));
}
