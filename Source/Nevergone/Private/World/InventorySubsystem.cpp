// Copyright Xyzto Works

#include "World/InventorySubsystem.h"
#include "Data/ItemDefinition.h"
#include "Types/ItemWearRules.h"
#include "GameInstance/MyGameInstance.h"
#include "Characters/CharacterBase.h"
#include "ActorComponents/UnitStatsComponent.h"
#include "Level/WorldItemActor.h"
#include "Algo/Sort.h"

// ---------------------------------------------------------------------------
// Lifecycle
// ---------------------------------------------------------------------------

void UInventorySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    UE_LOG(LogTemp, Log, TEXT("[InventorySubsystem] Initialized."));
}

void UInventorySubsystem::Deinitialize()
{
    Super::Deinitialize();
}

// ---------------------------------------------------------------------------
// AddItem
// ---------------------------------------------------------------------------

EInventoryResult UInventorySubsystem::AddItem(UItemDefinition* ItemDef, int32 Quantity)
{
    return AddWornItem(ItemDef, Quantity, {});
}

EInventoryResult UInventorySubsystem::AddWornItem(UItemDefinition* ItemDef, int32 Quantity, const TArray<int32>& Wear)
{
    if (!ItemDef || Quantity <= 0)
    {
        UE_LOG(LogTemp, Warning, TEXT("[InventorySubsystem] AddItem: Invalid parameters."));
        return EInventoryResult::FailedNotFound;
    }

    // Weight check: would adding Quantity units exceed MaxWeight?
    const float AddedWeight = ItemDef->WeightPerUnit * Quantity;
    if (GetCurrentWeight() + AddedWeight > GetMaxWeight())
    {
        UE_LOG(LogTemp, Log, TEXT("[InventorySubsystem] AddItem: Overweight — cannot add %s x%d."),
            *ItemDef->DisplayName.ToString(), Quantity);
        return EInventoryResult::FailedOverweight;
    }

    // Try to merge into existing stacks first, from the first matching slot.
    int32 Remaining = Quantity;
    TArray<int32> WearLeft = Wear;
    for (FInventoryEntry& Entry : RuntimeInventory)
    {
        if (Remaining <= 0) break;

        UItemDefinition* Loaded = Entry.Definition.LoadSynchronous();
        if (Loaded != ItemDef) continue;

        const int32 Space = ItemDef->MaxStackSize - Entry.Quantity;
        if (Space <= 0) continue;

        const int32 Merge = FMath::Min(Space, Remaining);
        Entry.Quantity += Merge;
        ItemWearRules::Give(Entry.Wear, ItemWearRules::Take(WearLeft, Merge));
        Remaining      -= Merge;
    }

    // Open new slots for anything that didn't fit into existing stacks.
    while (Remaining > 0)
    {
        if (RuntimeInventory.Num() >= MaxInventorySlots)
        {
            UE_LOG(LogTemp, Log, TEXT("[InventorySubsystem] AddItem: Inventory full — %d units of %s not added."),
                Remaining, *ItemDef->DisplayName.ToString());
            return EInventoryResult::FailedInventoryFull;
        }

        FInventoryEntry NewEntry;
        NewEntry.Definition        = ItemDef;
        NewEntry.Quantity          = FMath::Min(Remaining, ItemDef->MaxStackSize);
        NewEntry.AcquiredTimestamp = FDateTime::UtcNow();
        ItemWearRules::Give(NewEntry.Wear, ItemWearRules::Take(WearLeft, NewEntry.Quantity));
        RuntimeInventory.Add(NewEntry);
        Remaining -= NewEntry.Quantity;
    }

    UE_LOG(LogTemp, Log, TEXT("[InventorySubsystem] AddItem: Added %s x%d. Total slots: %d."),
        *ItemDef->DisplayName.ToString(), Quantity, RuntimeInventory.Num());

    ApplySort();
    BroadcastWeight();
    OnInventoryChanged.Broadcast();
    return EInventoryResult::Success;
}

// ---------------------------------------------------------------------------
// RemoveItem
// ---------------------------------------------------------------------------

