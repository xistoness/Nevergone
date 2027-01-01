// Copyright Xyzto Works

#include "Widgets/EquipmentSlotWidget.h"
#include "Data/ItemDefinition.h"

#include "Rendering/DrawElements.h"

void UEquipmentSlotWidget::InitAsEquipmentSlot(EEquipmentSlot InSlot)
{
    SlotType          = InSlot;
    bIsConsumableSlot = false;
    ConsumableIndex   = INDEX_NONE;
}

void UEquipmentSlotWidget::InitAsConsumableSlot(int32 InConsumableIndex)
{
    SlotType          = EEquipmentSlot::None;
    bIsConsumableSlot = true;
    ConsumableIndex   = InConsumableIndex;
}

void UEquipmentSlotWidget::SetFocusedSlot(bool bFocused)
{
    if (bFocused != bFocusedSlot)
    {
        bFocusedSlot = bFocused;
        Invalidate(EInvalidateWidgetReason::Paint);
    }
}

int32 UEquipmentSlotWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
    FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
    LayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);

    if (bFocusedSlot)
    {
        // Round the square itself: the widget is taller, with the label under it.
        const UWidget* Square = GetWidgetFromName(TEXT("SlotSize"));
        const FGeometry& Around = Square ? Square->GetCachedGeometry() : AllottedGeometry;
        const FVector2f Min = FVector2f(AllottedGeometry.AbsoluteToLocal(Around.GetAbsolutePosition()));
        const FVector2f Max = FVector2f(AllottedGeometry.AbsoluteToLocal(Around.GetAbsolutePosition() + Around.GetAbsoluteSize()));

        const TArray<FVector2f> Corners = { Min, FVector2f(Max.X, Min.Y), Max, FVector2f(Min.X, Max.Y), Min };

        FSlateDrawElement::MakeLines(OutDrawElements, ++LayerId, AllottedGeometry.ToPaintGeometry(), Corners, ESlateDrawEffect::None, FLinearColor::White, true, 3.0f);
    }

    return LayerId;
}

void UEquipmentSlotWidget::SetEquippedItem(UItemDefinition* ItemDef)
{
    CurrentItem = ItemDef;

    if (ItemDef)
    {
        BP_OnItemEquipped(ItemDef, ItemDef->Icon);
    }
    else
    {
        BP_OnSlotCleared(SlotType, bIsConsumableSlot);
    }
}
