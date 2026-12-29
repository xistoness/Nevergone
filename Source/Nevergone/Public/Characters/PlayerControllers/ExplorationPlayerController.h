// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Characters/PlayerControllers/LookInput.h"
#include "InputActionValue.h"
#include "NevergonePlayerController.h"
#include "Types/ExcursionTypes.h"
#include "ExplorationPlayerController.generated.h"

class UPauseMenuComponent;
class UQuestSubsystem;
class UQuestLogWidget;
class UDialogueWidget;
class UDialogueSubsystem;
class UPartyManagerWidget;
class UPartyManagerSubsystem;
class UInputAction;
class UInputMappingContext;
class UInventoryWidget;
class UContainerTransferWidget;
class UExplorationPromptWidget;
class AContainerActor;
class IExplorationInputReceiver;
class UExplorationModeComponent;
class UExcursionResultWidget;
class UMenuHostComponent;
enum class ECycleScreen : uint8;
class UExcursionThrowComponent;
class UToolRingWidget;
class UThrowableHudWidget;
class IInputProcessor;
struct FThrowableOption;

/**
 * Defines the current input state of the exploration mode.
 */
UENUM(BlueprintType)
enum class EExplorationInputMode : uint8
{
    Gameplay,
    Dialogue,
    QuestLog,
    PartyManager,
    PauseMenu,
    Inventory,
    Container,

    // An enemy caught the survivor. Input is blocked but the world is not
    // paused: the capture plays, frozen around the survivor.
    Capture,

    // The excursion ended and its result is on screen.
    Result,
};

/**
 * AExplorationPlayerController
 * Handles input mapping and UI state transitions for exploration gameplay.
 */
UCLASS()
class NEVERGONE_API AExplorationPlayerController : public ANevergonePlayerController
{
    GENERATED_BODY()

public:
    // --- Lifecycle & Initialization ---

    AExplorationPlayerController();

    virtual void SetupInputComponent() override;

    virtual bool InputKey(const FInputKeyEventArgs& Params) override;

    UMenuHostComponent* GetHost() const { return Host; }

    virtual void OnPossess(APawn* InPawn) override;

    virtual void OnUnPossess() override;

    virtual void BeginPlay() override;

    // Registers the screen focus guard: only here is a controller spawned
    // mid-game (SwapPlayerControllers) known to be the local one.
    virtual void ReceivedPlayer() override;

    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    // --- Input Mode Management ---

    /** Restores input to standard gameplay (Game Only). */
    void ApplyExplorationInputMode();

    /** Switches input to dialogue mode (Game and UI). */
    void ApplyDialogueInputMode();

    /** Switches input to a specific UI overlay mode. */
    void ApplyUIOverlayInputMode(EExplorationInputMode TargetMode);

    void EnterDialogueInputMode();

    void ExitDialogueInputMode();

    /** Blocks the survivor's input for a capture. Called by UExcursionEncounterSubsystem. */
    void EnterCaptureInputMode();

    /** Gives input back after a capture the survivor walked away from. */
    void ExitCaptureInputMode();

    // --- Gameplay Input Actions ---

    /** Handles look/mouse movement. */
    void OnLook(const FInputActionValue& Value);

    /** Handles movement. Routed to the pawn's exploration component. */
    void OnMove(const FInputActionValue& Value);

    void OnJumpStart();

    void OnJumpStop();

    void OnSprintStart();

    void OnSprintStop();

    void OnCrouchStart();

    void OnCrouchStop();

    void OnThrowStart();

    void OnThrowStop();

    // Binds the strike and adds its keys. Both come from UCycleAssetSettings:
    // the controller's Blueprint does not know them.
    void SetupStrikeInput(class UEnhancedInputComponent& Input);

    void OnStrike();

    void OnCommandStart();

    void OnCommandStop();

    void OnToolRingStart();

    void OnToolRingStop();

    void OnToolRingPoint(const FInputActionValue& Value);

    void OnToolRingStick(const FInputActionValue& Value);

    // --- Input Configuration (Properties) ---

