// Copyright Xyzto Works

#include "Characters/PlayerControllers/MenuController.h"

#include "Audio/AudioSubsystem.h"
#include "Cycle/CycleMenu.h"
#include "Interface/MenuHostComponent.h"
#include "World/CycleAssetSettings.h"

AMenuController::AMenuController()
{
	Host = CreateDefaultSubobject<UMenuHostComponent>(TEXT("Host"));
}

bool AMenuController::InputKey(const FInputKeyEventArgs& Params)
{
	Host->NoteDevice(Params);

	return Host->HandleKey(Params) || Super::InputKey(Params);
}

void AMenuController::BeginPlay()
{
	Super::BeginPlay();

	if (!MenuMusic)
	{
		MenuMusic = GetDefault<UCycleAssetSettings>()->MenuMusic.LoadSynchronous();
	}

	// Start menu music — each Blueprint child configures its own MenuMusic asset
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UAudioSubsystem* Audio = GI->GetSubsystem<UAudioSubsystem>())
		{
			Audio->PlayMusic(MenuMusic, EMusicState::MainMenu);
			UE_LOG(LogTemp, Log, TEXT("[MenuController] Music started: %s"), *GetNameSafe(MenuMusic));
		}
	}

	if (UCycleMenu* Menu = IsLocalController() ? Host->GetMenu() : nullptr)
	{
		Menu->Open(ECycleScreen::Title);
	}
}
