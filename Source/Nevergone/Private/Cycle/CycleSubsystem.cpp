// Copyright Xyzto Works

#include "Cycle/CycleSubsystem.h"

#include "Cycle/CycleConfig.h"
#include "Cycle/CycleExcursionLink.h"
#include "GameInstance/MyGameInstance.h"
#include "Party/PartyManagerSubsystem.h"
#include "World/FlagsSubsystem.h"
#include "Nevergone.h"
#include "World/InventorySubsystem.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameMapsSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"

UCycleSubsystem* UCycleSubsystem::Get(const UObject* Context)
{
	const UWorld* World = Context ? Context->GetWorld() : nullptr;

	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;

	return GameInstance ? GameInstance->GetSubsystem<UCycleSubsystem>() : nullptr;
}

const FCycleNumbers& UCycleSubsystem::GetNumbers() const
{
	return UCycleConfig::Get()->Numbers;
}

// ---------------------------------------------------------------------------
// Campaign
// ---------------------------------------------------------------------------

FString UCycleSubsystem::NameSlot(const FString& Name, int32 Slot)
{
	return Slot <= 0 ? Name : FString::Printf(TEXT("%s_%d"), *Name, Slot + 1);
}

void UCycleSubsystem::SetSlots(const FString& Name)
{
	SlotName = Name;
	Slots.Reset();
	CurrentSlot = INDEX_NONE;
}

const TArray<FCycleSlot>& UCycleSubsystem::GetSlots()
{
	if (!Slots.IsEmpty())
	{
		return Slots;
	}

	const FString IndexName = SlotName + TEXT("_Index");

	const UCycleIndexSaveGame* Index = UGameplayStatics::DoesSaveGameExist(IndexName, 0)
		? Cast<UCycleIndexSaveGame>(UGameplayStatics::LoadGameFromSlot(IndexName, 0)) : nullptr;

	if (Index)
	{
		Slots = Index->Slots;
	}

	Slots.SetNum(SlotCount);

	bool bWrong = false;

	for (int32 Slot = 0; Slot < SlotCount; ++Slot)
	{
		const bool bThere = UGameplayStatics::DoesSaveGameExist(GetSlotName(Slot), 0);

		if (bThere != Slots[Slot].IsFree())
		{
			continue;
		}

		bWrong = true;
		Slots[Slot] = FCycleSlot();

		if (bThere)
		{
			// Known by its file alone, readable or not: it is never written over.
			const UCycleSaveGame* Saved = Cast<UCycleSaveGame>(UGameplayStatics::LoadGameFromSlot(GetSlotName(Slot), 0));

			Slots[Slot].Day = Saved ? FMath::Max(1, Saved->State.Day) : 1;

			for (const FCycleSurvivor& Each : Saved ? Saved->State.Group : TArray<FCycleSurvivor>())
			{
				Slots[Slot].Names.Add(Each.Name);
			}
		}
	}

	if (bWrong)
	{
		SaveIndex();
	}

	return Slots;
}

void UCycleSubsystem::SaveIndex()
{
	UCycleIndexSaveGame* Index = NewObject<UCycleIndexSaveGame>();
	Index->Slots = Slots;

	if (!UGameplayStatics::SaveGameToSlot(Index, SlotName + TEXT("_Index"), 0))
	{
		UE_LOG(LogNevergone, Error, TEXT("[CycleSubsystem] Could not save the list of campaigns of %s"), *SlotName);
	}
}

int32 UCycleSubsystem::GetLatest()
{
	int32 Latest = INDEX_NONE;

	for (int32 Slot = 0; Slot < GetSlots().Num(); ++Slot)
	{
		if (!Slots[Slot].IsFree() && (Latest == INDEX_NONE || Slots[Slot].SavedAt > Slots[Latest].SavedAt))
		{
			Latest = Slot;
		}
	}

	return Latest;
}

bool UCycleSubsystem::IsFull()
{
	return !GetSlots().ContainsByPredicate([](const FCycleSlot& Each) { return Each.IsFree(); });
}

bool UCycleSubsystem::StartNew()
{
	const int32 Free = GetSlots().IndexOfByPredicate([](const FCycleSlot& Each) { return Each.IsFree(); });

	if (Free == INDEX_NONE)
	{
		return false;
	}

	CurrentSlot = Free;
	State = CycleRules::NewCampaign(GetNumbers(), FMath::Rand());
	bActive = true;

	UE_LOG(LogNevergone, Log, TEXT("[CycleSubsystem] New campaign in %s: %d survivors"), *GetSlotName(CurrentSlot), State.Group.Num());

	Save();
	OnChanged.Broadcast();

	return true;
}

