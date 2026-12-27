// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "ExcursionValidationSettings.generated.h"

// A fault in an asset that is not to be corrected now.
USTRUCT()
struct FKnownContentFault
{
	GENERATED_BODY()

	// Full package name.
	UPROPERTY(EditAnywhere, Category = "Excursion")
	FString Package;

	// Part of the message it stands for.
	UPROPERTY(EditAnywhere, Category = "Excursion")
	FString Message;

	UPROPERTY(EditAnywhere, Category = "Excursion")
	FString Reason;
};

// ---------------------------------------------------------------------------
// UExcursionValidationSettings
//
// What the excursion's validators look at besides the Blueprints and enemy
// types the code already knows. Lives in DefaultGame.ini.
// ---------------------------------------------------------------------------
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Excursion Validation"))
class UExcursionValidationSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	// Every level an excursion is played in.
	UPROPERTY(Config, EditAnywhere, Category = "Excursion", meta = (AllowedClasses = "/Script/Engine.World"))
	TArray<FSoftObjectPath> Maps;

	// The editor still shows them; the check by the command line does not fail
	// for them.
	UPROPERTY(Config, EditAnywhere, Category = "Excursion")
	TArray<FKnownContentFault> KnownFaults;
};
