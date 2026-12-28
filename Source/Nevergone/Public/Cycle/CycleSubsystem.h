// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Cycle/CycleRules.h"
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

	static UCycleSubsystem* Get(const UObject* Context);

	// --- Campaign ---

	bool IsActive() const { return bActive; }

	bool HasSavedCampaign() const;

	// Erases the saved campaign and starts another, on its first morning.
	void StartNew();

	// Goes back to the saved campaign. False when there is none it can read.
	bool Continue();

	// Forgets the running campaign. The saved one stays.
	void Leave();

	// Opens the level of the part of the day the campaign is in.
	void Travel();

	// --- State ---

	const FCycleState& GetState() const { return State; }

	const FCycleNumbers& GetNumbers() const;

	FOnCycleChanged OnChanged;

	// --- Morning ---

	bool SetTask(int32 Survivor, ECycleTask Task);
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

	// The slot of the campaign. Tests use one of their own.
	void SetSlot(const FString& Slot) { SlotName = Slot; }
	const FString& GetSlot() const { return SlotName; }

private:

	bool Report(bool bChanged);

	// Saves, or erases a campaign that is over: nobody is brought back.
	void Save();

	FCycleState State;

	FString SlotName = TEXT("Cycle_Campaign");

	bool bActive = false;
};
