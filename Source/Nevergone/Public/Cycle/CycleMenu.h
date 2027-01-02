// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Cycle/CycleTypes.h"
#include "Types/ExcursionTypes.h"
#include "UObject/Object.h"
#include "CycleMenu.generated.h"

class UCycleConfig;
class UCycleSubsystem;
class UDialogueData;
class UDialogueSubsystem;

// Every screen of the game that is not somebody walking about.
UENUM()
enum class ECycleScreen : uint8
{
	None,

	// The main menu: continue, new, campaigns, settings, quit.
	Title,

	// The campaigns on disk, the one played last on top.
	Campaigns,

	Settings,

	// What the night did, or what the day did.
	Summary,

	// Who does what today.
	Board,

	Backpack,

	// Who goes where in the city, and which of them the player is.
	Map,

	// Somebody talking, through UDialogueSubsystem.
	Talk,

	// Weapon, safeguard and post of each, and the last look before the horde.
	StartNight,

	Pause,

	// At the way out of a building: whether to leave it.
	Leave,

	// Everybody died.
	Over,

	// A night that ended, before leaving it.
	NightOver,

	// An excursion that ended, before leaving the building.
	Result,
};

// The buttons of a screen besides the arrows.
enum class ECycleButton : uint8
{
	// Enter, A.
	Use,

	// Escape, B.
	Back,

	// Q, X.
	First,

	// F, Y.
	Second,
};

// One place of a row with columns.
struct FCycleCell
{
	// Empty for a cross, when marked, or a dash.
	FText Text;

	bool bMarked = false;
};

// One row of a screen.
struct FCycleRow
{
	FText Label;

	// To the right of the label.
	FText Value;

	// After it, in a smaller hand.
	FText Detail;

	bool bEnabled = true;

	// Bitten, or cannot be undone.
	bool bAlarm = false;

	// Whoever the player drives.
	bool bMine = false;

	// Goes with a safeguard.
	bool bGuarded = false;

	// The confirm button on this row, or a click.
	TFunction<void()> Use;

	// Left and right on this row: -1 or 1.
	TFunction<void(int32)> Turn;

	// Under the columns of the screen. Left and right go from one to another,
	// and the confirm button calls Pick with it.
	TArray<FCycleCell> Cells;
	TFunction<void(int32)> Pick;

	// Whose row this is, or 0.
	int32 Survivor = 0;
};

// Somebody, and what became of them.
struct FCycleTally
{
	FText Name;

	// One or two words.
	FText What;

	bool bAlarm = false;

	// Struck out.
	bool bDead = false;
};

// A line of the paper beside the board.
struct FCycleFigure
{
	FText Label;
	FText Value;

	bool bAlarm = false;
};

// Somewhere on the map: the row of the same number.
struct FCycleSpot
{
	FText Name;

	// Where the name starts, on a screen of 1920 by 1080.
	FVector2D At = FVector2D::ZeroVector;

	// Items, by the names of CycleItems.
	TArray<FName> Likely;

	int32 Heads = 1;

	// Crossed out, and nobody can be sent there.
	bool bVisited = false;

	// Whoever of the group died there and still lies there.
	TArray<FText> Lost;
};

struct FCycleHint
{
	ECycleButton Button;

	FText Does;
};

// A control of the mode that is paused.
struct FCycleControl
{
	FText Keyboard;
	FText Gamepad;
	FText Does;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FOnCycleScreen, ECycleScreen);