EInventoryResult UInventorySubsystem::RemoveItem(UItemDefinition* ItemDef, int32 Quantity)
{
    TArray<int32> Wear;
    return TakeItem(ItemDef, Quantity, Wear);
}

EInventoryResult UInventorySubsystem::TakeItem(UItemDefinition* ItemDef, int32 Quantity, TArray<int32>& OutWear)
{
    if (!ItemDef || Quantity <= 0) return EInventoryResult::FailedNotFound;

    int32 Remaining = Quantity;
    for (int32 i = RuntimeInventory.Num() - 1; i >= 0 && Remaining > 0; --i)
    {
        UItemDefinition* Loaded = RuntimeInventory[i].Definition.LoadSynchronous();
        if (Loaded != ItemDef) continue;

        const int32 Take = FMath::Min(RuntimeInventory[i].Quantity, Remaining);
        RuntimeInventory[i].Quantity -= Take;
        ItemWearRules::Give(OutWear, ItemWearRules::Take(RuntimeInventory[i].Wear, Take));
        Remaining -= Take;

        if (RuntimeInventory[i].Quantity <= 0)
        {
            RuntimeInventory.RemoveAt(i);
        }
    }

    if (Remaining == Quantity)
    {
        UE_LOG(LogTemp, Warning, TEXT("[InventorySubsystem] RemoveItem: %s not found in inventory."),
            *ItemDef->DisplayName.ToString());
        return EInventoryResult::FailedNotFound;
    }

    UE_LOG(LogTemp, Log, TEXT("[InventorySubsystem] RemoveItem: Removed %s x%d."),
        *ItemDef->DisplayName.ToString(), Quantity - Remaining);

    BroadcastWeight();
    OnInventoryChanged.Broadcast();
    return EInventoryResult::Success;
}

// ---------------------------------------------------------------------------
// Wear
// ---------------------------------------------------------------------------

int32 UInventorySubsystem::FindMostWornIndex(const FGameplayTag& Tag) const
{
    int32 Best = INDEX_NONE;
    float BestWorn = -1.f;

    for (int32 i = 0; i < RuntimeInventory.Num(); ++i)
    {
        const UItemDefinition* Def = RuntimeInventory[i].Definition.LoadSynchronous();
        if (!Def || !Def->ItemTags.HasTag(Tag)) continue;

        const float Worn = ItemWearRules::GetWornFraction(RuntimeInventory[i].Wear, Def->StrikesToBreak + ExtraStrikes);
        if (Worn > BestWorn)
        {
            Best = i;
            BestWorn = Worn;
        }
    }

    return Best;
}

UItemDefinition* UInventorySubsystem::FindMostWorn(const FGameplayTag& Tag) const
{
    const int32 Index = FindMostWornIndex(Tag);
    return Index == INDEX_NONE ? nullptr : RuntimeInventory[Index].Definition.LoadSynchronous();
}

UItemDefinition* UInventorySubsystem::WearMostWorn(const FGameplayTag& Tag, int32& OutStrikesLeft)
{
    const int32 Index = FindMostWornIndex(Tag);
    if (Index == INDEX_NONE) return nullptr;

    UItemDefinition* Def = RuntimeInventory[Index].Definition.LoadSynchronous();
    if (ItemWearRules::Strike(RuntimeInventory[Index].Wear, Def->StrikesToBreak + ExtraStrikes, OutStrikesLeft))
    {
        RemoveUnitAt(Index);
    }
    else
    {
        OnInventoryChanged.Broadcast();
    }
    return Def;
}

UItemDefinition* UInventorySubsystem::RemoveMostWorn(const FGameplayTag& Tag)
{
    const int32 Index = FindMostWornIndex(Tag);
    if (Index == INDEX_NONE) return nullptr;

    UItemDefinition* Def = RuntimeInventory[Index].Definition.LoadSynchronous();
    ItemWearRules::Take(RuntimeInventory[Index].Wear, 1);
    RemoveUnitAt(Index);
    return Def;
}

void UInventorySubsystem::RemoveUnitAt(int32 Index)
{
    if (--RuntimeInventory[Index].Quantity <= 0)
    {
        RuntimeInventory.RemoveAt(Index);
    }
    BroadcastWeight();
    OnInventoryChanged.Broadcast();
}

