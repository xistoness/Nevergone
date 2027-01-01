// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "ItemTypes.generated.h"

class UItemDefinition;

// ---------------------------------------------------------------------------
// EItemCategory
//
// Broad classification for items. Drives inventory filter grouping and UI
// icon badges. Consumable = goes in the quick slots; KeyItem = never droppable.
// ---------------------------------------------------------------------------
UENUM(BlueprintType)
enum class EItemCategory : uint8
{
    Equipment   UMETA(DisplayName = "Equipment"),
    Consumable  UMETA(DisplayName = "Consumable"),
    Material    UMETA(DisplayName = "Material"),
    KeyItem     UMETA(DisplayName = "Key Item"),
};

// ---------------------------------------------------------------------------
// EEquipmentSlot
//
// Identifies which of the four equipment slots a piece of gear occupies.
// Gear that nobody wears. Here only while WBP_Inventory and WBP_EquipmentSlot
// refer to it.
// ---------------------------------------------------------------------------
UENUM(BlueprintType)
enum class EEquipmentSlot : uint8
{
    None        UMETA(DisplayName = "None"),
    Armor       UMETA(DisplayName = "Armor"),
    Weapon      UMETA(DisplayName = "Weapon"),
    Necklace    UMETA(DisplayName = "Necklace"),
    Belt        UMETA(DisplayName = "Belt"),
};

// ---------------------------------------------------------------------------
// EInventorySortField
//
// Determines which property is used as the primary sort key for one sort layer.
// Multiple layers are stacked in order; ties in layer N fall through to layer N+1.
// ---------------------------------------------------------------------------
UENUM(BlueprintType)
enum class EInventorySortField : uint8
{
    None        UMETA(DisplayName = "None"),
    Name        UMETA(DisplayName = "Name (A→Z)"),
    Category    UMETA(DisplayName = "Category"),
    DateAdded   UMETA(DisplayName = "Date Added"),
    Weight      UMETA(DisplayName = "Weight"),
};

// ---------------------------------------------------------------------------
// EInventorySortOrder
//
// Direction applied to a single EInventorySortField layer.
// Ascending = A→Z / low→high / oldest→newest.
// ---------------------------------------------------------------------------
UENUM(BlueprintType)
enum class EInventorySortOrder : uint8
{
    Ascending   UMETA(DisplayName = "Ascending"),
    Descending  UMETA(DisplayName = "Descending"),
};

// ---------------------------------------------------------------------------
// FInventorySortLayer
//
// One level in a multi-layered sort stack.
// The inventory sorts by Layers[0] first; ties break by Layers[1], and so on.
// Saved to disk so the player's preferred sort order persists across sessions.
// ---------------------------------------------------------------------------
USTRUCT(BlueprintType)
struct FInventorySortLayer
{
    GENERATED_BODY()

    UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite)
    EInventorySortField Field = EInventorySortField::None;

    UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite)
    EInventorySortOrder Order = EInventorySortOrder::Ascending;
};

// ---------------------------------------------------------------------------
// FInventoryEntry
//
// Runtime record for one stack of items in the inventory.
// Uses a soft pointer so the DataAsset is not loaded until accessed.
// AcquiredTimestamp drives the "Date Added" sort field.
// ---------------------------------------------------------------------------
USTRUCT(BlueprintType)
struct FInventoryEntry
{
    GENERATED_BODY()

    // Soft pointer to the DataAsset that describes this item type.
    // Resolved lazily via LoadSynchronous() when the item needs to be inspected.
    UPROPERTY(SaveGame, BlueprintReadWrite)
    TSoftObjectPtr<UItemDefinition> Definition;

    // Number of items in this stack. Always >= 1 and <= UItemDefinition::MaxStackSize.
    UPROPERTY(SaveGame, BlueprintReadWrite)
    int32 Quantity = 1;

    // UTC timestamp recorded when the item first entered the inventory.
    // Used for DateAdded sort ordering.
    UPROPERTY(SaveGame, BlueprintReadWrite)
    FDateTime AcquiredTimestamp;

    // Strikes taken by each worn unit of the stack, highest first. Units not
    // listed are new. Kept by ItemWearRules.
    UPROPERTY(SaveGame)
    TArray<int32> Wear;

    bool IsValid() const { return !Definition.IsNull() && Quantity > 0; }
};

// ---------------------------------------------------------------------------
// FEquipmentLoadout
//
// What the survivor has at hand: four quick slots, null when empty. Items moved
// into one are removed from the inventory. Nobody wears gear: its four fields
// are there only while WBP_Inventory refers to them.
// ---------------------------------------------------------------------------
USTRUCT(BlueprintType)
struct FEquipmentLoadout
{
    GENERATED_BODY()

    UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Equipment")
    TSoftObjectPtr<UItemDefinition> Armor;

    UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Equipment")
    TSoftObjectPtr<UItemDefinition> Weapon;

    UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Equipment")
    TSoftObjectPtr<UItemDefinition> Necklace;

    UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Equipment")
    TSoftObjectPtr<UItemDefinition> Belt;

    // Always four.
    UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Equipment")
    TArray<TSoftObjectPtr<UItemDefinition>> QuickItems;

    // Wear of the unit in each of those slots (ItemWearRules).
    UPROPERTY(SaveGame)
    TArray<int32> QuickItemWear;

    FEquipmentLoadout()
    {
        QuickItems.SetNum(4);
        QuickItemWear.SetNumZeroed(4);
    }
};
