// Copyright Xyzto Works

#include "Cycle/CycleSubsystem.h"

#include "Building/BuildingConfig.h"
#include "Building/BuildingPlanner.h"
#include "Cycle/CycleConfig.h"
#include "Cycle/CycleExcursionLink.h"
#include "GameInstance/MyGameInstance.h"
#include "World/FlagsSubsystem.h"
#include "Data/ItemDefinition.h"
#include "Nevergone.h"
#include "World/InventorySubsystem.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameMapsSettings.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "PlatformFeatures.h"
#include "SaveGameSystem.h"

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

namespace
{
	FString GetFile(const FString& SlotName)
	{
		return FPaths::ProjectSavedDir() / TEXT("SaveGames") / SlotName + TEXT(".sav");
	}
}

void UCycleSubsystem::SetSlots(const FString& Name)
{
	SlotName = Name;
	Slots.Reset();
	LastNumber = 0;
	bListed = false;
	CurrentSlot = INDEX_NONE;
}

TSet<int32> UCycleSubsystem::FindOnDisk(const FString& Name)
{
	TSet<int32> Found;
	TArray<FString> Files;

	if (ISaveGameSystem* System = IPlatformFeaturesModule::Get().GetSaveGameSystem())
	{
		System->GetSaveGameNames(Files, 0);
	}

	for (const FString& File : Files)
	{
		FString Number;

		const int32 Slot = File.Equals(Name, ESearchCase::IgnoreCase) ? 0
			: File.Split(Name + TEXT("_"), nullptr, &Number) ? FCString::Atoi(*Number) - 1 : INDEX_NONE;

		// Only what NameSlot would have written: the list itself is not one.
		if (Slot >= 0 && File.Equals(NameSlot(Name, Slot), ESearchCase::IgnoreCase))
		{
			Found.Add(Slot);
		}
	}

	return Found;
}

const TArray<FCycleSlot>& UCycleSubsystem::GetSlots()
{
	if (bListed)
	{
		return Slots;
	}

	bListed = true;

	const FString IndexName = SlotName + TEXT("_Index");

	const UCycleIndexSaveGame* Index = UGameplayStatics::DoesSaveGameExist(IndexName, 0)
		? Cast<UCycleIndexSaveGame>(UGameplayStatics::LoadGameFromSlot(IndexName, 0)) : nullptr;

	if (Index)
	{
		Slots = Index->Slots;
		LastNumber = Index->LastNumber;
	}

	const TSet<int32> OnDisk = FindOnDisk(SlotName);

	for (const int32 Slot : OnDisk)
	{
		Slots.SetNum(FMath::Max(Slots.Num(), Slot + 1));
	}

	bool bWrong = false;

	for (int32 Slot = 0; Slot < Slots.Num(); ++Slot)
	{
		const bool bThere = OnDisk.Contains(Slot);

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

			// The file's own date, in the clock the others are in: the one played
			// last is still the one that continues.
			Slots[Slot].Number = Saved ? Saved->Number : 0;
			Slots[Slot].SavedAt = IFileManager::Get().GetTimeStamp(*GetFile(GetSlotName(Slot)))
				+ (FDateTime::Now() - FDateTime::UtcNow());

			for (const FCycleSurvivor& Each : Saved ? Saved->State.Group : TArray<FCycleSurvivor>())
			{
				Slots[Slot].Names.Add(Each.Name);
			}
		}
	}

	if (NumberSlots() || bWrong)
	{
		SaveIndex();
	}

	return Slots;
}

bool UCycleSubsystem::NumberSlots()
{
	TArray<int32> Without;

	for (int32 Slot = 0; Slot < Slots.Num(); ++Slot)
	{
		LastNumber = FMath::Max(LastNumber, Slots[Slot].Number);

		if (!Slots[Slot].IsFree() && Slots[Slot].Number == 0)
		{
			Without.Add(Slot);
		}
	}

	// Its file began with it: what is saved later goes in the same one.
	Without.StableSort([this](int32 A, int32 B)
	{
		return IFileManager::Get().GetStatData(*GetFile(GetSlotName(A))).CreationTime < IFileManager::Get().GetStatData(*GetFile(GetSlotName(B))).CreationTime;
	});

	for (const int32 Slot : Without)
	{
		Slots[Slot].Number = ++LastNumber;
	}

	return !Without.IsEmpty();
}

void UCycleSubsystem::SaveIndex()
{
	UCycleIndexSaveGame* Index = NewObject<UCycleIndexSaveGame>();
	Index->Slots = Slots;
	Index->LastNumber = LastNumber;

	if (!UGameplayStatics::SaveGameToSlot(Index, SlotName + TEXT("_Index"), 0))
	{
		UE_LOG(LogNevergone, Error, TEXT("[CycleSubsystem] Could not save the list of campaigns of %s"), *SlotName);
	}
}

int32 UCycleSubsystem::GetLatest()
{
	const TArray<int32> Listed = GetByLatest();

	return Listed.IsEmpty() ? INDEX_NONE : Listed[0];
}

TArray<int32> UCycleSubsystem::GetByLatest()
{
	TArray<int32> Listed;

	for (int32 Slot = 0; Slot < GetSlots().Num(); ++Slot)
	{
		if (!Slots[Slot].IsFree())
		{
			Listed.Add(Slot);
		}
	}

	Listed.StableSort([this](int32 A, int32 B) { return Slots[A].SavedAt > Slots[B].SavedAt; });

	return Listed;
}