TMap<TObjectPtr<UItemDefinition>, TArray<int32>> UInventorySubsystem::GetAllWear() const
{
    TMap<TObjectPtr<UItemDefinition>, TArray<int32>> Wear;
    for (const FInventoryEntry& Entry : RuntimeInventory)
    {
        if (!Entry.Wear.IsEmpty())
        {
            ItemWearRules::Give(Wear.FindOrAdd(Entry.Definition.LoadSynchronous()), Entry.Wear);
        }
    }
    return Wear;
}

void UInventorySubsystem::SetAllWear(const TMap<TObjectPtr<UItemDefinition>, TArray<int32>>& Wear)
{
    TMap<TObjectPtr<UItemDefinition>, TArray<int32>> Left = Wear;
    for (FInventoryEntry& Entry : RuntimeInventory)
    {
        Entry.Wear.Reset();
        if (TArray<int32>* Units = Left.Find(Entry.Definition.LoadSynchronous()))
        {
            ItemWearRules::Give(Entry.Wear, ItemWearRules::Take(*Units, Entry.Quantity));
        }
    }
    OnInventoryChanged.Broadcast();
}

// ---------------------------------------------------------------------------
// EquipItem
// ---------------------------------------------------------------------------

EInventoryResult UInventorySubsystem::EquipItem(UItemDefinition* ItemDef)
{
    if (!ItemDef) return EInventoryResult::FailedNotFound;

    if (ItemDef->Category != EItemCategory::Equipment)
    {
        UE_LOG(LogTemp, Warning, TEXT("[InventorySubsystem] EquipItem: %s is not an equipment item."),
            *ItemDef->DisplayName.ToString());
        return EInventoryResult::FailedWrongCategory;
    }

    if (ItemDef->EquipmentSlot == EEquipmentSlot::None)
    {
        UE_LOG(LogTemp, Warning, TEXT("[InventorySubsystem] EquipItem: %s has no equipment slot set."),
            *ItemDef->DisplayName.ToString());
        return EInventoryResult::FailedWrongCategory;
    }

    // Verify the item is currently in the inventory.
    if (!HasItem(ItemDef))
    {
        UE_LOG(LogTemp, Warning, TEXT("[InventorySubsystem] EquipItem: %s not in inventory."),
            *ItemDef->DisplayName.ToString());
        return EInventoryResult::FailedNotFound;
    }

    const EEquipmentSlot TargetSlot = ItemDef->EquipmentSlot;

    // Swap: if the slot is already occupied, return the old item to inventory.
    TSoftObjectPtr<UItemDefinition> CurrentlyEquipped = Loadout.GetSlot(TargetSlot);
    if (!CurrentlyEquipped.IsNull())
    {
        UItemDefinition* OldItem = CurrentlyEquipped.LoadSynchronous();
        if (OldItem)
        {
            // Return old item to inventory — bypass weight check since we're also
            // removing the new item's weight simultaneously.
            FInventoryEntry ReturnEntry;
            ReturnEntry.Definition        = OldItem;
            ReturnEntry.Quantity          = 1;
            ReturnEntry.AcquiredTimestamp = FDateTime::UtcNow();
            RuntimeInventory.Add(ReturnEntry);

            UE_LOG(LogTemp, Log, TEXT("[InventorySubsystem] EquipItem: Swapped out %s from slot %d."),
                *OldItem->DisplayName.ToString(), (int32)TargetSlot);
        }
    }

    // Remove new item from inventory (weight exits the pool).
    RemoveItem(ItemDef, 1);

    // Write new item into the loadout slot.
    Loadout.SetSlot(TargetSlot, ItemDef);

    UE_LOG(LogTemp, Log, TEXT("[InventorySubsystem] EquipItem: %s in slot %d."),
        *ItemDef->DisplayName.ToString(), (int32)TargetSlot);

    OnInventoryChanged.Broadcast();
    return EInventoryResult::Success;
}

// ---------------------------------------------------------------------------
// UnequipItem
// ---------------------------------------------------------------------------

