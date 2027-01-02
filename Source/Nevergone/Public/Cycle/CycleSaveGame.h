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

	// What the campaign is called on the list. Given once, and to no other after
	// it is deleted. The slot is not it: another campaign takes that.
	UPROPERTY(SaveGame) int32 Number = 0;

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

	// The last FCycleSlot::Number given.
	UPROPERTY(SaveGame) int32 LastNumber = 0;
};

// One campaign on disk. Apart from every other save of the project.
UCLASS()
class NEVERGONE_API UCycleSaveGame : public USaveGame
{
	GENERATED_BODY()

public:

	// 2: the weapons are a list, and no longer a count of shotguns.
	static constexpr int32 CurrentVersion = 2;

	UPROPERTY(SaveGame) int32 Version = CurrentVersion;

	// FCycleSlot::Number, for when the list is lost. 0 in one from before.
	UPROPERTY(SaveGame) int32 Number = 0;

	UPROPERTY(SaveGame) FCycleState State;
};
