// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "CycleAssetSettings.generated.h"

class UCycleConfig;
class UInputAction;
class UInputMappingContext;
class UNoiseDefinition;
class USoundBase;

// ---------------------------------------------------------------------------
// UCycleAssetSettings
//
// Where the code finds the assets made by script in Content/Cycle, which no
// Blueprint points at. Edited in Project Settings > Game > Cycle Assets and
// stored in DefaultGame.ini. An empty entry turns its feature silent or off,
// never into an error.
// ---------------------------------------------------------------------------
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Cycle Assets"))
class NEVERGONE_API UCycleAssetSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:

	// The campaign's numbers and assets.
	UPROPERTY(Config, EditAnywhere, Category = "Cycle")
	TSoftObjectPtr<UCycleConfig> Config;

	// Played on the main menu.
	UPROPERTY(Config, EditAnywhere, Category = "Cycle")
	TSoftObjectPtr<USoundBase> MenuMusic = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Audio/Music/Nevergone_MainMenuMusic.Nevergone_MainMenuMusic")));

	// --- Excursion: the strike ---

	UPROPERTY(Config, EditAnywhere, Category = "Strike")
	TSoftObjectPtr<UInputAction> StrikeInput;

	// Added next to the excursion's own context, which stays as it is.
	UPROPERTY(Config, EditAnywhere, Category = "Strike")
	TSoftObjectPtr<UInputMappingContext> StrikeMappingContext;

	// The blow landing on an enemy. Tagged Noise.Strike.
	UPROPERTY(Config, EditAnywhere, Category = "Strike")
	TSoftObjectPtr<UNoiseDefinition> StrikeNoise;

	// The swing, hit or miss. Only the player hears it.
	UPROPERTY(Config, EditAnywhere, Category = "Strike")
	TSoftObjectPtr<USoundBase> StrikeSwingSound;

	// The melee item breaking in the survivor's hands. Only the player hears it.
	UPROPERTY(Config, EditAnywhere, Category = "Strike")
	TSoftObjectPtr<USoundBase> ItemBreakSound;
};
