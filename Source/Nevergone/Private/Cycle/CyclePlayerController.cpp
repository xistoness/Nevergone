// Copyright Xyzto Works

#include "Cycle/CyclePlayerController.h"

#include "Cycle/CycleMenu.h"
#include "Cycle/CycleShelterGameMode.h"
#include "Interface/MenuHostComponent.h"
#include "Night/NightAudio.h"

ACyclePlayerController::ACyclePlayerController()
{
	// Nothing hunts anybody here.
	Host->bPausesWorld = false;
}

UCycleMenu* ACyclePlayerController::GetMenu() const
{
	return Host->GetMenu();
}

ACycleShelterGameMode* ACyclePlayerController::GetShelterMode() const
{
	return GetWorld()->GetAuthGameMode<ACycleShelterGameMode>();
}

void ACyclePlayerController::BeginPlay()
{
	Super::BeginPlay();

	const ACycleShelterGameMode* Mode = GetShelterMode();

	if (!Mode || !GetMenu())
	{
		return;
	}

	GetMenu()->PostNames = Mode->GetPostNames();

	// Of the night's, only what the day has.
	GetMenu()->Controls =
	{
		{ INVTEXT("E"), INVTEXT("X"), NSLOCTEXT("Night", "HelpUse", "Use") },
		{ INVTEXT("Tab  1-6"), INVTEXT("RB  D-pad"), NSLOCTEXT("Night", "HelpSwitch", "Change survivor") },
		{ INVTEXT("Shift"), INVTEXT("L3"), NSLOCTEXT("Night", "HelpRun", "Run") },
		{ INVTEXT("Ctrl"), INVTEXT("R3"), NSLOCTEXT("Night", "HelpCrouch", "Crouch") },
		{ NSLOCTEXT("Night", "KeySpace", "Space"), INVTEXT("A"), NSLOCTEXT("Night", "HelpJump", "Jump") },
	};

	GetMenu()->Open(Mode->GetFirstScreen());
}

void ACyclePlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	Use = GetShelterMode() && CanPlay() ? GetShelterMode()->FindUse(*GetControlled()) : FCycleUse();
}

void ACyclePlayerController::Input_Interact(bool bHeld)
{
	if (!bHeld || !CanPlay())
	{
		return;
	}

	// What is on screen is what happens.
	const FCycleUse Now = Use;

	if (Now.Kind == ECycleUse::Board)
	{
		GetMenu()->Open(GetShelterMode()->IsMorning() ? ECycleScreen::Board : ECycleScreen::StartNight);
	}
	else if (Now.Kind == ECycleUse::Person)
	{
		GetMenu()->Talk(Now.Survivor);
	}
	else if (Now.Kind != ECycleUse::None)
	{
		NightAudio::PlayInterface(this, GetShelterMode()->GetConfig(), GetShelterMode()->Work(Now) ? TEXT("OrderGiven") : TEXT("OrderImpossible"));
	}
}
