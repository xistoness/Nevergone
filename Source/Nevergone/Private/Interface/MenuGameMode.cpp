// Copyright Xyzto Works

#include "Interface/MenuGameMode.h"

#include "Characters/PlayerControllers/MenuController.h"

AMenuGameMode::AMenuGameMode()
{
	PlayerControllerClass = AMenuController::StaticClass();
	DefaultPawnClass = nullptr;
	HUDClass = nullptr;
}