// ---------------------------------------------------------------------------
// UCycleMenu
//
// What the screens say and do, without drawing anything: FCycleScreens draws
// them and UMenuHostComponent brings the keys. Every change to a campaign goes
// through UCycleSubsystem, and the screen is written again after.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API UCycleMenu : public UObject
{
	GENERATED_BODY()

public:

	void Setup(UCycleSubsystem* InCycle, const UCycleConfig* InConfig);

	void Open(ECycleScreen Screen);
	void Close();

	// The conversation of somebody in the shelter, as they are today.
	void Talk(int32 Survivor);

	// The end of an excursion. Going on calls OnResult.
	void OpenResult(const FExcursionResult& Result);

	// The end of a night. Going on calls OnNight. In a campaign the names are
	// left for the dawn's board.
	void OpenNight(bool bWon, bool bCampaign, const TArray<FCycleTally>& People, const TArray<FCycleFigure>& Figures);

	ECycleScreen GetScreen() const { return Screen; }
	bool IsOpen() const { return Screen != ECycleScreen::None; }

	// Real seconds since this screen opened.
	float GetAge() const;

	// --- What it says ---

	const FText& GetTitle() const { return Title; }

	// Why something cannot be done, when it has to be said.
	const FText& GetNote() const { return Note; }

	const TArray<FText>& GetColumns() const { return Columns; }
	const TArray<FCycleRow>& GetRows() const { return Rows; }
	const TArray<FCycleTally>& GetTallies() const { return Tallies; }
	const TArray<FCycleFigure>& GetFigures() const { return Figures; }
	const TArray<FCycleHint>& GetHints() const { return Hints; }

	// The places, on Map. The rows after them are the people who stay.
	const TArray<FCycleSpot>& GetSpots() const { return Spots; }

	// Who goes to the next place chosen, or 0.
	int32 GetHeld() const { return Held; }

	const FCycleSurvivor* FindSurvivor(int32 Id) const;

	// Where the tape with that person's name is stuck, on the table.
	static FVector2D GetTape(int32 Index) { return FVector2D(1650.0 + (Index % 2) * 22.0, 225.0 + Index * 124.0); }

	// What somebody is saying, on Talk.
	const FText& GetSaid() const { return Said; }

	int32 GetCursor() const { return Cursor; }
	int32 GetCell() const { return Cell; }

	// The rows Campaigns has room for, and the first one in sight.
	static constexpr int32 CampaignsInSight = 6;
	int32 GetFirst() const { return First; }

	// Attributes of whoever the cursor is on. Empty when it is on nobody.
	FText DescribeCurrent() const;

	// The backpack, one entry a unit, and how many fit.
	TArray<FName> GetPacked() const;
	int32 GetPockets() const;

	// The kind the cursor is on, on Backpack.
	FName GetKind() const { return Kinds.IsValidIndex(Cursor) ? Kinds[Cursor] : FName(); }

	FText GetItemName(FName Item) const;

	// None: what everybody has.
	FText GetWeaponName(FName Weapon) const;

	// What the item is drawn with in a pocket. There may be no such picture.
	FName GetPicture(FName Item) const;

	// What is told happened overnight.
	bool IsDawn() const;

	// Opened over the world, and not in the main menu.
	bool IsInGame() const { return bInGame; }

	// --- What the player does ---

	void Move(int32 Down);
	void Turn(int32 Right);

	// The wheel, on a list longer than its screen. It stops at the ends.
	void Scroll(int32 Down);

	void Press(ECycleButton Button);
	void Use() { Press(ECycleButton::Use); }
	void Back() { Press(ECycleButton::Back); }
	void Hover(int32 Row, int32 InCell = INDEX_NONE);

	// Cell: the place of a row with columns. On other rows, the arrow: 0 is
	// left, 1 right.
	void Click(int32 Row, int32 InCell = INDEX_NONE);

	// --- Words ---

	static FText TaskName(ECycleTask Task);

	// What the post's actor is called on screen. Set by the shelter.
	TMap<FName, FText> PostNames;

	// Shown on the pause. Set by the controller of the mode.
	TArray<FCycleControl> Controls;

	// --- What the owner does when a row asks ---

	// To the level the campaign is in.
	FSimpleDelegate OnTravel;

	// To the main menu.
	FSimpleDelegate OnLeave;

	FSimpleDelegate OnQuit;
	// Out of the building.
	FSimpleDelegate OnExit;

	FSimpleDelegate OnResult;
	FSimpleDelegate OnNight;

	FOnCycleScreen OnScreen;

	FSimpleMulticastDelegate OnConfirm;
	FSimpleMulticastDelegate OnRefuse;

private:

	void Write();

	void WriteTitle();
	void WriteCampaigns();

	// Keeps the cursor among the rows in sight.
	void Follow();
	void WriteSettings();
	void WriteSummary();
	void WriteBoard();
	void WriteBackpack();
	void WriteMap();

	// To whatever is that way on the map.
	void Go(const FVector2D& Way);

	void OpenMap(int32 Survivor);
	void WriteTalk();
	void WriteStartNight();

	// A figure for each kind there is, or that a weapon of the group takes.
	void WriteAmmo();
	void WritePause();
	void WriteLeave();
	void WriteOver();
	void WriteNightOver();
	void WriteResult();

	void GoBack();

	// Into a saved campaign, or says that it cannot be read.
	void Resume(int32 Slot);

	FCycleRow& Add(const FText& Label, TFunction<void()> Use = nullptr);

	void Hint(ECycleButton Button, const FText& Does) { Hints.Add({ Button, Does }); }

	void Figure(const FText& Label, int32 Value, bool bAlarm = false);

	// Plays the sound of a change that was or was not allowed.
	void Tried(bool bDone);

	void TurnPost(int32 Survivor, int32 Right);

	void AddVolume(const FText& Label, uint8 Category);

	void AddSensitivity(const FText& Label, uint8 Which);

	void HandleDialogueNode(const struct FDialogueNode& Node);
	void HandleDialogueEnded();

	UPROPERTY() TObjectPtr<UCycleSubsystem> Cycle;
	UPROPERTY() TObjectPtr<const UCycleConfig> Config;
	UPROPERTY() TObjectPtr<UDialogueSubsystem> Dialogue;

	// The conversation Talk made, while it goes on.
	UPROPERTY() TObjectPtr<UDialogueData> Conversation;

	ECycleScreen Screen = ECycleScreen::None;

	// Where Settings and Campaigns go back to.
	ECycleScreen Under = ECycleScreen::None;
	int32 UnderCursor = 0;

	int32 Cursor = 0;
	int32 Cell = 0;
	int32 First = 0;

	// Who Talk is with, in the shelter.
	int32 Subject = 0;

	int32 Held = 0;

	// Taken from a place where the player was going as them: still so in another.
	int32 HeldMine = 0;

	void PickUp(int32 Survivor);

	// The slot of the campaign about to be deleted, asked once more.
	int32 Asked = INDEX_NONE;

	// The slot of each row, on Campaigns.
	TArray<int32> Listed;

	bool bInGame = true;

	double OpenedAt = 0.0;

	FText Title;
	FText Note;
	FText Said;
	TArray<FText> Columns;
	TArray<FCycleRow> Rows;
	TArray<FCycleTally> Tallies;
	TArray<FCycleFigure> Figures;
	TArray<FCycleHint> Hints;
	TArray<FCycleSpot> Spots;

	// By row, on Backpack.
	TArray<FName> Kinds;

	FExcursionResult Excursion;

	struct FNight
	{
		bool bWon = false;
		bool bCampaign = false;
		TArray<FCycleTally> People;
		TArray<FCycleFigure> Figures;
	};

	FNight Night;
};
