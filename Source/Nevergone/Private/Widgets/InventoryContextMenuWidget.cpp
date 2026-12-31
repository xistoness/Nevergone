// Copyright Xyzto Works

#include "Widgets/InventoryContextMenuWidget.h"
#include "Widgets/InventoryWidget.h"
#include "Data/ItemDefinition.h"
#include "Types/MenuNavigationRules.h"

#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/PanelWidget.h"

void UInventoryContextMenuWidget::Configure(const FInventoryEntry& Entry, bool bInCanEquip, bool bInCanDrop)
{
    CurrentEntry  = Entry;
    bCanEquip     = bInCanEquip;
    bCanDrop      = bInCanDrop;

    const UItemDefinition* Def = Entry.Definition.Get();
    bIsConsumable = Def && Def->Category == EItemCategory::Consumable;

    BP_OnConfigured(Entry, bCanEquip, bCanDrop);

    // Same order the buttons are shown in; the highlight starts on the first.
    Options.Reset();
    if (bCanEquip) Options.Add(EInventoryContextOption::Equip);
    if (bCanDrop)  Options.Add(EInventoryContextOption::Drop);

    HighlightIndex = Options.IsEmpty() ? INDEX_NONE : 0;
    BP_OnHighlightChanged(GetHighlightedOption(), HighlightIndex);

    UE_LOG(LogTemp, Log, TEXT("[InventoryContextMenuWidget] Configured for '%s' — Equip=%d Drop=%d Consumable=%d."),
        Def ? *Def->DisplayName.ToString() : TEXT("empty"),
        bCanEquip, bCanDrop, bIsConsumable);
}

void UInventoryContextMenuWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    constexpr double Margin = 8.0;

    const FGeometry Screen = UWidgetLayoutLibrary::GetViewportWidgetGeometry(this);

    // The canvas the menu is laid out on says nothing of its size: its buttons do.
    FBox2D Menu(ForceInit);

    WidgetTree->ForEachWidget([&](UWidget* Widget)
    {
        const FGeometry& Each = Widget->GetCachedGeometry();
        if (!Widget->IsA<UButton>() || !Widget->IsRendered() || Each.GetLocalSize().Y <= 0.0) return;

        for (const UWidget* Parent = Widget->GetParent(); Parent; Parent = Parent->GetParent())
        {
            if (!Parent->IsRendered()) return;
        }

        Menu += FVector2D(Screen.AbsoluteToLocal(Each.GetAbsolutePosition()));
        Menu += FVector2D(Screen.AbsoluteToLocal(Each.GetAbsolutePosition() + Each.GetAbsoluteSize()));
    });

    if (!Menu.bIsValid || Screen.GetLocalSize().Y <= 0.0) return;

    // Where it would be if nothing had moved it.
    const FVector2D Moved = GetRenderTransform().Translation;
    const FVector2D First = Menu.Min - Moved;
    const FVector2D Room  = FVector2D(Screen.GetLocalSize()) - Menu.GetSize() - Margin;

    const FVector2D Wanted(FMath::Max(Margin, FMath::Min(First.X, Room.X)) - First.X, FMath::Max(Margin, FMath::Min(First.Y, Room.Y)) - First.Y);

    if (!Wanted.Equals(Moved, 0.5)) SetRenderTranslation(Wanted);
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
        // The gamepad does not drive the slot-picker of the BP.
        if (bIsConsumable && OwnerInventoryWidget)
        {
            OwnerInventoryWidget->OnContextMenuEquipQuick();
            return;
        }
        OnEquipPressed();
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
