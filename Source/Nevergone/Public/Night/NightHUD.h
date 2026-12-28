// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "NightHUD.generated.h"

class ANightGameMode;
class ANightPlayerController;
class FInterfacePen;
class UInterfaceWidget;
class UNightSurvivorComponent;
struct FInterfaceKey;

// ---------------------------------------------------------------------------
// ANightHUD
//
// The night's screen: who is being controlled, their weapon and what is loaded
// in it, what the interact button would do, and the orders, marked on the
// world. Everything else is for the player to see and hear in the shelter.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API ANightHUD : public AHUD
{
	GENERATED_BODY()

public:

	virtual void BeginPlay() override;

protected:

	// Draws one frame. Not called while a screen is open.
	virtual void Paint(FInterfacePen& Pen);

	// A button and what it does, across the middle of the lower part.
	static void DrawPrompt(FInterfacePen& Pen, const FInterfaceKey& Key, float Down = 0.0f);

	UPROPERTY(Transient) TObjectPtr<ANightPlayerController> Player;

private:

	void HandlePaint(FInterfacePen& Pen);

	void DrawCrosshair(FInterfacePen& Pen) const;

	void DrawPerson(FInterfacePen& Pen) const;

	void DrawPrompts(FInterfacePen& Pen) const;

	void DrawOrders(FInterfacePen& Pen) const;

	UPROPERTY(Transient) TObjectPtr<UInterfaceWidget> Sheet;

	UPROPERTY(Transient) TObjectPtr<ANightGameMode> Mode;

	UPROPERTY(Transient) TObjectPtr<UNightSurvivorComponent> Person;
};
