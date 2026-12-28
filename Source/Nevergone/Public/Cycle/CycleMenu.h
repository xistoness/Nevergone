// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Cycle/CycleTypes.h"
#include "UObject/Object.h"
#include "CycleMenu.generated.h"

class UCycleConfig;
class UCycleSubsystem;

// The screens of the shelter by day.
UENUM()
enum class ECycleScreen : uint8
{
	None,

	// Continue, new, quit.
	Title,

	// What the night did, then what the day did: the campaign's lines.
	Summary,

	// Who does what today.
	Board,

	Backpack,

	// One survivor: how they are and, before the night, weapon and post.
	Person,

	// The last look before the horde.
	StartNight,

	Pause,

	// Everybody died.
	Over,
};

// One row of a screen.
struct FCycleRow
{
	FText Label;

	// To the right of the label.
	FText Value;

	// Under it, smaller.
	FText Detail;

	bool bEnabled = true;

	bool bAlarm = false;

	// The confirm button on this row, or a click.
	TFunction<void()> Use;

	// Left and right on this row: -1 or 1.
	TFunction<void(int32)> Turn;

	// On the board: which column the survivor is in. INDEX_NONE for rows that
	// are not a survivor's.
	int32 Column = INDEX_NONE;

	// A click on a column.
	TFunction<void(int32)> Pick;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FOnCycleScreen, ECycleScreen);

// ---------------------------------------------------------------------------
// UCycleMenu
//
// What the screens of the shelter say and do, without drawing anything:
// ACycleHUD draws the rows and ACyclePlayerController moves the cursor. Every
// change goes through UCycleSubsystem, and the rows are written again after.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API UCycleMenu : public UObject
{
	GENERATED_BODY()

public:

	void Setup(UCycleSubsystem* InCycle, const UCycleConfig* InConfig);

	void Open(ECycleScreen Screen, int32 Survivor = 0);
	void Close() { Open(ECycleScreen::None); }

	ECycleScreen GetScreen() const { return Screen; }
	bool IsOpen() const { return Screen != ECycleScreen::None; }

	// --- What it says ---

	const FText& GetTitle() const { return Title; }

	// Above the rows.
	const TArray<FText>& GetText() const { return Text; }

	const TArray<FCycleRow>& GetRows() const { return Rows; }

	int32 GetCursor() const { return Cursor; }

	// --- What the player does ---

	void Move(int32 Down);
	void Turn(int32 Right);
	void Use();
	void Back();
	void Hover(int32 Row);

	// Column: on the board, the task. On other rows, the arrow: 0 is left, 1 right.
	void Click(int32 Row, int32 Column = INDEX_NONE);

	// --- Words ---

	// "Marcus had a rest."
	FText Say(const FCycleLine& Line) const;

	static FText TaskName(ECycleTask Task);

	// "Infected. Without food for 1 day." Never how long an infection has left.
	FText DescribeHealth(const FCycleSurvivor& Survivor) const;

	// What the post's actor is called on screen. Set by the shelter.
	TMap<FName, FText> PostNames;

	// --- What the owner does when a row asks ---

	FSimpleDelegate OnTravel;
	FSimpleDelegate OnQuit;
	FOnCycleScreen OnScreen;

	FSimpleMulticastDelegate OnConfirm;
	FSimpleMulticastDelegate OnRefuse;

private:

	void Write();

	void WriteTitle();
	void WriteSummary();
	void WriteBoard();
	void WriteBackpack();
	void WritePerson();
	void WriteStartNight();
	void WritePause();
	void WriteOver();

	FCycleRow& Add(const FText& Label, TFunction<void()> Use = nullptr);

	// Plays the sound of a change that was or was not allowed.
	void Tried(bool bDone);

	void TurnPost(int32 Survivor, int32 Right);

	UPROPERTY() TObjectPtr<UCycleSubsystem> Cycle;
	UPROPERTY() TObjectPtr<const UCycleConfig> Config;

	ECycleScreen Screen = ECycleScreen::None;

	int32 Subject = 0;

	int32 Cursor = 0;

	// The person's screen was opened from the one that begins the night, and
	// goes back to it.
	bool bBeforeNight = false;

	// Starting again would erase a campaign: asked twice.
	bool bAskedNew = false;

	FText Title;
	TArray<FText> Text;
	TArray<FCycleRow> Rows;
};