    UPROPERTY(EditDefaultsOnly, Category = "Input|Gameplay", meta = (ToolTip = "Action for looking around."))
    UInputAction* LookInput;

    UPROPERTY(EditDefaultsOnly, Category = "Input|Gameplay", meta = (ToolTip = "Action for moving the survivor."))
    UInputAction* MoveInput;

    UPROPERTY(EditDefaultsOnly, Category = "Input|Gameplay", meta = (ToolTip = "Action for jumping."))
    UInputAction* JumpInput;

    UPROPERTY(EditDefaultsOnly, Category = "Input|Gameplay", meta = (ToolTip = "Action for sprinting. Held, not toggled."))
    UInputAction* SprintInput;

    UPROPERTY(EditDefaultsOnly, Category = "Input|Gameplay", meta = (ToolTip = "Action for crouching. Toggle or hold, per the player's setting."))
    UInputAction* CrouchInput;

    UPROPERTY(EditDefaultsOnly, Category = "Input|Gameplay", meta = (ToolTip = "Action for throwing a distraction. Held to aim, released to throw."))
    UInputAction* ThrowInput;

    UPROPERTY(EditDefaultsOnly, Category = "Input|Gameplay", meta = (ToolTip = "Action for ordering the follower. Held to aim, released to give the order."))
    TObjectPtr<UInputAction> CommandInput;

    UPROPERTY(Transient)
    TObjectPtr<UInputAction> StrikeInput;

    UPROPERTY(Transient)
    TObjectPtr<UInputMappingContext> StrikeMappingContext;

    // Escape, next to the keys of the default context.
    UPROPERTY(Transient)
    TObjectPtr<UInputMappingContext> PauseMappingContext;

    UPROPERTY(EditDefaultsOnly, Category = "Input|Gameplay", meta = (ToolTip = "Action for the tool ring. Held to open it on the throwables, released to choose the highlighted one."))
    UInputAction* ToolRingInput;

    // Added above the default contexts only while the tool ring is open. It
    // maps ToolRingPointerInput and ToolRingStickInput, and both consume
    // their keys, so the look input (and the camera) stops meanwhile.
    UPROPERTY(EditDefaultsOnly, Category = "Input|ToolRing")
    TObjectPtr<UInputMappingContext> ToolRingMappingContext;

    // Must be higher than the default contexts' (0) to take the keys.
    UPROPERTY(EditDefaultsOnly, Category = "Input|ToolRing")
    int32 ToolRingMappingPriority = 1;

    UPROPERTY(EditDefaultsOnly, Category = "Input|ToolRing", meta = (ToolTip = "Axis2D. The mouse delta that moves the ring's pointer, with the same modifiers as the mouse look."))
    TObjectPtr<UInputAction> ToolRingPointerInput;

    UPROPERTY(EditDefaultsOnly, Category = "Input|ToolRing", meta = (ToolTip = "Axis2D. The gamepad stick position that points at a slice. Needs a Negate modifier on Y alone: the engine gives the right stick upside down."))
    TObjectPtr<UInputAction> ToolRingStickInput;

    UPROPERTY(EditDefaultsOnly, Category = "Input|Gameplay", meta = (ToolTip = "Action for interacting with objects/NPCs. Needs a Pressed and a Released trigger for hold interactions (the door latch)."))
    UInputAction* InteractionInput;

    UPROPERTY(EditDefaultsOnly, Category = "Input|UI", meta = (ToolTip = "Action for toggling the Quest Log."))
    UInputAction* QuestLogInput;

    UPROPERTY(EditDefaultsOnly, Category = "Input|UI", meta = (ToolTip = "Action for toggling the Party Manager."))
    UInputAction* PartyManagerInput;

    UPROPERTY(EditDefaultsOnly, Category = "Input|UI", meta = (ToolTip = "Action for opening the Pause Menu."))
    UInputAction* PauseInput;

    UPROPERTY(EditDefaultsOnly, Category = "Input|UI", meta = (ToolTip = "Action for toggling the Inventory."))
    UInputAction* InventoryInput;

