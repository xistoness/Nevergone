// Copyright Xyzto Works

#include "GameMode/ExcursionGameMode.h"

#include "Building/BuildingSubsystem.h"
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

	UAudioSubsystem* Audio = GetGameInstance()->GetSubsystem<UAudioSubsystem>();

	// A generated building has only what is heard in it.
	if (const UBuildingSubsystem* Building = UBuildingSubsystem::Get(this); Building && Building->IsBuilt())
	{
		Audio->StopMusic();
		return;
	}

	Audio->PlayMusic(Music, EMusicState::Exploration);
}
