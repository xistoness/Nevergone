// Copyright Xyzto Works

#include "Cycle/CyclePlayerController.h"

#include "Cycle/CycleConfig.h"
#include "Cycle/CycleHUD.h"
#include "Cycle/CycleMenu.h"
#include "Cycle/CycleShelterGameMode.h"
#include "Cycle/CycleSubsystem.h"
#include "Night/NightAudio.h"

#include "Kismet/KismetSystemLibrary.h"

#include <algorithm>

ACycleShelterGameMode* ACyclePlayerController::GetShelterMode() const
{
	return GetWorld()->GetAuthGameMode<ACycleShelterGameMode>();
}

bool ACyclePlayerController::CanPlay() const
{
	return Super::CanPlay() && Menu && !Menu->IsOpen();
}

void ACyclePlayerController::BeginPlay()
{
	Super::BeginPlay();

	ACycleShelterGameMode* Mode = GetShelterMode();

	if (!Mode)
	{
		return;
	}

	Menu = NewObject<UCycleMenu>(this);
	Menu->Setup(UCycleSubsystem::Get(this), UCycleConfig::Get());
	Menu->PostNames = Mode->GetPostNames();
	Menu->OnTravel.BindWeakLambda(this, [this]() { UCycleSubsystem::Get(this)->Travel(); });
	Menu->OnQuit.BindWeakLambda(this, [this]() { UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false); });
	Menu->OnScreen.AddUObject(this, &ACyclePlayerController::HandleScreen);
	Menu->OnConfirm.AddWeakLambda(this, [this]() { NightAudio::PlayInterface(this, GetShelterMode()->GetConfig(), TEXT("OrderGiven")); });
	Menu->OnRefuse.AddWeakLambda(this, [this]() { NightAudio::PlayInterface(this, GetShelterMode()->GetConfig(), TEXT("OrderImpossible")); });

	Menu->Open(Mode->GetFirstScreen());
}

void ACyclePlayerController::HandleScreen(ECycleScreen Screen)
{
	const bool bOpen = Screen != ECycleScreen::None;

	SetShowMouseCursor(bOpen);

	if (bOpen)
	{
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		SetInputMode(Mode);

		Input_Sprint(false);

		// The screen keeps the releases to itself: a key held now would stay down.
		FlushPressedKeys();
	}
	else
	{
		SetInputMode(FInputModeGameOnly());
	}
}

bool ACyclePlayerController::InputKey(const FInputKeyEventArgs& Params)
{
	if (!Menu || !Menu->IsOpen())
	{
		return Super::InputKey(Params);
	}

	NoteDevice(Params);

	const FKey& Key = Params.Key;

	if (Params.Event != IE_Pressed && Params.Event != IE_Repeat)
	{
		return true;
	}

	const auto Is = [&Key](std::initializer_list<FKey> Keys)
	{
		return std::find(Keys.begin(), Keys.end(), Key) != Keys.end();
	};

	if (Is({ EKeys::Up, EKeys::W, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_LeftStick_Up })) { Menu->Move(-1); }
	else if (Is({ EKeys::Down, EKeys::S, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_LeftStick_Down })) { Menu->Move(1); }
	else if (Is({ EKeys::Left, EKeys::A, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_LeftStick_Left })) { Menu->Turn(-1); }
	else if (Is({ EKeys::Right, EKeys::D, EKeys::Gamepad_DPad_Right, EKeys::Gamepad_LeftStick_Right })) { Menu->Turn(1); }
	else if (Params.Event == IE_Repeat) { return true; }
	else if (Is({ EKeys::Enter, EKeys::SpaceBar, EKeys::E, EKeys::Gamepad_FaceButton_Bottom })) { Menu->Use(); }
	else if (Is({ EKeys::Escape, EKeys::BackSpace, EKeys::RightMouseButton, EKeys::Gamepad_FaceButton_Right })) { Menu->Back(); }
	else if (Key == EKeys::LeftMouseButton)
	{
		const ACycleHUD* Hud = GetHUD<ACycleHUD>();

		FVector2D Mouse;
		int32 Row = INDEX_NONE;
		int32 Column = INDEX_NONE;

		if (Hud && GetMousePosition(Mouse.X, Mouse.Y) && Hud->FindRow(Mouse, Row, Column))
		{
			Menu->Click(Row, Column);
		}
	}

	return true;
}

void ACyclePlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	Use = FCycleUse();

	if (!Menu || !GetShelterMode())
	{
		return;
	}

	if (!Menu->IsOpen())
	{
		if (CanPlay())
		{
			Use = GetShelterMode()->FindUse(*GetControlled());
		}

		return;
	}

	const ACycleHUD* Hud = GetHUD<ACycleHUD>();

	FVector2D Mouse;
	int32 Row = INDEX_NONE;
	int32 Column = INDEX_NONE;

	if (Hud && GetMousePosition(Mouse.X, Mouse.Y) && !Mouse.Equals(LastMouse, 1.0))
	{
		LastMouse = Mouse;

		if (Hud->FindRow(Mouse, Row, Column))
		{
			Menu->Hover(Row);
		}
	}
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
		Menu->Open(GetShelterMode()->IsMorning() ? ECycleScreen::Board : ECycleScreen::StartNight);
	}
	else if (Now.Kind == ECycleUse::Person)
	{
		Menu->Open(ECycleScreen::Person, Now.Survivor);
	}
	else if (Now.Kind != ECycleUse::None)
	{
		NightAudio::PlayInterface(this, GetShelterMode()->GetConfig(), GetShelterMode()->Work(Now) ? TEXT("OrderGiven") : TEXT("OrderImpossible"));
	}
}

void ACyclePlayerController::Input_Pause()
{
	if (Menu && !Menu->IsOpen())
	{
		Menu->Open(ECycleScreen::Pause);
	}
}