EInventoryResult UInventorySubsystem::UnequipItem(EEquipmentSlot Slot)
{
    TSoftObjectPtr<UItemDefinition> Equipped = Loadout.GetSlot(Slot);
    if (Equipped.IsNull()) return EInventoryResult::FailedNotFound;

    UItemDefinition* ItemDef = Equipped.LoadSynchronous();
    if (!ItemDef) return EInventoryResult::FailedNotFound;

    // Weight check: returning this item to inventory must not overflow.
    const float ReturnWeight = ItemDef->WeightPerUnit;
    if (GetCurrentWeight() + ReturnWeight > GetMaxWeight())
    {
        UE_LOG(LogTemp, Log, TEXT("[InventorySubsystem] UnequipItem: Cannot unequip %s — would exceed max weight."),
            *ItemDef->DisplayName.ToString());
        return EInventoryResult::FailedOverweight;
    }

    // Clear the slot first to avoid counting its weight twice during AddItem.
    Loadout.SetSlot(Slot, nullptr);

    // Return item to inventory.
    AddItem(ItemDef, 1);

    UE_LOG(LogTemp, Log, TEXT("[InventorySubsystem] UnequipItem: %s back in the inventory."),
        *ItemDef->DisplayName.ToString());

    OnInventoryChanged.Broadcast();
    return EInventoryResult::Success;
}

// ---------------------------------------------------------------------------
// EquipConsumable / UnequipConsumable
// ---------------------------------------------------------------------------

int32 UInventorySubsystem::FindFreeQuickSlot() const
{
    for (int32 Slot = 0; Slot < Loadout.QuickItems.Num(); ++Slot)
    {
        if (Loadout.QuickItems[Slot].IsNull())
        {
            return Slot;
        }
    }

    return INDEX_NONE;
}

bool UInventorySubsystem::CanEquip(const UItemDefinition* ItemDef) const
{
    return ItemDef && ((ItemDef->Category == EItemCategory::Equipment && ItemDef->EquipmentSlot != EEquipmentSlot::None)
        || (ItemDef->IsQuickItem() && FindFreeQuickSlot() != INDEX_NONE));
}

EInventoryResult UInventorySubsystem::EquipConsumable(int32 SlotIndex, UItemDefinition* ItemDef)
{
    if (!ItemDef || SlotIndex < 0 || SlotIndex >= 4) return EInventoryResult::FailedNotFound;

    if (!ItemDef->IsQuickItem())
    {
        UE_LOG(LogTemp, Warning, TEXT("[InventorySubsystem] EquipConsumable: %s is not a consumable."),
            *ItemDef->DisplayName.ToString());
        return EInventoryResult::FailedWrongCategory;
    }

    if (!Loadout.QuickItems[SlotIndex].IsNull())
    {
        UE_LOG(LogTemp, Log, TEXT("[InventorySubsystem] EquipConsumable: Slot %d already occupied. Unequip first."), SlotIndex);
        return EInventoryResult::FailedSlotOccupied;
    }

    if (!HasItem(ItemDef)) return EInventoryResult::FailedNotFound;

    TArray<int32> Wear;
    TakeItem(ItemDef, 1, Wear);
    Loadout.QuickItems[SlotIndex] = ItemDef;
    Loadout.QuickItemWear[SlotIndex] = Wear.IsEmpty() ? 0 : Wear[0];

    UE_LOG(LogTemp, Log, TEXT("[InventorySubsystem] EquipConsumable: %s in slot %d."),
        *ItemDef->DisplayName.ToString(), SlotIndex);

    OnInventoryChanged.Broadcast();
    return EInventoryResult::Success;
}

EInventoryResult UInventorySubsystem::UnequipConsumable(int32 SlotIndex)
{
    if (SlotIndex < 0 || SlotIndex >= 4) return EInventoryResult::FailedNotFound;

    TSoftObjectPtr<UItemDefinition> Consumable = Loadout.QuickItems[SlotIndex];
    if (Consumable.IsNull()) return EInventoryResult::FailedNotFound;

    UItemDefinition* ItemDef = Consumable.LoadSynchronous();
    Loadout.QuickItems[SlotIndex] = nullptr;

    if (ItemDef) AddWornItem(ItemDef, 1, { Loadout.QuickItemWear[SlotIndex] });
    Loadout.QuickItemWear[SlotIndex] = 0;

    UE_LOG(LogTemp, Log, TEXT("[InventorySubsystem] UnequipConsumable: Returned slot %d."), SlotIndex);

    OnInventoryChanged.Broadcast();
    return EInventoryResult::Success;
}

