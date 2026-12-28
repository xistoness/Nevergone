// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "MenuGameMode.generated.h"

// ---------------------------------------------------------------------------
// AMenuGameMode
//
// The level the game opens on: a controller with screens, and nothing else.
// UMyGameInstance puts it there in place of the level's own, which makes the
// main menu the campaign does not use.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API AMenuGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:

	AMenuGameMode();
};
