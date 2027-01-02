// Copyright Xyzto Works

#include "Cycle/CycleExcursionLink.h"

#include "ActorComponents/ExplorationModeComponent.h"
#include "ActorComponents/UnitStatsComponent.h"
#include "Characters/CharacterBase.h"
#include "Cycle/CycleConfig.h"
#include "Cycle/CycleNightLink.h"
#include "Cycle/CyclePlaceSubsystem.h"
#include "Cycle/CycleSubsystem.h"
#include "Data/ItemDefinition.h"
#include "Data/LootTable.h"
#include "Nevergone.h"
#include "Night/NightConfig.h"
#include "World/InventorySubsystem.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

namespace
{
	UCycleSubsystem* FindCampaign(const UObject* Context)
	{
		UCycleSubsystem* Cycle = UCycleSubsystem::Get(Context);

		return Cycle && Cycle->IsActive() && Cycle->GetState().Phase == ECyclePhase::Excursion ? Cycle : nullptr;
	}

	TArray<FCycleRescued> ReadRescued(const FCycleState& State, const FExcursionResult& Result)
	{
		TArray<FString> Asked;

		for (const FText& Name : Result.RescuedSurvivors)
		{
			Asked.Add(Name.ToString());
		}

		return CycleRules::MakeRescued(State, Asked);
	}

	// What opens a door of that building opens none at home, and what is thrown
	// is picked up where it is needed.
	bool GoesHome(const UItemDefinition& Item)
	{
		return Item.Category != EItemCategory::KeyItem && !Item.IsThrowable();
	}

	void EmptyInventory(UInventorySubsystem& Inventory)
	{
		TMap<UItemDefinition*, int32> Before;

		for (const FInventoryEntry& Entry : Inventory.GetInventory())
		{
			Before.FindOrAdd(Entry.Definition.LoadSynchronous()) += Entry.Quantity;
		}

		for (const TPair<UItemDefinition*, int32>& Each : Before)
		{
			Inventory.RemoveItem(Each.Key, Each.Value);
		}
	}
}

bool CycleExcursionLink::IsOut(const UObject* Context)
{
	return FindCampaign(Context) != nullptr;
}

void CycleExcursionLink::FillInventory(UInventorySubsystem& Inventory, const FCycleStock& Backpack)
{
	EmptyInventory(Inventory);

	// Of whoever went out last. The next one brings their own.
	Inventory.SetExtraStrikes(0);

	Inventory.ClearLoadout();

	for (const FCycleItem& Item : Backpack.Items)
	{
		UItemDefinition* Definition = UCycleConfig::Get()->FindItem(Item.Id);

		if (!Definition || Inventory.AddWornItem(Definition, Item.Count, Item.Wear) != EInventoryResult::Success)
		{
			UE_LOG(LogNevergone, Error, TEXT("[CycleExcursionLink] Could not pack %s x%d"), *Item.Id.ToString(), Item.Count);
		}
	}
}

void CycleExcursionLink::ApplySurvivor(ACharacterBase& Body)
{
	const UCycleSubsystem* Cycle = FindCampaign(&Body);
	const FCycleSurvivor* Who = Cycle ? Cycle->GetState().FindLeaver() : nullptr;
	UUnitStatsComponent* Stats = Body.GetUnitStats();

	if (!Who || !Stats)
	{
		return;
	}

	const auto Scale = [Cycle](int32 Attribute) { return FMath::RoundToInt32(Attribute * Cycle->GetNumbers().ExcursionAttributeScale); };

	Stats->Attributes.Strength = Scale(Who->Strength);
	Stats->Attributes.Dexterity = Scale(Who->Dexterity);
	Stats->Attributes.Intelligence = Scale(Who->Intelligence);
	Stats->Attributes.Skill = Scale(Who->Skill);
	Stats->Attributes.Resistance = Scale(Who->Resistance);

	const FExcursionAptitude Aptitude = CycleRules::GetAptitude(*Who, Cycle->GetNumbers());

	if (UExplorationModeComponent* Exploration = Body.FindComponentByClass<UExplorationModeComponent>())
	{
		Exploration->SetMaxStamina(CycleRules::GetStamina(Who->Resistance, Cycle->GetNumbers()));
		Exploration->SetAptitude(Aptitude);
	}

	if (UInventorySubsystem* Inventory = Cycle->GetGameInstance()->GetSubsystem<UInventorySubsystem>())
	{
		Inventory->SetExtraStrikes(Aptitude.ExtraStrikes);
	}

	UE_LOG(LogNevergone, Log, TEXT("[CycleExcursionLink] %s goes out as %s: Strength %d, steps x%.2f, confirmed in x%.2f, doors x%.2f, %d more strikes, Skill %d"),
		*Who->Name, *GetNameSafe(&Body), Stats->Attributes.Strength, Aptitude.StepLoudness, Aptitude.SightConfirm, Aptitude.DoorLoudness, Aptitude.ExtraStrikes, Aptitude.Skill);
}

