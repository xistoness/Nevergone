// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Types/ItemTypes.h"
#include "InventoryContextMenuWidget.generated.h"

class UInventoryWidget;

// ---------------------------------------------------------------------------
// EInventoryContextOption
//
// The options the context menu can show, in display order.
// None is reported when the menu has no option to highlight.
// ---------------------------------------------------------------------------
UENUM(BlueprintType)
enum class EInventoryContextOption : uint8
{
    None   UMETA(DisplayName = "None"),
    Equip  UMETA(DisplayName = "Equip"),
    Drop   UMETA(DisplayName = "Drop"),
};

// ---------------------------------------------------------------------------
// UInventoryContextMenuWidget
//
// The popup menu shown when the player clicks an inventory item slot.
// Buttons shown: Equip, Drop — each conditionally visible.
//
// OwnerInventoryWidget must be set by UInventoryWidget immediately after
// creating this widget (via CreateWidget<>). GetTypedOuter is NOT used here
// because in UMG the widget outer is UWidgetTree, not the parent UserWidget.
//
// BP subclass responsibilities:
//   - Bind UButton::OnClicked to each On* method below.
//   - Implement BP_OnConfigured to show/hide buttons and update item labels.
//   - For consumables, show a slot-picker sub-panel and call OnEquipConsumableToSlot().
//   - Implement BP_OnHighlightChanged to show the gamepad highlight (display only).
//
// Gamepad: UInventoryWidget forwards Up/Down to MoveHighlight and Confirm to
// ConfirmHighlighted, which runs the same callback as the button's click.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API UInventoryContextMenuWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    // Must be called by UInventoryWidget right after CreateWidget<>.
    // All button callbacks route through this reference.
    UFUNCTION(BlueprintCallable, Category = "Inventory|ContextMenu")
    void SetOwnerInventoryWidget(UInventoryWidget* Owner) { OwnerInventoryWidget = Owner;};

    // Configures the menu for the given inventory entry.
    // bCanEquip/Drop control which buttons BP should show.
    UFUNCTION(BlueprintCallable, Category = "Inventory|ContextMenu")
    void Configure(const FInventoryEntry& Entry, bool bCanEquip, bool bCanDrop);

    // -----------------------------------------------------------------------
    // Button callbacks — bind in BP subclass via UButton::OnClicked
    // -----------------------------------------------------------------------

    UFUNCTION(BlueprintCallable, Category = "Inventory|ContextMenu")
    void OnEquipPressed();

    // Called when the player chooses which consumable slot to assign the item to.
    UFUNCTION(BlueprintCallable, Category = "Inventory|ContextMenu")
    void OnEquipConsumableToSlot(int32 SlotIndex);

    UFUNCTION(BlueprintCallable, Category = "Inventory|ContextMenu")
    void OnDropPressed();

    UFUNCTION(BlueprintCallable, Category = "Inventory|ContextMenu")
    void OnCancelPressed();

    // -----------------------------------------------------------------------
    // Gamepad highlight — driven by UInventoryWidget
    // -----------------------------------------------------------------------

    // Moves the highlight by Delta over the shown options, stopping at the ends.
    void MoveHighlight(int32 Delta);

    // Runs the highlighted option through the same path as its button click.
    void ConfirmHighlighted();

    UFUNCTION(BlueprintPure, Category = "Inventory|ContextMenu")
    EInventoryContextOption GetHighlightedOption() const;

    // -----------------------------------------------------------------------
    // Read access for BP — drives button visibility
    // -----------------------------------------------------------------------

    UFUNCTION(BlueprintPure, Category = "Inventory|ContextMenu")
    bool GetCanEquip()     const { return bCanEquip; }

    UFUNCTION(BlueprintPure, Category = "Inventory|ContextMenu")
    bool GetCanDrop()      const { return bCanDrop; }

    // True when the pending item is a consumable — BP should show the slot-picker.
    UFUNCTION(BlueprintPure, Category = "Inventory|ContextMenu")
    bool GetIsConsumable() const { return bIsConsumable; }

protected:

    // Keeps the whole menu on the screen: from the first row it would open past the top.
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

    // Called after Configure() — BP updates button visibility and item info labels.
    UFUNCTION(BlueprintImplementableEvent, Category = "Inventory|ContextMenu")
    void BP_OnConfigured(const FInventoryEntry& Entry, bool bEquip, bool bDrop);

    // Called after Configure() and on each highlight move. Index counts only the
    // shown options; Option is None (Index INDEX_NONE) when the menu has none.
    UFUNCTION(BlueprintImplementableEvent, Category = "Inventory|ContextMenu")
    void BP_OnHighlightChanged(EInventoryContextOption Option, int32 Index);

private:

    // What to do with it, or which slot to put it in. The WBP lays the two one
    // over the other and, when it shows the second, leaves the first.
    void ShowOnePicker();

    // Direct reference to the owning InventoryWidget.
    // Set via SetOwnerInventoryWidget(); never resolved via outer chain.
    UPROPERTY()
    UInventoryWidget* OwnerInventoryWidget = nullptr;

    FInventoryEntry CurrentEntry;
    bool bCanEquip     = false;
    bool bCanDrop      = false;
    bool bIsConsumable = false;

    // Shown options in display order, rebuilt by Configure().
    TArray<EInventoryContextOption> Options;
    int32 HighlightIndex = INDEX_NONE;

    int32 TicksToSettle = 0;
};
