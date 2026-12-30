// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "LevelTypes.generated.h"

USTRUCT(BlueprintType)
struct FLevelTransitionContext
{
	GENERATED_BODY()

	UPROPERTY()
	FName FromLevel;

	UPROPERTY()
	FName ToLevel;

	// Of UInterfaceStyle, on the loading screen.
	UPROPERTY()
	FName Picture;

};