    UPROPERTY(EditDefaultsOnly, Category = "Input|UI|Navigation")
    UInputAction* UIConfirmInput;

    UPROPERTY(EditDefaultsOnly, Category = "Input|UI|Navigation")
    UInputAction* UICancelInput;

    UPROPERTY(EditDefaultsOnly, Category = "Input|UI|Navigation")
    UInputAction* UIUpInput;

    UPROPERTY(EditDefaultsOnly, Category = "Input|UI|Navigation")
    UInputAction* UIDownInput;

    UPROPERTY(EditDefaultsOnly, Category = "Input|UI|Navigation")
    UInputAction* UILeftInput;

    UPROPERTY(EditDefaultsOnly, Category = "Input|UI|Navigation")
    UInputAction* UIRightInput;

    UPROPERTY(EditDefaultsOnly, Category = "Input|UI|Inventory")
    UInputAction* InventoryPrevCharInput;

    UPROPERTY(EditDefaultsOnly, Category = "Input|UI|Inventory")
    UInputAction* InventoryNextCharInput;

protected:
    // --- Protected State ---

    /** The possessed pawn's exploration component, or null outside gameplay. */
    IExplorationInputReceiver* GetInputReceiver() const;

    /** The possessed pawn's exploration component, whatever the input mode. */
    UExplorationModeComponent* GetExplorationMode() const;

    // Turns the view by what the mouse and the stick gave this frame.
    virtual void PostProcessInput(const float DeltaTime, const bool bGamePaused) override;

    FLookInput Look;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Input")
    EExplorationInputMode CurrentInputMode = EExplorationInputMode::Gameplay;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pause")
    EExplorationInputMode PrePauseInputMode = EExplorationInputMode::Gameplay;

    // --- UI Components ---

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pause")
    UPauseMenuComponent* PauseMenuComponent;

    // The pause, the dialogue and the result of the excursion.
    UPROPERTY(VisibleAnywhere, Category = "UI")
    TObjectPtr<UMenuHostComponent> Host;

    // Switched off: the Blueprint still sets it.
    UPROPERTY(EditDefaultsOnly, Category = "UI")
    TSubclassOf<UDialogueWidget> DialogueWidgetClass;

    UPROPERTY(EditDefaultsOnly, Category = "UI")
    TSubclassOf<UQuestLogWidget> QuestLogWidgetClass;

    UPROPERTY()
    UQuestLogWidget* QuestLogWidget = nullptr;

    UPROPERTY(EditDefaultsOnly, Category = "UI")
    TSubclassOf<UPartyManagerWidget> PartyManagerWidgetClass;

    UPROPERTY()
    UPartyManagerWidget* PartyManagerWidget = nullptr;

    UPROPERTY(EditDefaultsOnly, Category = "UI")
    TSubclassOf<UInventoryWidget> InventoryWidgetClass;

    UPROPERTY()
    UInventoryWidget* InventoryWidget = nullptr;

    UPROPERTY(EditDefaultsOnly, Category = "UI")
    TSubclassOf<UContainerTransferWidget> ContainerTransferWidgetClass;

    UPROPERTY()
    UContainerTransferWidget* ContainerTransferWidget = nullptr;

    UPROPERTY(EditDefaultsOnly, Category = "UI")
    TSubclassOf<UExplorationPromptWidget> ExplorationPromptWidgetClass;

    UPROPERTY()
    UExplorationPromptWidget* ExplorationPromptWidget = nullptr;

    // Switched off: the Blueprint still sets it.
    UPROPERTY(EditDefaultsOnly, Category = "UI")
    TSubclassOf<UExcursionResultWidget> ExcursionResultWidgetClass;

    // The tool ring over the world, in real time: it never pauses it.
    UPROPERTY(EditDefaultsOnly, Category = "UI")
    TSubclassOf<UToolRingWidget> ToolRingWidgetClass;

    UPROPERTY()
    TObjectPtr<UToolRingWidget> ToolRingWidget = nullptr;

