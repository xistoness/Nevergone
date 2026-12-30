// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Cycle/CycleRules.h"
#include "Cycle/CycleSaveGame.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "CycleSubsystem.generated.h"

DECLARE_MULTICAST_DELEGATE(FOnCycleChanged);

// ---------------------------------------------------------------------------
// UCycleSubsystem
//
// The only owner of the campaign: who is in the group, what they own and what
// part of the day it is. Everybody else reads the state and asks for changes
// here; the changes themselves are CycleRules'. It saves the campaign when a
// part of the day begins, so quitting comes back to where that part began,
// and opens the level that part is played in.
//
// Independent of the project's older flow: it uses none of its managers nor
// its saves. While no campaign runs, IsActive is false and nothing in the
// game behaves differently.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API UCycleSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	// What the player last touched, from one level to the next.
	bool bUsingGamepad = false;

	static UCycleSubsystem* Get(const UObject* Context);

	// --- Campaign ---

	bool IsActive() const { return bActive; }

	// What the list of campaigns shows, without opening any of them. By slot: the
	// ones that were deleted leave a free one behind.
	const TArray<FCycleSlot>& GetSlots();

	bool HasSavedCampaign() { return GetLatest() != INDEX_NONE; }

	// The slot played last, or INDEX_NONE.
	int32 GetLatest();

	// The slots with a campaign in them, the one played last first.
	TArray<int32> GetByLatest();

	// Starts another campaign, on its first morning. There is always room, and
	// it is never written over another.
	void StartNew();

	// Goes back to a saved campaign, the latest when none is named. False when
	// there is none it can read.
	bool Continue(int32 Slot = INDEX_NONE);

	bool DeleteCampaign(int32 Slot);

	// Every campaign of this set of slots, for tests to leave nothing behind.
	void DeleteAll();
	static void DeleteAll(const FString& Name);

	// Forgets the running campaign. The saved one stays.
	void Leave();

	// Opens the level of the part of the day the campaign is in.
	void Travel();

	// Forgets the running campaign and opens the main menu.
	void GoToMenu();

	// --- State ---

	const FCycleState& GetState() const { return State; }

	const FCycleNumbers& GetNumbers() const;

	FOnCycleChanged OnChanged;

	// --- Morning ---

	bool SetTask(int32 Survivor, ECycleTask Task);
	bool Send(int32 Survivor, FName Place);
	bool Control(int32 Survivor);
	bool Pack(FName Item);
	bool Unpack(FName Item);

	// To the excursion or, with nobody leaving, to the preparation.
	bool StartDay();

	// --- Preparation ---

	bool Mount(FName Point, ECycleMount Kind, int32 Uses);
	bool Unmount(FName Point, int32 FullUses);
	bool ToggleShotgun(int32 Survivor);
	// In the morning too.
	bool ToggleSafeguard(int32 Survivor);
	bool SetPost(int32 Survivor, FName Post);
	bool StartNight();

	// --- Results ---

	bool FinishExcursion(const FCycleExcursionResult& Result);
	bool FinishNight(const FCycleNightResult& Result);

	// What the slots are called. Tests use names of their own.
	void SetSlots(const FString& Name);

private:

	bool Report(bool bChanged);

	// Draws the building of whoever the player drives, when there is none yet.
	void DrawBuilding();

	// Saves, or erases a campaign that is over: nobody is brought back.
	void Save();

	// The first one has the name the single campaign had.
	static FString NameSlot(const FString& Name, int32 Slot);
	FString GetSlotName(int32 Slot) const { return NameSlot(SlotName, Slot); }

	// The slots with a file on disk, whatever the list says.
	static TSet<int32> FindOnDisk(const FString& Name);

	void SaveIndex();

	// Gives a number to each campaign without one, the oldest first. True when
	// there was any.
	bool NumberSlots();

	FCycleState State;

	FString SlotName = TEXT("Cycle_Campaign");

	UPROPERTY() TArray<FCycleSlot> Slots;

	int32 LastNumber = 0;

	// Not until somebody asks.
	bool bListed = false;

	int32 CurrentSlot = INDEX_NONE;

	bool bActive = false;
};
