// Copyright Xyzto Works

#include "GameMode/ExcursionGameMode.h"

#include "Audio/AudioSubsystem.h"
#include "Widgets/ExplorationHUD.h"

#include "Engine/GameInstance.h"

AExcursionGameMode::AExcursionGameMode()
{
	HUDClass = AExplorationHUD::StaticClass();
}

void AExcursionGameMode::BeginPlay()
{
	Super::BeginPlay();

	GetGameInstance()->GetSubsystem<UAudioSubsystem>()->PlayMusic(Music, EMusicState::Exploration);
}
