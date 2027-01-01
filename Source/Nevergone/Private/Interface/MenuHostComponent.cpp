// Copyright Xyzto Works

#include "Interface/MenuHostComponent.h"

#include "Audio/AudioSubsystem.h"
#include "Cycle/CycleConfig.h"
#include "Cycle/CycleMenu.h"
#include "Cycle/CycleSubsystem.h"
#include "Interface/InterfacePen.h"
#include "Interface/InterfaceWidget.h"
#include "Night/NightAudio.h"
#include "Night/NightGameMode.h"

#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Kismet/KismetSystemLibrary.h"

#include <algorithm>

UMenuHostComponent::UMenuHostComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bTickEvenWhenPaused = true;
}

void UMenuHostComponent::BeginPlay()
{
	Super::BeginPlay();

	const UCycleSubsystem* Cycle = UCycleSubsystem::Get(this);

	bGamepad = Cycle && Cycle->bUsingGamepad;
}

APlayerController* UMenuHostComponent::GetPlayer() const
{
	return Cast<APlayerController>(GetOwner());
}

UCycleMenu* UMenuHostComponent::GetMenu()
{
	UCycleSubsystem* Cycle = UCycleSubsystem::Get(this);

	if (!Menu && Cycle)
	{
		Menu = NewObject<UCycleMenu>(this);
		Menu->Setup(Cycle, UCycleConfig::Get());
		Menu->OnTravel.BindWeakLambda(this, [Cycle]() { Cycle->Travel(); });
		Menu->OnLeave.BindWeakLambda(this, [Cycle]() { Cycle->GoToMenu(); });
		Menu->OnQuit.BindWeakLambda(this, [this]() { UKismetSystemLibrary::QuitGame(this, GetPlayer(), EQuitPreference::Quit, false); });
		Menu->OnScreen.AddUObject(this, &UMenuHostComponent::HandleScreen);
		Menu->OnConfirm.AddWeakLambda(this, [this]() { PlaySound(true); });
		Menu->OnRefuse.AddWeakLambda(this, [this]() { PlaySound(false); });
	}

	return Menu;
}

bool UMenuHostComponent::IsOpen() const
{
	return Menu && Menu->IsOpen();
}

void UMenuHostComponent::PlaySound(bool bDone) const
{
	if (const ANightGameMode* Mode = ANightGameMode::Get(this))
	{
		NightAudio::PlayInterface(this, Mode->GetConfig(), bDone ? TEXT("OrderGiven") : TEXT("OrderImpossible"));
	}
	else if (UAudioSubsystem* Audio = GetWorld()->GetGameInstance()->GetSubsystem<UAudioSubsystem>())
	{
		Audio->PlayUISoundEvent(bDone ? EUISoundEvent::ButtonConfirm : EUISoundEvent::AbilityUseInvalid);
	}
}

void UMenuHostComponent::HandleScreen(ECycleScreen Screen)
{
	APlayerController* Player = GetPlayer();

	const bool bOpen = Screen != ECycleScreen::None;

	if (bOpen && !Sheet)
	{
		Sheet = UInterfaceWidget::Show(Player, 300);

		if (Sheet)
		{
			Sheet->OnInterfacePaint.BindUObject(this, &UMenuHostComponent::Paint);
			Sheet->bGamepad = bGamepad;
		}
	}

	// A night that is over still has to be told to the campaign.
	if (bPausesWorld)
	{
		Player->SetPause(bOpen && Screen != ECycleScreen::NightOver);
	}

	if (bOpen)
	{
		TakeInput();

		// The screen keeps the releases to itself: a key held now would stay down.
		Player->FlushPressedKeys();
	}
	else
	{
		Player->SetShowMouseCursor(false);
		Player->SetInputMode(FInputModeGameOnly());
	}
}

void UMenuHostComponent::TakeInput()
{
	if (!IsOpen())
	{
		return;
	}

	APlayerController* Player = GetPlayer();

	// Through the game first: that is what takes the keys back from a widget
	// that had them.
	Player->SetInputMode(FInputModeGameOnly());

	FInputModeGameAndUI Mode;
	Mode.SetHideCursorDuringCapture(false);
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Player->SetInputMode(Mode);

	Player->SetShowMouseCursor(true);
}

void UMenuHostComponent::Paint(FInterfacePen& Pen)
{
	if (IsOpen())
	{
		Screens.Draw(Pen, *Menu);
	}
}