// ---------------------------------------------------------------------------
// DropItem
// ---------------------------------------------------------------------------

EInventoryResult UInventorySubsystem::DropItem(UItemDefinition* ItemDef, const FVector& SpawnLocation)
{
    if (!ItemDef) return EInventoryResult::FailedNotFound;

    if (ItemDef->bIsKeyItem)
    {
        UE_LOG(LogTemp, Log, TEXT("[InventorySubsystem] DropItem: %s is a key item and cannot be dropped."),
            *ItemDef->DisplayName.ToString());
        return EInventoryResult::FailedKeyItem;
    }

    TArray<int32> Wear;
    EInventoryResult RemoveResult = TakeItem(ItemDef, 1, Wear);
    if (RemoveResult != EInventoryResult::Success) return RemoveResult;

    SpawnWorldItem(ItemDef, SpawnLocation, FRotator::ZeroRotator, Wear.IsEmpty() ? 0 : Wear[0]);

    return EInventoryResult::Success;
}

AWorldItemActor* UInventorySubsystem::SpawnWorldItem(UItemDefinition* ItemDef, const FVector& Location,
    const FRotator& Rotation, int32 Wear)
{
    if (!ItemDef) return nullptr;

    UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
    if (!World) return nullptr;

    // Use ItemDefinition::WorldActorClass (the BP subclass with mesh assigned).
    // If not set, fall back to the base C++ class — actor will be invisible.
    TSubclassOf<AWorldItemActor> SpawnClass = nullptr;
    if (!ItemDef->WorldActorClass.IsNull())
    {
        SpawnClass = ItemDef->WorldActorClass.LoadSynchronous();
    }
    if (!SpawnClass)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("[InventorySubsystem] SpawnWorldItem: '%s' has no WorldActorClass set — spawning base C++ class (no mesh). Assign WorldActorClass on the ItemDefinition DataAsset."),
            *ItemDef->DisplayName.ToString());
        SpawnClass = AWorldItemActor::StaticClass();
    }

    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

    AWorldItemActor* Spawned = World->SpawnActor<AWorldItemActor>(SpawnClass, Location, Rotation, Params);

    if (Spawned)
    {
        Spawned->InitializeAsDroppedItem(ItemDef, Wear);
        UE_LOG(LogTemp, Log, TEXT("[InventorySubsystem] SpawnWorldItem: spawned '%s' (%s) at %s."),
            *ItemDef->DisplayName.ToString(), *GetNameSafe(SpawnClass), *Location.ToString());
    }

    return Spawned;
}

// ---------------------------------------------------------------------------
// Weight
// ---------------------------------------------------------------------------

float UInventorySubsystem::GetMaxWeight() const
{
    // Of whoever is out; the average survivor while there is no body yet.
    const APlayerController* Player = GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController() : nullptr;
    const ACharacterBase* Survivor = Player ? Cast<ACharacterBase>(Player->GetPawn()) : nullptr;

    const FUnitAttributes Attributes = Survivor ? Survivor->GetUnitStats()->Attributes : FUnitAttributes();

    return 10.f + 5.f * Attributes.Strength;
}

float UInventorySubsystem::GetCurrentWeight() const
{
    float Total = 0.f;
    for (const FInventoryEntry& Entry : RuntimeInventory)
    {
        const UItemDefinition* Def = Entry.Definition.Get();
        if (Def) Total += Def->WeightPerUnit * Entry.Quantity;
    }
    return Total;
}

bool UInventorySubsystem::IsOverweight() const
{
    return GetCurrentWeight() > GetMaxWeight();
}

// ---------------------------------------------------------------------------
// Sort
// ---------------------------------------------------------------------------

