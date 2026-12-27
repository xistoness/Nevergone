// Copyright Xyzto Works

#include "Cycle/CycleExcursionLink.h"

#include "ActorComponents/UnitStatsComponent.h"
#include "Characters/CharacterBase.h"
#include "Cycle/CycleConfig.h"
#include "Cycle/CycleSubsystem.h"
#include "Data/ItemDefinition.h"
#include "Data/LootTable.h"
#include "Nevergone.h"
#include "World/InventorySubsystem.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"

#define LOCTEXT_NAMESPACE "Cycle"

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
}

bool CycleExcursionLink::IsOut(const UObject* Context)
{
	return FindCampaign(Context) != nullptr;
}

void CycleExcursionLink::FillInventory(UInventorySubsystem& Inventory, const FCycleStock& Backpack)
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
	Stats->Attributes.Knowledge = Scale(Who->Intelligence);
	Stats->Attributes.Technique = Scale(Who->Skill);

	UE_LOG(LogNevergone, Log, TEXT("[CycleExcursionLink] %s goes out as %s, Strength %d"), *Who->Name, *GetNameSafe(&Body), Stats->Attributes.Strength);
}

ULootTable* CycleExcursionLink::FindLoot(const UObject* Context)
{
	return IsOut(Context) ? UCycleConfig::Get()->Loot.LoadSynchronous() : nullptr;
}

FExcursionResult CycleExcursionLink::Describe(const UObject* Context, const FExcursionResult& Result)
{
	const UCycleSubsystem* Cycle = FindCampaign(Context);
	const FCycleSurvivor* Who = Cycle ? Cycle->GetState().FindLeaver() : nullptr;

	if (!Who)
	{
		return Result;
	}

	FExcursionResult Told = Result;

	Told.SurvivorName = FText::AsCultureInvariant(Who->Name);
	Told.RescuedSurvivors.Reset();

	int32 Free = Cycle->GetNumbers().GroupLimit - Cycle->GetState().Group.Num();

	for (const FCycleRescued& Each : ReadRescued(Cycle->GetState(), Result))
	{
		const FText Name = FText::AsCultureInvariant(Each.Name);

		Told.RescuedSurvivors.Add(Free-- > 0 ? FText::Format(LOCTEXT("RescuedJoins", "{0} joins the group"), Name)
			: FText::Format(LOCTEXT("RescuedNoRoom", "{0} does not join: the shelter is full"), Name));
	}

	return Told;
}

FCycleExcursionResult CycleExcursionLink::ReadResult(const FCycleState& State, const FExcursionResult& Result, const UInventorySubsystem& Inventory)
{
	FCycleExcursionResult Read;

	Read.bDied = Result.Condition == EExcursionSurvivorCondition::Dead;
	Read.bBitten = Result.Condition == EExcursionSurvivorCondition::Infected;
	Read.Rescued = ReadRescued(State, Result);

	for (const FInventoryEntry& Entry : Inventory.GetInventory())
	{
		const UItemDefinition* Definition = Entry.Definition.LoadSynchronous();

		// What opens a door of that building opens none at home.
		if (Definition && Definition->Category != EItemCategory::KeyItem)
		{
			Read.Brought.Add(UCycleConfig::Get()->GetItemId(Definition), Entry.Quantity, Entry.Wear);
		}
	}

	return Read;
}

bool CycleExcursionLink::Finish(const UObject* Context, const FExcursionResult& Result)
{
	UCycleSubsystem* Cycle = FindCampaign(Context);
	UInventorySubsystem* Inventory = Cycle ? Cycle->GetGameInstance()->GetSubsystem<UInventorySubsystem>() : nullptr;

	if (!Inventory)
	{
		return false;
	}

	Cycle->FinishExcursion(ReadResult(Cycle->GetState(), Result, *Inventory));

	FillInventory(*Inventory, FCycleStock());

	Cycle->Travel();

	return true;
}

#undef LOCTEXT_NAMESPACE
