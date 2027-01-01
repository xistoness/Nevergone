// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Types/ItemTypes.h"
#include "Interfaces/ItemSlotOwner.h"
#include "InventoryWidget.generated.h"

class UInventorySubsystem;
class UItemDefinition;
class ACharacterBase;
class UTextureRenderTarget2D;
class UInventoryContextMenuWidget;
class UWidget;
class UCharacterPreviewSubsystem;

// ---------------------------------------------------------------------------
// EInventoryPanel
//
// Identifies which of the two focusable panels the cursor is currently in.
// Left  = item grid (6 cols x 5 rows = 30 slots).
// Right = the quick slots (1 col, 4 rows).
// ---------------------------------------------------------------------------
UENUM(BlueprintType)
enum class EInventoryPanel : uint8
{
    Left   UMETA(DisplayName = "Item Grid"),
    Right  UMETA(DisplayName = "Equipment"),
};

// ---------------------------------------------------------------------------
// UInventoryWidget
//
// Root widget for the full inventory screen.
//
// Navigation model:
//   Left panel:  6-column x 5-row grid. Up/Down/Left/Right move the cursor.
//                NavigateRight from column 5 → jumps to right panel.
//   Right panel: single column of the 4 quick slots.
//                NavigateLeft → returns to left panel.
//   Confirm (UIConfirm) → opens context menu on the focused item, or gives a quick slot's item back to the grid.
//   Cancel          → closes context menu if open, otherwise signals controller to close.
//   Menu open: Up/Down move the menu's highlight, Confirm runs it.
//
// Context menu positioning:
//   CapturePositionFromWidget(UWidget*) stores the anchor from the widget's
//   geometry — safe for both mouse clicks and joystick navigation.
//   BP calls GetContextMenuPosition() to pass to SetPositionInViewport.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API UInventoryWidget : public UUserWidget, public IItemSlotOwner
{
    GENERATED_BODY()

public:

    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;

    // -----------------------------------------------------------------------
    // Open / Close
    // -----------------------------------------------------------------------

    UFUNCTION(BlueprintCallable, Category = "Inventory")
    void OpenInventory();

    UFUNCTION(BlueprintCallable, Category = "Inventory")
    void CloseInventory();

    // -----------------------------------------------------------------------
    // Input navigation (called by ExplorationPlayerController)
    // -----------------------------------------------------------------------

    UFUNCTION(BlueprintCallable, Category = "Inventory|Navigation")
    void NavigateUp();

    UFUNCTION(BlueprintCallable, Category = "Inventory|Navigation")
    void NavigateDown();

    UFUNCTION(BlueprintCallable, Category = "Inventory|Navigation")
    void NavigateLeft();

    UFUNCTION(BlueprintCallable, Category = "Inventory|Navigation")
    void NavigateRight();

    // Confirms the currently focused slot — opens the context menu of an item
    // in the grid, or empties the quick slot.
    // With the menu open, runs its highlighted option and returns false.
    UFUNCTION(BlueprintCallable, Category = "Inventory|Navigation")
    bool ConfirmSelection();

    // Closes the context menu if open (returns true, widget stays open).
    // Returns false when nothing was open — controller should close the inventory.
    UFUNCTION(BlueprintCallable, Category = "Inventory|Navigation")
    bool CancelSelection();

    // -----------------------------------------------------------------------
    // Item interaction — called by slot widgets (mouse) or ConfirmSelection (input)
    // -----------------------------------------------------------------------

    // OriginWidget is the button/slot widget that triggered the action.
    // Its geometry is used to anchor the context menu position.
    UFUNCTION(BlueprintCallable, Category = "Inventory|Interaction")
    void OnInventorySlotClicked(int32 SlotIndex, UWidget* OriginWidget);

    // Of the gear slots of WBP_EquipmentSlot, which are never shown. The WBP
    // still calls it, so it goes when the WBP does.
    UFUNCTION(BlueprintCallable, Category = "Inventory|Interaction")
    void OnEquipmentSlotClicked(EEquipmentSlot EquipSlot, UWidget* OriginWidget);

    // Gives what is in the quick slot back to the grid.
    UFUNCTION(BlueprintCallable, Category = "Inventory|Interaction")
    void OnConsumableSlotClicked(int32 SlotIndex, UWidget* OriginWidget);

    // Returns the viewport position to use for SetPositionInViewport on the context menu.
    // Derived from the last focused/clicked slot widget's geometry — works for
    // both mouse and joystick navigation.
    UFUNCTION(BlueprintPure, Category = "Inventory|ContextMenu")
    FVector2D GetContextMenuPosition() const { return LastContextMenuPosition; }

    // -----------------------------------------------------------------------
    // Context menu callbacks (called by UInventoryContextMenuWidget)
    // -----------------------------------------------------------------------

    UFUNCTION(BlueprintCallable, Category = "Inventory|ContextMenu")
    void OnContextMenuEquipConsumable(int32 TargetSlotIndex);

    // The same, in the first free slot: the gamepad has no slot-picker.
    void OnContextMenuEquipQuick();

    UFUNCTION(BlueprintCallable, Category = "Inventory|ContextMenu")
    void OnContextMenuDrop();

    UFUNCTION(BlueprintCallable, Category = "Inventory|ContextMenu")
    void OnContextMenuCancel();

    // -----------------------------------------------------------------------
    // Sort
    // -----------------------------------------------------------------------

    UFUNCTION(BlueprintCallable, Category = "Inventory|Sort")
    void SetSortLayers(const TArray<FInventorySortLayer>& NewLayers);

    // -----------------------------------------------------------------------
    // Weight helpers
    // -----------------------------------------------------------------------

    UFUNCTION(BlueprintPure, Category = "Inventory|Weight")
    float GetCurrentWeight() const;

    UFUNCTION(BlueprintPure, Category = "Inventory|Weight")
    float GetMaxWeight() const;

protected:

    // -----------------------------------------------------------------------
    // BP implementable events
    // -----------------------------------------------------------------------

    UFUNCTION(BlueprintImplementableEvent, Category = "Inventory")
    void BP_RefreshInventorySlots(const TArray<FInventoryEntry>& Entries);

    // Never called: RefreshQuickSlots does it. The WBP still implements it, so it
    // goes when the WBP does.
    UFUNCTION(BlueprintImplementableEvent, Category = "Inventory")
    void BP_RefreshEquipmentPanel(const FEquipmentLoadout& Loadout);

    UFUNCTION(BlueprintCallable, Category = "Inventory|ContextMenu")
    void RegisterContextMenuWidget(UInventoryContextMenuWidget* Widget);

    UFUNCTION(BlueprintImplementableEvent, Category = "Inventory")
    void BP_ShowContextMenu(const FInventoryEntry& Entry, bool bCanEquip, bool bCanDrop);

    UFUNCTION(BlueprintImplementableEvent, Category = "Inventory")
    void BP_HideContextMenu();

    UFUNCTION(BlueprintImplementableEvent, Category = "Inventory")
    void BP_SetCharacterInfo(const FText& CharacterName);

    UFUNCTION(BlueprintImplementableEvent, Category = "Inventory")
    void BP_SetCharacterRenderTarget(UTextureRenderTarget2D* RenderTarget);

    UFUNCTION(BlueprintImplementableEvent, Category = "Inventory")
    void BP_RefreshWeightDisplay(float Current, float Max, bool bIsOverweight);

    // Called when the cursor moves to a new slot so BP can update the highlight visual.
    // FlatIndex is the resolved slot index: 0-29 for left panel, 30-37 for right panel.
    // INDEX_NONE means the cursor is in an empty area.
    UFUNCTION(BlueprintImplementableEvent, Category = "Inventory|Navigation")
    void BP_UpdateCursorVisual(EInventoryPanel Panel, int32 Col, int32 Row, int32 FlatIndex);

private:

    // -----------------------------------------------------------------------
    // Subsystem
    // -----------------------------------------------------------------------

    UPROPERTY()
    UInventorySubsystem* InventorySubsystem = nullptr;

    // -----------------------------------------------------------------------
    // Context menu pending state
    // -----------------------------------------------------------------------

    int32 PendingSlotIndex = INDEX_NONE;

    // True while a context menu is open — navigation input is absorbed until closed.
    bool bContextMenuOpen = false;

    // Reference to the currently open context menu widget.
    // Set in RegisterContextMenuWidget, cleared when the menu is hidden or the inventory closes.
    UPROPERTY()
    UInventoryContextMenuWidget* ActiveContextMenuWidget = nullptr;

    // -----------------------------------------------------------------------
    // Context menu position
    // -----------------------------------------------------------------------

    // Viewport position derived from the last focused slot widget's geometry.
    // Updated by CapturePositionFromWidget() before every BP_ShowContextMenu call.
    FVector2D LastContextMenuPosition = FVector2D::ZeroVector;

    // -----------------------------------------------------------------------
    // 2D cursor state
    // -----------------------------------------------------------------------

    // Which panel currently has focus.
    EInventoryPanel ActivePanel = EInventoryPanel::Left;

    // Left panel cursor: 6 columns (0-5), 5 rows (0-4).
    static constexpr int32 GridCols = 6;
    static constexpr int32 GridRows = 5;
    int32 CursorCol = 0;
    int32 CursorRow = 0;

    // Right panel cursor: 1 column, one row for each quick slot.
    static constexpr int32 QuickRows = 4;
    int32 QuickCursorRow = 0;

    // -----------------------------------------------------------------------
    // SceneCapture
    // -----------------------------------------------------------------------

    // Delegates all preview rendering to the shared CharacterPreviewSubsystem.
    // No SceneCapture2D, DirectionalLight, or pawn is owned here.
    UPROPERTY()
    class UCharacterPreviewSubsystem* PreviewSubsystem = nullptr;

    // -----------------------------------------------------------------------
    // Internal helpers
    // -----------------------------------------------------------------------

    void BindSubsystemDelegates();
    void UnbindSubsystemDelegates();
    void HandleInventoryChanged();
    void HandleWeightChanged(float NewWeight);
    void RefreshAll();
    void RefreshQuickSlots();
    void EmptyQuickSlot(int32 SlotIndex);
    void SetupSceneCapture();
    void TeardownSceneCapture();
    bool Entries_IsValidPendingSlot() const;

    // Computes LastContextMenuPosition from a widget's absolute geometry.
    // Anchors the menu below the widget with a small gap.
    void CapturePositionFromWidget(UWidget* OriginWidget);

    // Broadcasts BP_UpdateCursorVisual with the current cursor state.
    void BroadcastCursorVisual();

    // Returns the flat inventory slot index (0-29) for the current left panel cursor.
    // Returns INDEX_NONE if the slot is empty or out of range.
    int32 GetFocusedInventorySlotIndex() const;

    // Opens the context menu for the grid item under the cursor, if any.
    // Used by ConfirmSelection() to unify mouse and input paths.
    void OpenContextMenuForFocusedSlot();
};