bool UCycleSubsystem::Continue(int32 Slot)
{
	const int32 From = Slot == INDEX_NONE ? GetLatest() : Slot;

	const UCycleSaveGame* Saved = GetSlots().IsValidIndex(From) && !Slots[From].IsFree()
		? Cast<UCycleSaveGame>(UGameplayStatics::LoadGameFromSlot(GetSlotName(From), 0)) : nullptr;

	if (!Saved || Saved->Version != UCycleSaveGame::CurrentVersion || Saved->State.Group.IsEmpty())
	{
		UE_LOG(LogNevergone, Warning, TEXT("[CycleSubsystem] No campaign to continue in %s"), *GetSlotName(From));

		return false;
	}

	CurrentSlot = From;
	State = Saved->State;
	bActive = true;

	CycleRules::Mend(State, GetNumbers());

	UE_LOG(LogNevergone, Log, TEXT("[CycleSubsystem] Campaign of %s continues: day %d, %s"), *GetSlotName(From), State.Day, *UEnum::GetValueAsString(State.Phase));

	OnChanged.Broadcast();

	return true;
}

bool UCycleSubsystem::DeleteCampaign(int32 Slot)
{
	if (!GetSlots().IsValidIndex(Slot) || Slots[Slot].IsFree() || (bActive && Slot == CurrentSlot))
	{
		return false;
	}

	UGameplayStatics::DeleteGameInSlot(GetSlotName(Slot), 0);

	Slots[Slot] = FCycleSlot();
	SaveIndex();

	UE_LOG(LogNevergone, Log, TEXT("[CycleSubsystem] Deleted the campaign of %s"), *GetSlotName(Slot));

	return true;
}

void UCycleSubsystem::DeleteAll()
{
	Leave();
	Slots.Reset();

	DeleteAll(SlotName);
}

void UCycleSubsystem::DeleteAll(const FString& Name)
{
	for (int32 Slot = 0; Slot < SlotCount; ++Slot)
	{
		UGameplayStatics::DeleteGameInSlot(NameSlot(Name, Slot), 0);
	}

	UGameplayStatics::DeleteGameInSlot(Name + TEXT("_Index"), 0);
}

void UCycleSubsystem::Leave()
{
	bActive = false;
	State = FCycleState();
	CurrentSlot = INDEX_NONE;

	// Whoever plays without a campaign next has the usual pair of hands.
	if (UInventorySubsystem* Inventory = GetGameInstance()->GetSubsystem<UInventorySubsystem>())
	{
		Inventory->SetExtraStrikes(0);
	}

	OnChanged.Broadcast();
}

void UCycleSubsystem::GoToMenu()
{
	Leave();

	UGameplayStatics::OpenLevel(this, FName(*FPackageName::ObjectPathToPackageName(UGameMapsSettings::GetGameDefaultMap())));
}

void UCycleSubsystem::Travel()
{
	if (!bActive)
	{
		return;
	}

	const UCycleConfig* Config = UCycleConfig::Get();

	const bool bOut = State.Phase == ECyclePhase::Excursion;

	if (bOut)
	{
		// Nobody and nothing of the last excursion goes into this one.
		if (UMyGameInstance* Game = Cast<UMyGameInstance>(GetGameInstance()))
		{
			Game->SetPartyData(FPartyData());
			Game->GetSubsystem<UPartyManagerSubsystem>()->SyncFromGameInstance();
			Game->GetSubsystem<UFlagsSubsystem>()->Reset();
		}

		// Before the level opens: the excursion counts what it starts with.
		CycleExcursionLink::FillInventory(*GetGameInstance()->GetSubsystem<UInventorySubsystem>(), State.Backpack);
	}

	// The shelter is one level with two games in it.
	const FString Options = bOut ? FString() : State.Phase == ECyclePhase::Night
		? TEXT("game=/Script/Nevergone.CycleNightGameMode") : TEXT("game=/Script/Nevergone.CycleShelterGameMode");

	const FString Level = (bOut ? Config->ExcursionLevel : Config->ShelterLevel).GetLongPackageName();

	UE_LOG(LogNevergone, Log, TEXT("[CycleSubsystem] Day %d, %s: opening %s"), State.Day, *UEnum::GetValueAsString(State.Phase), *Level);

	UGameplayStatics::OpenLevel(this, FName(*Level), true, Options);
}

