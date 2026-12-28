// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Cycle/CycleTypes.h"
#include "GameFramework/SaveGame.h"
#include "CycleSaveGame.generated.h"

// What the list says of a campaign, without opening it.
USTRUCT()
struct NEVERGONE_API FCycleSlot
{
	GENERATED_BODY()

	// 0 when the slot is free.
	UPROPERTY(SaveGame) int32 Day = 0;

	UPROPERTY(SaveGame) TArray<FString> Names;

	UPROPERTY(SaveGame) FDateTime SavedAt = FDateTime(0);

	bool IsFree() const { return Day == 0; }
};

// The list. Made again from the campaigns when it is missing or wrong.
UCLASS()
class NEVERGONE_API UCycleIndexSaveGame : public USaveGame
{
	GENERATED_BODY()

public:

	UPROPERTY(SaveGame) TArray<FCycleSlot> Slots;
};

// One campaign on disk. Apart from every other save of the project.
UCLASS()
class NEVERGONE_API UCycleSaveGame : public USaveGame
{
	GENERATED_BODY()

public:

	static constexpr int32 CurrentVersion = 1;

	UPROPERTY(SaveGame) int32 Version = CurrentVersion;

	UPROPERTY(SaveGame) FCycleState State;
};
