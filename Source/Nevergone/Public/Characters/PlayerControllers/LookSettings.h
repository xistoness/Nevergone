// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "LookSettings.generated.h"

// ---------------------------------------------------------------------------
// ULookSettings
//
// How the mouse and the stick turn the view, the same in every mode. What the
// player chooses on top of it (the sensitivities) is a preference and lives in
// UNevergoneGameUserSettings.
//
// Edited in Project Settings > Game > Look and stored in DefaultGame.ini, so
// tuning needs no recompile.
// ---------------------------------------------------------------------------
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Look"))
class NEVERGONE_API ULookSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:

	// --- Mouse ---

	// Turned per count of the mouse, at sensitivity 1.
	UPROPERTY(Config, EditAnywhere, Category = "Mouse", meta = (ClampMin = "0.0", Units = "deg"))
	float MouseDegrees = 0.065f;

	// Time the smoothing spreads a movement over. Zero turns it off.
	UPROPERTY(Config, EditAnywhere, Category = "Mouse", meta = (ClampMin = "0.0", Units = "s"))
	float MouseSmoothing = 0.008f;

	// --- Stick ---

	// Turned per second with the stick all the way, at sensitivity 1.
	UPROPERTY(Config, EditAnywhere, Category = "Stick", meta = (ClampMin = "0.0"))
	float StickYawRate = 160.0f;

	UPROPERTY(Config, EditAnywhere, Category = "Stick", meta = (ClampMin = "0.0"))
	float StickPitchRate = 100.0f;

	// Share of the stick's travel that does nothing.
	UPROPERTY(Config, EditAnywhere, Category = "Stick", meta = (ClampMin = "0.0", ClampMax = "0.9"))
	float StickDeadZone = 0.15f;

	// One is a straight line; the higher, the finer the turn near the centre.
	UPROPERTY(Config, EditAnywhere, Category = "Stick", meta = (ClampMin = "1.0"))
	float StickCurve = 2.0f;

	// From standing still to the full turn. Letting go stops at once.
	UPROPERTY(Config, EditAnywhere, Category = "Stick", meta = (ClampMin = "0.0", Units = "s"))
	float StickAcceleration = 0.18f;
};