bool UCycleSubsystem::Report(bool bChanged)
{
	if (bChanged)
	{
		OnChanged.Broadcast();
	}

	return bChanged;
}

void UCycleSubsystem::Save()
{
	GetSlots();

	if (!Slots.IsValidIndex(CurrentSlot))
	{
		return;
	}

	if (State.Phase == ECyclePhase::Over)
	{
		UGameplayStatics::DeleteGameInSlot(GetSlotName(CurrentSlot), 0);

		Slots[CurrentSlot] = FCycleSlot();
		SaveIndex();

		UE_LOG(LogNevergone, Log, TEXT("[CycleSubsystem] Everybody is dead: the campaign ended on day %d"), State.Day);

		return;
	}

	UCycleSaveGame* Saved = NewObject<UCycleSaveGame>();
	Saved->State = State;

	if (!UGameplayStatics::SaveGameToSlot(Saved, GetSlotName(CurrentSlot), 0))
	{
		UE_LOG(LogNevergone, Error, TEXT("[CycleSubsystem] Could not save the campaign to %s"), *GetSlotName(CurrentSlot));

		return;
	}

	// After every other, even within one tick of the clock.
	const int32 Latest = GetLatest();
	const FDateTime After = Latest == INDEX_NONE ? FDateTime(0) : Slots[Latest].SavedAt + FTimespan(1);

	FCycleSlot& Slot = Slots[CurrentSlot];
	Slot.Day = State.Day;
	Slot.SavedAt = FMath::Max(FDateTime::Now(), After);
	Slot.Names.Reset();

	for (const FCycleSurvivor& Each : State.Group)
	{
		Slot.Names.Add(Each.Name);
	}

	SaveIndex();
}

// ---------------------------------------------------------------------------
// Changes
// ---------------------------------------------------------------------------

bool UCycleSubsystem::SetTask(int32 Survivor, ECycleTask Task)
{
	return Report(bActive && CycleRules::SetTask(State, Survivor, Task, GetNumbers()));
}

bool UCycleSubsystem::Send(int32 Survivor, FName Place)
{
	return Report(bActive && CycleRules::Send(State, Survivor, Place, GetNumbers()));
}

bool UCycleSubsystem::Control(int32 Survivor)
{
	return Report(bActive && CycleRules::Control(State, Survivor, GetNumbers()));
}

bool UCycleSubsystem::Pack(FName Item)
{
	return Report(bActive && CycleRules::Pack(State, Item, GetNumbers()));
}

bool UCycleSubsystem::Unpack(FName Item)
{
	return Report(bActive && CycleRules::Unpack(State, Item));
}

bool UCycleSubsystem::Mount(FName Point, ECycleMount Kind, int32 Uses)
{
	return Report(bActive && CycleRules::Mount(State, Point, Kind, Uses, GetNumbers()));
}

bool UCycleSubsystem::Unmount(FName Point, int32 FullUses)
{
	return Report(bActive && CycleRules::Unmount(State, Point, FullUses, GetNumbers()));
}

bool UCycleSubsystem::ToggleShotgun(int32 Survivor)
{
	return Report(bActive && CycleRules::ToggleShotgun(State, Survivor));
}

bool UCycleSubsystem::ToggleSafeguard(int32 Survivor)
{
	return Report(bActive && CycleRules::ToggleSafeguard(State, Survivor, GetNumbers()));
}

bool UCycleSubsystem::SetPost(int32 Survivor, FName Post)
{
	return Report(bActive && CycleRules::SetPost(State, Survivor, Post));
}

bool UCycleSubsystem::StartDay()
{
	if (!bActive || !CycleRules::StartDay(State, GetNumbers()))
	{
		return false;
	}

	Save();

	return Report(true);
}

bool UCycleSubsystem::StartNight()
{
	if (!bActive || !CycleRules::StartNight(State))
	{
		return false;
	}

	Save();

	return Report(true);
}

bool UCycleSubsystem::FinishExcursion(const FCycleExcursionResult& Result)
{
	if (!bActive || !CycleRules::ApplyExcursion(State, Result, GetNumbers()))
	{
		return false;
	}

	Save();

	return Report(true);
}

bool UCycleSubsystem::FinishNight(const FCycleNightResult& Result)
{
	if (!bActive || !CycleRules::ApplyNight(State, Result, GetNumbers()))
	{
		return false;
	}

	Save();

	return Report(true);
}
