// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Cycle/CycleTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "CycleBotSubsystem.generated.h"

class ACycleShelterGameMode;
class ANightGameMode;
class UCycleSubsystem;

// One part of a day, as the check reads it.
USTRUCT()
struct FCycleBotEntry
{
	GENERATED_BODY()

	UPROPERTY() int32 Day = 0;

	// Morning, Excursion or Night: what has just been played.
	UPROPERTY() FString Played;

	UPROPERTY() int32 Group = 0;
	UPROPERTY() int32 Infected = 0;

	UPROPERTY() int32 Food = 0;
	UPROPERTY() int32 Shells = 0;
	UPROPERTY() int32 Material = 0;
	UPROPERTY() int32 Medicine = 0;
	UPROPERTY() int32 Safeguards = 0;

	// Average of every barrier, and of those at the posts.
	UPROPERTY() float Barriers = 1.0f;
	UPROPERTY() float Posts = 1.0f;

	UPROPERTY() int32 Mounted = 0;

	// Safeguards on somebody, besides those in the depot, and people with more than a pistol.
	UPROPERTY() int32 Worn = 0;
	UPROPERTY() int32 Armed = 0;

	// Of a morning: people sent out without the player.
	UPROPERTY() int32 Alone = 0;

	// The names of what the campaign told.
	UPROPERTY() TArray<FString> Notes;

	// --- Of a night ---

	UPROPERTY() float Seconds = 0.0f;
	UPROPERTY() bool bWon = false;
	UPROPERTY() int32 People = 0;
};

USTRUCT()
struct FCycleBotReport
{
	GENERATED_BODY()

	UPROPERTY() FString Plan;
	UPROPERTY() int32 Seed = 0;

	// Whole days played.
	UPROPERTY() int32 Days = 0;

	UPROPERTY() bool bOver = false;

	// Saves read back, and those that came back different.
	UPROPERTY() int32 SavesChecked = 0;
	UPROPERTY() int32 SavesWrong = 0;

	UPROPERTY() TArray<FCycleBotEntry> Entries;
};

// ---------------------------------------------------------------------------
// UCycleBotSubsystem
//
// Plays days by itself for Scripts/cycle-check.sh: the shelter through the
// same calls the screens make, the night for real by the night's own bot, and
// the excursion by rule, without opening its level. Reads the save back at
// every change of phase. Exists only with -CycleBot on the command line:
//
//   -CycleBot=Story|Random|Good -CycleDays=4 -CycleSeed=1 -CycleReport=<file>
//
// Every morning somebody else goes out alone. Story makes everything happen
// once: a bite and a rescue on day 1, the player at home on day 2, a death outside on day 3. Random draws them. Good
// plays as somebody who knows the game would, to measure what they have on the
// eve of a night. With Morning,
// Dusk or Dawn it plays nothing: it brings a campaign there, for photographs.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API UCycleBotSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	static UCycleBotSubsystem* Get(const UObject* Context);

	// Plays what the shelter was opened for, and travels on.
	void PlayShelter(ACycleShelterGameMode& Mode);

	// Before the night is handed back, and after.
	void NoteNight(const ANightGameMode& Mode);
	void NoteDawn();

private:

	void PlayMorning(UCycleSubsystem& Cycle);

	// Of the plan Good: who goes where, and who stays to do what.
	void AssignWell(UCycleSubsystem& Cycle) const;

	// Starts the day, and brings back whoever the player went as.
	void PlayDay(UCycleSubsystem& Cycle, int32 Alone);
	void PlayPreparation(UCycleSubsystem& Cycle, ACycleShelterGameMode& Mode);

	FCycleExcursionResult Imagine(const FCycleState& State);

	FCycleBotEntry& Note(const TCHAR* Played, int32 Day);

	void CheckSave();

	void Finish();

	// Only for photographs.
	bool bPosing = false;

	FCycleBotReport Report;

	FRandomStream Random;

	FString ReportPath;

	int32 DaysToPlay = 4;

	FCycleBotEntry Night;
};
