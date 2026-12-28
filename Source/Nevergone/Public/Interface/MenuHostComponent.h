// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Cycle/CycleScreens.h"
#include "MenuHostComponent.generated.h"

class APlayerController;
class FInterfacePen;
class UCycleMenu;
class UInterfaceWidget;
enum class ECycleScreen : uint8;
struct FInputKeyEventArgs;

// ---------------------------------------------------------------------------
// UMenuHostComponent
//
// The screens of UCycleMenu on a player controller: it draws them, brings them
// the keyboard, the gamepad and the mouse, and gives the mouse back to the
// game when they close. Every controller that has screens has one of these, so
// that they are the same everywhere.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API UMenuHostComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UMenuHostComponent();

	// Stops the world while a screen is open.
	bool bPausesWorld = false;

	// Made the first time somebody asks.
	UCycleMenu* GetMenu();

	bool IsOpen() const;

	virtual void BeginPlay() override;

	// True when a screen is open, or just closed, and kept the key.
	bool HandleKey(const FInputKeyEventArgs& Params);

	// The prompts name the keys of the device last touched.
	void NoteDevice(const FInputKeyEventArgs& Params);

	bool IsUsingGamepad() const { return bGamepad; }

	// Takes the keys and the mouse for the open screen again, after somebody
	// else changed the input mode.
	void TakeInput();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:

	APlayerController* GetPlayer() const;

	void HandleScreen(ECycleScreen Screen);

	void Paint(FInterfacePen& Pen);

	void PlaySound(bool bDone) const;

	// What the mouse is over.
	bool FindUnderMouse(int32& OutRow, int32& OutCell, TOptional<ECycleButton>& OutButton) const;

	UPROPERTY(Transient) TObjectPtr<UCycleMenu> Menu;
	UPROPERTY(Transient) TObjectPtr<UInterfaceWidget> Sheet;

	FCycleScreens Screens;

	// Where the mouse was, to follow it only when it moves.
	FVector2D LastMouse = FVector2D::ZeroVector;

	bool bGamepad = false;

	// The last key a screen took. While it is held it repeats, also after the
	// screen closed, and the game would take that for a press.
	FKey Taken;
};
