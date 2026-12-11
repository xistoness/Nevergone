// Copyright Xyzto Works

#include "Widgets/InventoryContextMenuWidget.h"
#include "Widgets/InventoryWidget.h"
#include "Data/ItemDefinition.h"
#include "Types/MenuNavigationRules.h"

void UInventoryContextMenuWidget::Configure(const FInventoryEntry& Entry, bool bInCanEquip, bool bInCanUse, bool bInCanDrop)
{
    CurrentEntry  = Entry;
    bCanEquip     = bInCanEquip;
    bCanUse       = bInCanUse;
    bCanDrop      = bInCanDrop;

    const UItemDefinition* Def = Entry.Definition.Get();
    bIsConsumable = Def && Def->Category == EItemCategory::Consumable;

    BP_OnConfigured(Entry, bCanEquip, bCanUse, bCanDrop);

    // Same order the buttons are shown in; the highlight starts on the first.
    Options.Reset();
    if (bCanEquip) Options.Add(EInventoryContextOption::Equip);
    if (bCanUse)   Options.Add(EInventoryContextOption::Use);
    if (bCanDrop)  Options.Add(EInventoryContextOption::Drop);

    HighlightIndex = Options.IsEmpty() ? INDEX_NONE : 0;
    BP_OnHighlightChanged(GetHighlightedOption(), HighlightIndex);

    UE_LOG(LogTemp, Log, TEXT("[InventoryContextMenuWidget] Configured for '%s' — Equip=%d Use=%d Drop=%d Consumable=%d."),
        Def ? *Def->DisplayName.ToString() : TEXT("empty"),
        bCanEquip, bCanUse, bCanDrop, bIsConsumable);
}

void UInventoryContextMenuWidget::OnEquipPressed()
{
    if (!OwnerInventoryWidget)
    {
        UE_LOG(LogTemp, Warning, TEXT("[InventoryContextMenuWidget] OnEquipPressed: OwnerInventoryWidget is null. Call SetOwnerInventoryWidget() after CreateWidget."));
        return;
    }

    // Gear items equip directly. Consumables wait for the BP slot-picker to call
    // OnEquipConsumableToSlot() with the chosen slot index.
    if (!bIsConsumable)
    {
        OwnerInventoryWidget->OnContextMenuEquip();
    }
}

void UInventoryContextMenuWidget::OnEquipConsumableToSlot(int32 SlotIndex)
{
    if (OwnerInventoryWidget)
    {
        OwnerInventoryWidget->OnContextMenuEquipConsumable(SlotIndex);
    }
}

void UInventoryContextMenuWidget::OnUsePressed()
{
    if (OwnerInventoryWidget)
    {
        OwnerInventoryWidget->OnContextMenuUse();
    }
}

void UInventoryContextMenuWidget::OnDropPressed()
{
    if (OwnerInventoryWidget)
    {
        OwnerInventoryWidget->OnContextMenuDrop();
    }
}

void UInventoryContextMenuWidget::OnCancelPressed()
{
    if (OwnerInventoryWidget)
    {
        OwnerInventoryWidget->OnContextMenuCancel();
    }
}

// ---------------------------------------------------------------------------
// Gamepad highlight
// ---------------------------------------------------------------------------

void UInventoryContextMenuWidget::MoveHighlight(int32 Delta)
{
    const int32 NewIndex = MenuNavigationRules::MoveHighlight(HighlightIndex, Delta, Options.Num());
    if (NewIndex == HighlightIndex) return;

    HighlightIndex = NewIndex;
    BP_OnHighlightChanged(GetHighlightedOption(), HighlightIndex);
}

void UInventoryContextMenuWidget::ConfirmHighlighted()
{
    const EInventoryContextOption Option = GetHighlightedOption();

    UE_LOG(LogTemp, Verbose, TEXT("[InventoryContextMenuWidget] Confirmed option %s (index %d)."),
        *UEnum::GetValueAsString(Option), HighlightIndex);

    switch (Option)
    {
    case EInventoryContextOption::Equip:
        // A consumable waits for the BP slot-picker, which the gamepad does not drive.
        if (bIsConsumable)
        {
            UE_LOG(LogTemp, Verbose, TEXT("[InventoryContextMenuWidget] Equip on a consumable needs the slot-picker; ignored."));
            return;
        }
        OnEquipPressed();
        break;
    case EInventoryContextOption::Use:
        OnUsePressed();
        break;
    case EInventoryContextOption::Drop:
        OnDropPressed();
        break;
    default:
        // No option shown: nothing to run, Cancel closes the menu.
        break;
    }
}

EInventoryContextOption UInventoryContextMenuWidget::GetHighlightedOption() const
{
    return Options.IsValidIndex(HighlightIndex) ? Options[HighlightIndex] : EInventoryContextOption::None;
}
