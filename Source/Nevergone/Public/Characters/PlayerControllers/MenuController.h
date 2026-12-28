// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "NevergonePlayerController.h"
#include "MenuController.generated.h"

class USoundBase;
class UMenuHostComponent;

/**
 * Generic controller for all menu screens (main menu, pause, game over, etc.).
 *
 * Responsibilities:
 *   - Starts the configured music track on BeginPlay
 *   - Disables gameplay input, enables UI-only input
 *
 * Usage:
 *   Create a Blueprint child of AMenuController for each menu screen.
 *   Assign MenuMusic in the Blueprint's Details panel.
 *   If a specific menu needs extra behavior, subclass and override BeginPlay.
 */
UCLASS()
class NEVERGONE_API AMenuController : public ANevergonePlayerController
{
	GENERATED_BODY()

public:

	AMenuController();

	virtual bool InputKey(const FInputKeyEventArgs& Params) override;

	UMenuHostComponent* GetHost() const { return Host; }

protected:

	// The screens: the campaigns, the settings.
	UPROPERTY(VisibleAnywhere, Category = "Menu") TObjectPtr<UMenuHostComponent> Host;

	virtual void BeginPlay() override;

	/**
	 * Music played while this menu is active.
	 * Assign in each Blueprint child — e.g., BP_MainMenuController,
	 * BP_PauseMenuController, etc.
	 * Leave null for silence.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Audio")
	TObjectPtr<USoundBase> MenuMusic;
};