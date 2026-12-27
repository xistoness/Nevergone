// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Cycle/CycleTypes.h"
#include "GameFramework/SaveGame.h"
#include "CycleSaveGame.generated.h"

// The one campaign on disk. Apart from every other save of the project.
UCLASS()
class NEVERGONE_API UCycleSaveGame : public USaveGame
{
	GENERATED_BODY()

public:

	static constexpr int32 CurrentVersion = 1;

	UPROPERTY(SaveGame) int32 Version = CurrentVersion;

	UPROPERTY(SaveGame) FCycleState State;
};
