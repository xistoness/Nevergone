// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "MenuGameMode.generated.h"

// ---------------------------------------------------------------------------
// AMenuGameMode
//
// The level the game opens on: a controller with screens, and nothing else.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API AMenuGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:

	AMenuGameMode();
};