void UCycleSubsystem::StartNew()
{
	CurrentSlot = 0;

	// The disk has the last word on what is free.
	while ((GetSlots().IsValidIndex(CurrentSlot) && !Slots[CurrentSlot].IsFree()) || UGameplayStatics::DoesSaveGameExist(GetSlotName(CurrentSlot), 0))
	{
		++CurrentSlot;
	}

	Slots.SetNum(FMath::Max(Slots.Num(), CurrentSlot + 1));
	Slots[CurrentSlot].Number = ++LastNumber;

	State = CycleRules::NewCampaign(GetNumbers(), FMath::Rand());
	bActive = true;

	UE_LOG(LogNevergone, Log, TEXT("[CycleSubsystem] New campaign in %s: %d survivors"), *GetSlotName(CurrentSlot), State.Group.Num());

	Save();
	OnChanged.Broadcast();
}

bool UCycleSubsystem::Continue(int32 Slot)
{
	const int32 From = Slot == INDEX_NONE ? GetLatest() : Slot;

	const UCycleSaveGame* Saved = GetSlots().IsValidIndex(From) && !Slots[From].IsFree()
		? Cast<UCycleSaveGame>(UGameplayStatics::LoadGameFromSlot(GetSlotName(From), 0)) : nullptr;

	if (!Saved || Saved->Version < 1 || Saved->Version > UCycleSaveGame::CurrentVersion || Saved->State.Group.IsEmpty())
	{
		UE_LOG(LogNevergone, Warning, TEXT("[CycleSubsystem] No campaign to continue in %s"), *GetSlotName(From));

		return false;
	}

	CurrentSlot = From;
	State = Saved->State;
	bActive = true;

	CycleRules::Upgrade(State);
	CycleRules::Mend(State, GetNumbers());

	// Of a campaign from when what is thrown was taken home.
	TArray<FCycleStock*> Stocks = { &State.Stock, &State.Backpack };

	for (FCycleOuting& Each : State.Outings)
	{
		Stocks.Add(&Each.Found);
	}

	for (FCycleBuilding& Each : State.Buildings)
	{
		for (FCycleBody& Body : Each.Bodies)
		{
			Stocks.Add(&Body.Items);
		}
	}

	for (FCycleStock* Each : Stocks)
	{
		Each->Items.RemoveAll([](const FCycleItem& Item)
		{
			const UItemDefinition* Definition = UCycleConfig::Get()->FindItem(Item.Id);

			return Definition && Definition->IsThrowable();
		});
	}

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
	LastNumber = 0;
	bListed = false;

	DeleteAll(SlotName);
}

void UCycleSubsystem::DeleteAll(const FString& Name)
{
	for (const int32 Slot : FindOnDisk(Name))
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
		// A campaign saved before buildings were drawn.
		DrawBuilding();

		// What was said in the last excursion is not remembered in this one.
		GetGameInstance()->GetSubsystem<UFlagsSubsystem>()->Reset();

		// Before the level opens: the excursion counts what it starts with.
		CycleExcursionLink::FillInventory(*GetGameInstance()->GetSubsystem<UInventorySubsystem>(), State.Backpack);
	}

	// The shelter is one level with two games in it.
	const FString Options = bOut ? FString() : State.Phase == ECyclePhase::Night
		? TEXT("game=/Script/Nevergone.CycleNightGameMode") : TEXT("game=/Script/Nevergone.CycleShelterGameMode");

	const FString Level = (bOut ? Config->ExcursionLevel : Config->ShelterLevel).GetLongPackageName();

	UE_LOG(LogNevergone, Log, TEXT("[CycleSubsystem] Day %d, %s: opening %s"), State.Day, *UEnum::GetValueAsString(State.Phase), *Level);

	FLevelTransitionContext Context;
	Context.Picture = bOut ? TEXT("Backpack") : TEXT("Item_ID_Hammer");

	CastChecked<UMyGameInstance>(GetGameInstance())->RequestLevelChange(FName(*Level), Context, Options);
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
	Saved->Number = Slots[CurrentSlot].Number;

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

bool UCycleSubsystem::ChangeWeapon(int32 Survivor)
{
	return Report(bActive && CycleRules::ChangeWeapon(State, Survivor));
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

	// Before the save: whoever continues from here finds the same one.
	DrawBuilding();

	Save();

	return Report(true);
}

void UCycleSubsystem::DrawBuilding()
{
	const FCycleSurvivor* Who = State.Phase == ECyclePhase::Excursion ? State.FindLeaver() : nullptr;
	const FCyclePlace* Place = Who ? CycleRules::FindPlace(Who->Place, GetNumbers()) : nullptr;
	const FCycleBuilding* Before = Place ? State.FindBuilding(Place->Id) : nullptr;

	// One where somebody died without the player has nothing but the body.
	const UBuildingConfig* Buildings = Place && !(Before && !Before->Plan.IsEmpty()) ? UBuildingConfig::Get() : nullptr;

	if (!Buildings)
	{
		return;
	}

	FBuildingOrder Order;
	Order.Version = Buildings->Places.FindRef(Place->Id);
	Order.Seed = CycleRules::GetBuildingSeed(State, Place->Id);
	Order.Zombies = Place->Zombies;
	Order.Crates = GetNumbers().Crates.Num();

	State.OpenBuilding(Place->Id).Plan = BuildingPlanner::Plan(*Buildings, Order).Pack();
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