FWeaponHandling CycleExcursionLink::GetHandling(const UObject* Context)
{
	const UCycleSubsystem* Cycle = FindCampaign(Context);
	const FCycleSurvivor* Who = Cycle ? Cycle->GetState().FindLeaver() : nullptr;
	const UNightConfig* Night = UNightConfig::DefaultAsset().LoadSynchronous();

	if (!Who || !Night)
	{
		return FWeaponHandling();
	}

	const FNightPerson Person = CycleNightLink::MakePerson(*Who, Cycle->GetNumbers(), *Night);

	return { Person.Spec.ReloadSpeed, Person.Spec.RecoilScale };
}

bool CycleExcursionLink::IsInfected(const UObject* Context)
{
	const UCycleSubsystem* Cycle = FindCampaign(Context);
	const FCycleSurvivor* Who = Cycle ? Cycle->GetState().FindLeaver() : nullptr;

	return Who && Who->bInfected;
}

ULootTable* CycleExcursionLink::FindLoot(const UObject* Context)
{
	return IsOut(Context) ? UCycleConfig::Get()->Loot.LoadSynchronous() : nullptr;
}

float CycleExcursionLink::GetFindScale(const UObject* Context, bool bRare)
{
	const UCycleSubsystem* Cycle = FindCampaign(Context);
	const FCycleSurvivor* Who = Cycle ? Cycle->GetState().FindLeaver() : nullptr;

	return Who ? CycleRules::GetFindScale(Who->Intelligence, bRare, Cycle->GetNumbers()) : 1.0f;
}

FExcursionResult CycleExcursionLink::Describe(const UObject* Context, const FExcursionResult& Result)
{
	const UCycleSubsystem* Cycle = FindCampaign(Context);
	const FCycleSurvivor* Who = Cycle ? Cycle->GetState().FindLeaver() : nullptr;

	FExcursionResult Told = Result;

	Told.ItemsFound.RemoveAll([](const FExcursionItemCount& Each) { return Each.Item && !GoesHome(*Each.Item); });

	if (!Who)
	{
		return Told;
	}

	Told.SurvivorName = FText::AsCultureInvariant(Who->Name);
	Told.RescuedSurvivors.Reset();

	// Whether there is room is told at home: it depends on who else came back.
	for (const FCycleRescued& Each : ReadRescued(Cycle->GetState(), Result))
	{
		Told.RescuedSurvivors.Add(FText::AsCultureInvariant(Each.Name));
	}

	return Told;
}

FCycleExcursionResult CycleExcursionLink::ReadResult(const FCycleState& State, const FExcursionResult& Result, const UInventorySubsystem& Inventory)
{
	FCycleExcursionResult Read;

	Read.bDied = Result.Condition == EExcursionSurvivorCondition::Dead;
	Read.bBitten = Result.Condition == EExcursionSurvivorCondition::Infected;
	Read.Rescued = ReadRescued(State, Result);

	const auto Bring = [&Read](const UItemDefinition* Definition, int32 Count, const TArray<int32>& Wear)
	{
		if (Definition && GoesHome(*Definition))
		{
			Read.Brought.Add(UCycleConfig::Get()->GetItemId(Definition), Count, Wear);
		}
	};

	for (const FInventoryEntry& Entry : Inventory.GetInventory())
	{
		Bring(Entry.Definition.LoadSynchronous(), Entry.Quantity, Entry.Wear);
	}

	// And what was at hand, in a quick slot.
	const FEquipmentLoadout& Loadout = Inventory.GetLoadout();

	for (int32 Slot = 0; Slot < Loadout.QuickItems.Num(); ++Slot)
	{
		Bring(Loadout.QuickItems[Slot].LoadSynchronous(), 1, { Loadout.QuickItemWear[Slot] });
	}

	return Read;
}

void CycleExcursionLink::Finish(const UObject* Context, const FExcursionResult& Result)
{
	UCycleSubsystem* Cycle = FindCampaign(Context);
	UInventorySubsystem* Inventory = Cycle ? Cycle->GetGameInstance()->GetSubsystem<UInventorySubsystem>() : nullptr;

	if (!Inventory)
	{
		return;
	}

	FCycleExcursionResult Read = ReadResult(Cycle->GetState(), Result, *Inventory);

	const UWorld* World = Context->GetWorld();
	const APlayerController* Player = World->GetFirstPlayerController();
	const UCyclePlaceSubsystem* Place = World->GetSubsystem<UCyclePlaceSubsystem>();

	if (Read.bDied && Place && Player && Player->GetPawn())
	{
		Place->Keep(*Player->GetPawn(), Read);
	}

	Cycle->FinishExcursion(Read);

	FillInventory(*Inventory, FCycleStock());
}

bool CycleExcursionLink::GoHome(const UObject* Context)
{
	UCycleSubsystem* Cycle = UCycleSubsystem::Get(Context);

	if (!Cycle || !Cycle->IsActive() || Cycle->GetState().Phase == ECyclePhase::Excursion)
	{
		return false;
	}

	Cycle->Travel();

	return true;
}