void UMenuHostComponent::NoteDevice(const FInputKeyEventArgs& Params)
{
	if (Params.Event == IE_Pressed || FMath::Abs(Params.AmountDepressed) > 0.4f)
	{
		bGamepad = Params.Key.IsGamepadKey();

		if (UCycleSubsystem* Cycle = UCycleSubsystem::Get(this))
		{
			Cycle->bUsingGamepad = bGamepad;
		}
	}

	if (Sheet)
	{
		Sheet->bGamepad = bGamepad;
	}
}

bool UMenuHostComponent::FindUnderMouse(int32& OutRow, int32& OutCell, TOptional<ECycleButton>& OutButton) const
{
	FVector2D Mouse;

	return Sheet && GetPlayer()->GetMousePosition(Mouse.X, Mouse.Y) && Screens.Find(Sheet->FromPixels(Mouse), OutRow, OutCell, OutButton);
}

bool UMenuHostComponent::HandleKey(const FInputKeyEventArgs& Params)
{
	if (!IsOpen())
	{
		if (Params.Key == Taken && Params.Event == IE_Repeat)
		{
			return true;
		}

		if (Params.Key == Taken)
		{
			Taken = FKey();
		}

		return false;
	}

	if (Params.Event == IE_Pressed)
	{
		Taken = Params.Key;
	}

	if (Params.Event != IE_Pressed && Params.Event != IE_Repeat)
	{
		return true;
	}

	const FKey& Key = Params.Key;

	const auto Is = [&Key](std::initializer_list<FKey> Keys)
	{
		return std::find(Keys.begin(), Keys.end(), Key) != Keys.end();
	};

	if (Is({ EKeys::Up, EKeys::W, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_LeftStick_Up })) { Menu->Move(-1); }
	else if (Is({ EKeys::Down, EKeys::S, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_LeftStick_Down })) { Menu->Move(1); }
	else if (Is({ EKeys::Left, EKeys::A, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_LeftStick_Left })) { Menu->Turn(-1); }
	else if (Is({ EKeys::Right, EKeys::D, EKeys::Gamepad_DPad_Right, EKeys::Gamepad_LeftStick_Right })) { Menu->Turn(1); }
	else if (Params.Event == IE_Repeat) { return true; }
	else if (Key == EKeys::MouseScrollUp) { Menu->Scroll(-1); }
	else if (Key == EKeys::MouseScrollDown) { Menu->Scroll(1); }
	else if (Is({ EKeys::Enter, EKeys::SpaceBar, EKeys::E, EKeys::Gamepad_FaceButton_Bottom })) { Menu->Use(); }
	else if (Is({ EKeys::Escape, EKeys::BackSpace, EKeys::RightMouseButton, EKeys::Gamepad_FaceButton_Right })) { Menu->Back(); }
	else if (Is({ EKeys::Q, EKeys::Delete, EKeys::Gamepad_FaceButton_Left })) { Menu->Press(ECycleButton::First); }
	else if (Is({ EKeys::F, EKeys::Gamepad_FaceButton_Top })) { Menu->Press(ECycleButton::Second); }
	else if (Is({ EKeys::Gamepad_Special_Right, EKeys::Subtract }))
	{
		// What paused resumes.
		if (Menu->GetScreen() == ECycleScreen::Pause || Menu->GetScreen() == ECycleScreen::Leave)
		{
			Menu->Close();
		}
		else if (Menu->GetScreen() == ECycleScreen::Talk)
		{
			Menu->Open(ECycleScreen::Pause);
		}
	}
	else if (Key == EKeys::LeftMouseButton)
	{
		int32 Row = INDEX_NONE;
		int32 Cell = INDEX_NONE;
		TOptional<ECycleButton> Button;

		if (FindUnderMouse(Row, Cell, Button))
		{
			Button.IsSet() ? Menu->Press(Button.GetValue()) : Menu->Click(Row, Cell);
		}
	}

	return true;
}

void UMenuHostComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	FVector2D Mouse;

	if (!IsOpen() || !GetPlayer()->IsLocalController() || !GetPlayer()->GetMousePosition(Mouse.X, Mouse.Y) || Mouse.Equals(LastMouse, 1.0))
	{
		return;
	}

	LastMouse = Mouse;

	int32 Row = INDEX_NONE;
	int32 Cell = INDEX_NONE;
	TOptional<ECycleButton> Button;

	if (FindUnderMouse(Row, Cell, Button) && !Button.IsSet())
	{
		Menu->Hover(Row, Cell);
	}
}