void UInventorySubsystem::SetSortLayers(const TArray<FInventorySortLayer>& NewLayers)
{
    // Clamp to maximum allowed layers.
    SortLayers = NewLayers;
    if (SortLayers.Num() > MaxSortLayers) SortLayers.SetNum(MaxSortLayers);

    ApplySort();
    OnInventoryChanged.Broadcast();
    UE_LOG(LogTemp, Log, TEXT("[InventorySubsystem] Sort layers updated — %d layers active."), SortLayers.Num());
}

void UInventorySubsystem::ApplySort()
{
    if (SortLayers.IsEmpty()) return;

    // Stable multi-key sort: apply layers from last to first so that the first
    // layer ultimately dominates (each stable pass preserves previous order for ties).
    for (int32 LayerIdx = SortLayers.Num() - 1; LayerIdx >= 0; --LayerIdx)
    {
        const FInventorySortLayer& Layer = SortLayers[LayerIdx];
        if (Layer.Field == EInventorySortField::None) continue;

        const bool bAscending = (Layer.Order == EInventorySortOrder::Ascending);

        // StableSort preserves relative order of equal elements — critical for
        // multi-layer sorting to work correctly.
        Algo::StableSort(RuntimeInventory, [this, &Layer, bAscending]
            (const FInventoryEntry& A, const FInventoryEntry& B)
        {
            const int32 Cmp = CompareEntries(A, B, Layer.Field);
            return bAscending ? Cmp < 0 : Cmp > 0;
        });
    }
}

int32 UInventorySubsystem::CompareEntries(const FInventoryEntry& A, const FInventoryEntry& B, EInventorySortField Field) const
{
    const UItemDefinition* DefA = A.Definition.Get();
    const UItemDefinition* DefB = B.Definition.Get();

    // Null entries always sort to the end regardless of direction.
    if (!DefA && !DefB) return 0;
    if (!DefA) return 1;
    if (!DefB) return -1;

    switch (Field)
    {
    case EInventorySortField::Name:
        return DefA->DisplayName.CompareTo(DefB->DisplayName);

    case EInventorySortField::Category:
        return (int32)DefA->Category - (int32)DefB->Category;

    case EInventorySortField::DateAdded:
        if (A.AcquiredTimestamp < B.AcquiredTimestamp) return -1;
        if (A.AcquiredTimestamp > B.AcquiredTimestamp) return  1;
        return 0;

    case EInventorySortField::Weight:
        {
            const float WeightA = DefA->WeightPerUnit * A.Quantity;
            const float WeightB = DefB->WeightPerUnit * B.Quantity;
            if (WeightA < WeightB) return -1;
            if (WeightA > WeightB) return  1;
            return 0;
        }

    default:
        return 0;
    }
}

// ---------------------------------------------------------------------------
// Read access helpers
// ---------------------------------------------------------------------------

const FInventoryEntry* UInventorySubsystem::FindEntry(const UItemDefinition* ItemDef) const
{
    return RuntimeInventory.FindByPredicate([ItemDef](const FInventoryEntry& E)
    {
        return E.Definition.Get() == ItemDef;
    });
}

bool UInventorySubsystem::HasItem(UItemDefinition* ItemDef) const
{
    return FindEntry(ItemDef) != nullptr;
}

// ---------------------------------------------------------------------------
// IItemSource implementation
//
// All methods here are called from UItemContainerSubsystem::TransferItem.
// Stack-merging logic mirrors AddItem; the key difference is that
// ReceiveTransfer ignores the weight ceiling (see header comment).
// ---------------------------------------------------------------------------

bool UInventorySubsystem::HasItem(const UItemDefinition* ItemDef, int32 Quantity) const
{
    if (!ItemDef || Quantity <= 0) return false;

    int32 Total = 0;
    for (const FInventoryEntry& Entry : RuntimeInventory)
    {
        if (Entry.Definition.Get() == ItemDef)
        {
            Total += Entry.Quantity;
            if (Total >= Quantity) return true;
        }
    }
    return false;
}