    // The small icon of the selected throwable.
    UPROPERTY(EditDefaultsOnly, Category = "UI")
    TSubclassOf<UThrowableHudWidget> ThrowableHudWidgetClass;

    UPROPERTY()
    TObjectPtr<UThrowableHudWidget> ThrowableHudWidget = nullptr;

public:

    // Called by AContainerActor::Interact_Implementation to hand off the
    // open-the-UI step. Centralized here so AContainerActor stays decoupled
    // from widget creation and input mode handling — the controller already
    // owns those concerns for every other overlay.
    void OpenContainerInteraction(AContainerActor* Container);

    // Generic transient-message API for the exploration HUD.
    // Routes through the persistent UExplorationPromptWidget so any actor or
    // subsystem can show one-off feedback ("It's locked.", "Inventory full",
    // "Picked up X") without owning a widget. Safe to call on every frame —
    // the widget replaces the message and restarts its timer on each call.
    UFUNCTION(BlueprintCallable, Category = "UI")
    void ShowExplorationPrompt(const FText& Message, float Duration = 2.0f);

private:
    // --- Internal Input Handlers ---

    void HandleInteract();
    void HandleInteractReleased();
    void HandleQuestLog();
    void HandlePartyManager();
    void HandleInventory();
    void HandleInventoryPrevChar();
    void HandleInventoryNextChar();
    void HandleUIConfirm();
    void HandleUICancel();
    void HandleUIUp();
    void HandleUIDown();
    void HandleUILeft();
    void HandleUIRight();
    void HandlePause();
    void HandleHostScreen(ECycleScreen Screen);
    void HandlePauseOpened();
    void HandlePauseClosed();

    // --- Internal Helpers ---

    // Suspends the pawn's own input outside Gameplay and pauses the world
    // while a screen is open. Called by every Apply*InputMode.
    void SyncWorldWithInputMode();

    // Every mode except Gameplay and Capture is a screen, and screens pause.
    static bool IsScreenMode(EExplorationInputMode Mode);

    void ApplyCaptureInputMode();

    // Screens run on a paused world, where Enhanced Input only fires actions
    // flagged Trigger When Paused. Logs every screen action missing the flag.
    void WarnAboutActionsNotTriggeredWhenPaused() const;

    // Closes whichever overlay is currently open (QuestLog, PartyManager, Inventory).
    // Called before opening any new overlay and before opening the pause menu.
    // Does NOT close Dialogue or PauseMenu.
    void CloseActiveOverlay();

    void CreateQuestLogWidget();
    void CreatePartyManagerWidget();
    void CreateInventoryWidget();
    void CreateContainerTransferWidget();
    void CreateExplorationPromptWidget();
    void CreateToolRingWidgets();

    // Points the ring and the HUD icon at the possessed survivor's throw
    // component, and makes it follow the inventory.
    void BindThrowWidgets();
    void UnbindThrowWidgets();

    // The ring's input context follows the ring: added when it opens,
    // removed when it closes or the survivor is unpossessed.
    void HandleToolRingOpened(const TArray<FThrowableOption>& Options, int32 Highlight);
    void HandleToolRingClosed();
    void RemoveToolRingMappingContext();

    TWeakObjectPtr<UExcursionThrowComponent> BoundThrow;

    FDelegateHandle ToolRingOpenedHandle;
    FDelegateHandle ToolRingClosedHandle;

    void BindDialogueSubsystem();

    // Shows the result screen when UExcursionSubsystem ends the excursion.
    void BindExcursionSubsystem();
    void HandleExcursionEnded(const FExcursionResult& Result);
    void HandleExcursionResultContinue();
    void BindQuestSubsystem();
    void HandleDialogueStarted();
    void HandleDialogueEnded();

    UPROPERTY()
    UDialogueSubsystem* DialogueSubsystem = nullptr;

    UPROPERTY()
    UQuestSubsystem* QuestSubsystem = nullptr;

    // Gives Slate focus back to the game viewport before a key reaches the
    // inventory or container screen. Registered from ReceivedPlayer to EndPlay.
    TSharedPtr<IInputProcessor> ScreenFocusProcessor;
};