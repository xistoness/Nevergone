// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"

class UInputAction;
class UInputMappingContext;

// ---------------------------------------------------------------------------
// CommonControls
//
// The actions every mode shares, and their keys: the excursion's own, in
// IMC_Default. A mode adds a context of its own above for what only it does,
// and never maps there a key one of these uses.
// ---------------------------------------------------------------------------
namespace CommonControls
{
	// The keys of walking, looking, running, crouching, jumping, using and
	// pausing.
	NEVERGONE_API UInputMappingContext* GetContext();

	// By the name of its asset: "IA_Jump".
	NEVERGONE_API UInputAction* Find(const TCHAR* Action);

	// Escape pauses too, wherever a keyboard is. The caller owns it.
	NEVERGONE_API UInputMappingContext* MakePauseContext(UObject& Outer);
}