bool UInventorySubsystem::CanAcceptItem(const UItemDefinition* ItemDef, int32 Quantity) const
{
    if (!ItemDef || Quantity <= 0) return false;

    int32 Remaining       = Quantity;
    const int32 MaxStack  = FMath::Max(1, ItemDef->MaxStackSize);

    // Pass 1: room in existing stacks.
    for (const FInventoryEntry& Entry : RuntimeInventory)
    {
        if (Entry.Definition.Get() != ItemDef) continue;
        const int32 Room = MaxStack - Entry.Quantity;
        if (Room > 0)
        {
            Remaining -= FMath::Min(Room, Remaining);
            if (Remaining <= 0) return true;
        }
    }

    // Pass 2: open new slots.
    int32 FreeSlots = MaxInventorySlots - RuntimeInventory.Num();
    while (Remaining > 0 && FreeSlots > 0)
    {
        Remaining -= FMath::Min(MaxStack, Remaining);
        --FreeSlots;
    }
    return Remaining <= 0;
}

EInventoryResult UInventorySubsystem::ReceiveTransfer(UItemDefinition* ItemDef, int32 Quantity, const TArray<int32>& Wear)
{
    if (!ItemDef || Quantity <= 0) return EInventoryResult::FailedNotFound;

    // Stack-merge first, then open slots — same logic as AddItem but without
    // the weight gate. Allowing overweight here is intentional: the player
    // transferring from a chest can choose to overload.
    int32 Remaining       = Quantity;
    TArray<int32> WearLeft = Wear;
    const int32 MaxStack  = FMath::Max(1, ItemDef->MaxStackSize);

    for (FInventoryEntry& Entry : RuntimeInventory)
    {
        if (Remaining <= 0) break;
        if (Entry.Definition.LoadSynchronous() != ItemDef) continue;
        const int32 Room = MaxStack - Entry.Quantity;
        if (Room <= 0) continue;
        const int32 Take = FMath::Min(Room, Remaining);
        Entry.Quantity += Take;
        ItemWearRules::Give(Entry.Wear, ItemWearRules::Take(WearLeft, Take));
        Remaining      -= Take;
    }

    while (Remaining > 0)
    {
        if (RuntimeInventory.Num() >= MaxInventorySlots)
        {
            UE_LOG(LogTemp, Log,
                TEXT("[InventorySubsystem] ReceiveTransfer: full — %d unit(s) of '%s' rejected."),
                Remaining, *ItemDef->DisplayName.ToString());
            return EInventoryResult::FailedInventoryFull;
        }
        FInventoryEntry NewEntry;
        NewEntry.Definition        = ItemDef;
        NewEntry.Quantity          = FMath::Min(Remaining, MaxStack);
        NewEntry.AcquiredTimestamp = FDateTime::UtcNow();
        ItemWearRules::Give(NewEntry.Wear, ItemWearRules::Take(WearLeft, NewEntry.Quantity));
        RuntimeInventory.Add(NewEntry);
        Remaining -= NewEntry.Quantity;
    }

    UE_LOG(LogTemp, Log, TEXT("[InventorySubsystem] ReceiveTransfer: '%s' x%d accepted (slots=%d)."),
        *ItemDef->DisplayName.ToString(), Quantity, RuntimeInventory.Num());

    ApplySort();
    BroadcastWeight();
    OnInventoryChanged.Broadcast();
    return EInventoryResult::Success;
}

EInventoryResult UInventorySubsystem::ProvideTransfer(UItemDefinition* ItemDef, int32 Quantity, TArray<int32>& OutWear)
{
    // Outgoing transfer reuses the existing weight-aware RemoveItem.
    return TakeItem(ItemDef, Quantity, OutWear);
}

FText UInventorySubsystem::GetSourceDisplayName() const
{
    return NSLOCTEXT("Inventory", "PlayerInventoryLabel", "Inventory");
}

void UInventorySubsystem::ClearLoadout()
{
    Loadout = FEquipmentLoadout();
    OnInventoryChanged.Broadcast();
}

// ---------------------------------------------------------------------------
// Private helpers
// ---------------------------------------------------------------------------

void UInventorySubsystem::BroadcastWeight()
{
    OnWeightChanged.Broadcast(GetCurrentWeight());
}

UMyGameInstance* UInventorySubsystem::GetGameInstance() const
{
    return Cast<UMyGameInstance>(GetOuter());
}
