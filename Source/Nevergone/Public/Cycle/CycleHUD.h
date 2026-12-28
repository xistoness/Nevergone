// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Night/NightHUD.h"
#include "CycleHUD.generated.h"

// ---------------------------------------------------------------------------
// ACycleHUD
//
// Walking the shelter by day: which day it is and what is in reach.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API ACycleHUD : public ANightHUD
{
	GENERATED_BODY()

protected:

	virtual void Paint(FInterfacePen& Pen) override;
};
