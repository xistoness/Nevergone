// Copyright Xyzto Works

#include "Cycle/CycleTypes.h"

const FName CycleItems::Material(TEXT("Material"));
const FName CycleItems::Shells(TEXT("Shells"));
const FName CycleItems::Medicine(TEXT("Medicine"));
const FName CycleItems::Food(TEXT("Food"));
const FName CycleItems::Safeguard(TEXT("Safeguard"));
const FName CycleItems::Shotgun(TEXT("Shotgun"));

int32 FCycleStock::Get(FName Id) const
{
	const FCycleItem* Item = Items.FindByPredicate([Id](const FCycleItem& Each) { return Each.Id == Id; });

	return Item ? Item->Count : 0;
}

void FCycleStock::Add(FName Id, int32 Count, const TArray<int32>& Wear)
{
	if (Id.IsNone() || Count <= 0)
	{
		return;
	}

	FCycleItem* Item = Items.FindByPredicate([Id](const FCycleItem& Each) { return Each.Id == Id; });

	if (!Item)
	{
		Item = &Items.AddDefaulted_GetRef();
		Item->Id = Id;
	}

	Item->Count += Count;
	Item->Wear.Append(Wear);
	Item->Wear.Sort(TGreater<int32>());
	Item->Wear.SetNum(FMath::Min(Item->Wear.Num(), Item->Count));
}

FCycleItem FCycleStock::Take(FName Id, int32 Count)
{
	FCycleItem Out;
	Out.Id = Id;

	const int32 Index = Items.IndexOfByPredicate([Id](const FCycleItem& Each) { return Each.Id == Id; });

	if (Index == INDEX_NONE || Count <= 0)
	{
		return Out;
	}

	FCycleItem& Item = Items[Index];

	Out.Count = FMath::Min(Count, Item.Count);

	const int32 Worn = FMath::Min(Out.Count, Item.Wear.Num());

	Out.Wear.Append(Item.Wear.GetData(), Worn);
	Item.Wear.RemoveAt(0, Worn);
	Item.Count -= Out.Count;

	if (Item.Count == 0)
	{
		Items.RemoveAt(Index);
	}

	return Out;
}

void FCycleStock::AddAll(const FCycleStock& Other)
{
	for (const FCycleItem& Item : Other.Items)
	{
		Add(Item.Id, Item.Count, Item.Wear);
	}
}

FCycleStock FCycleStock::Without(const FCycleStock& Other) const
{
	FCycleStock Rest = *this;

	for (const FCycleItem& Item : Other.Items)
	{
		Rest.Take(Item.Id, FMath::Min(Item.Count, Rest.Get(Item.Id)));
	}

	return Rest;
}

const FCycleSurvivor* FCycleState::Find(int32 Id) const
{
	return Group.FindByPredicate([Id](const FCycleSurvivor& Each) { return Each.Id == Id; });
}

FCycleSurvivor* FCycleState::Find(int32 Id)
{
	return Group.FindByPredicate([Id](const FCycleSurvivor& Each) { return Each.Id == Id; });
}

const FCycleSurvivor* FCycleState::FindLeaver() const
{
	return Controlled != 0 ? Find(Controlled) : nullptr;
}

const FCycleSurvivor* FCycleState::FindAt(FName Place) const
{
	return Group.FindByPredicate([Place](const FCycleSurvivor& Each) { return Each.Task == ECycleTask::Leave && Each.Place == Place; });
}

const FCycleBuilding* FCycleState::FindBuilding(FName Place) const
{
	return Buildings.FindByPredicate([Place](const FCycleBuilding& Each) { return Each.Place == Place; });
}

FCycleBuilding& FCycleState::OpenBuilding(FName Place)
{
	if (FCycleBuilding* Found = Buildings.FindByPredicate([Place](const FCycleBuilding& Each) { return Each.Place == Place; }))
	{
		return *Found;
	}

	FCycleBuilding& New = Buildings.AddDefaulted_GetRef();
	New.Place = Place;

	return New;
}

bool FCycleState::HasBody(FName Place) const
{
	const FCycleBuilding* Building = FindBuilding(Place);

	return Building && !Building->Bodies.IsEmpty();
}

const FCycleMounted* FCycleState::FindMounted(FName Point) const
{
	return Mounted.FindByPredicate([Point](const FCycleMounted& Each) { return Each.Point == Point; });
}
