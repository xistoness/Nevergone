// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "NightHUD.generated.h"

class ANightGameMode;
class UFont;
class ANightPlayerController;
class UNightSurvivorComponent;

// ---------------------------------------------------------------------------
// ANightHUD
//
// The night's screen, drawn on the canvas: the weapon, the depot, how each
// person is, what interact would do and the order being given. It never says
// anything about the horde: the sky and the zombies themselves do.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API ANightHUD : public AHUD
{
	GENERATED_BODY()

public:

	ANightHUD();

	virtual void DrawHUD() override;

private:

	enum class EAlign : uint8
	{
		Left,

		Centre,

		Right,
	};

	// Everything below is in units of a 1080-line screen.
	void Text(const FText& What, float X, float Y, float Size, const FLinearColor& Colour, EAlign Align = EAlign::Left, bool bBold = false);

	void Box(float X, float Y, float Width, float Height, const FLinearColor& Colour);

	void Line(float X, float Y, float ToX, float ToY, float Thickness, const FLinearColor& Colour);

	void DrawCrosshair();

	void DrawWeapon();

	void DrawPeople();

	void DrawPrompt();

	void DrawOrder();

	void DrawControls(float X, float Y);

	void DrawIntro();

	void DrawPause();

	void DrawResult();

	FText KeyName(const TCHAR* Keyboard, const TCHAR* Gamepad) const;

	UPROPERTY() TObjectPtr<UFont> Typeface;

	UPROPERTY(Transient) TObjectPtr<ANightGameMode> Mode;

	UPROPERTY(Transient) TObjectPtr<ANightPlayerController> Player;

	UPROPERTY(Transient) TObjectPtr<UNightSurvivorComponent> Person;

	float Unit = 1.0f;

	float Wide = 1920.0f;
};
