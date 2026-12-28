// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Night/NightAlly.h"
#include "NightPlayerController.generated.h"

class ANightGameMode;
class UExplorationModeComponent;
class UInputAction;
class UInputMappingContext;
class UNightSurvivorComponent;
struct FInputActionValue;

// ---------------------------------------------------------------------------
// ANightPlayerController
//
// The player during the night. Walking, looking, sprinting, crouching and
// jumping are the excursion's own actions and keys; the rest (shooting,
// switching, ordering) is added by a mapping context built here, above it.
//
// Every action goes through a public Input_ function, and the bot that tests
// the night calls the same ones.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API ANightPlayerController : public APlayerController
{
	GENERATED_BODY()

public:

	ANightPlayerController();

	virtual void BeginPlay() override;

	virtual void SetupInputComponent() override;

	virtual void PlayerTick(float DeltaTime) override;

	// --- Input ---

	void Input_Move(float Right, float Forward);

	void Input_Look(float Yaw, float Pitch);

	void Input_Sprint(bool bHeld);

	void Input_Crouch(bool bHeld);

	void Input_Jump(bool bHeld);

	virtual void Input_Trigger(bool bHeld);

	virtual void Input_Aim(bool bHeld);

	virtual void Input_Reload();

	virtual void Input_Swap();

	// Held it repairs what is in reach; tapped it uses the fixed gun or the
	// detonator.
	virtual void Input_Interact(bool bHeld);

	void Input_NextSurvivor();

	void Input_Survivor(int32 Index);

	// Held it shows what the order would be; released it gives it.
	virtual void Input_Order(bool bHeld);

	virtual void Input_Pause();

	virtual void Input_Confirm();

	// --- Control ---

	void TakeControl(UNightSurvivorComponent* Person, bool bAtOnce = false);

	UNightSurvivorComponent* GetControlled() const { return Controlled; }

	// Where the crosshair shoots from, past the body, and which way.
	void GetAimRay(FVector& OutOrigin, FVector& OutDirection) const;

	// --- For the HUD ---

	bool IsOrdering() const { return bOrdering; }

	const FNightOrderTarget& GetOrderPreview() const { return OrderPreview; }

	const FNightOrderTarget& GetLastOrder() const { return LastOrder; }

	// The orders that were over a moment ago, the newest last.
	const TArray<FNightOrderNotice>& GetNotices() const { return Notices; }

	UNightSurvivorComponent* GetLastExecutor() const { return LastExecutor.Get(); }

	float GetSinceOrder() const { return SinceOrder; }

	float GetSinceSwitch() const { return SinceSwitch; }

	bool IsUsingGamepad() const { return bGamepad; }

	virtual bool InputKey(const FInputKeyEventArgs& Params) override;

protected:

	virtual bool CanPlay() const;

	// The prompts name the keys of the device last touched.
	void NoteDevice(const FInputKeyEventArgs& Params);

private:

	void BuildActions();

	void HandleHelpless(UNightSurvivorComponent* Person);

	void HandleOrderEnded(UNightSurvivorComponent* Person, const FNightOrderTarget& Order, ENightOrderEnd End);

	void UpdateCamera(float DeltaTime);

	void OnMove(const FInputActionValue& Value);

	void OnLook(const FInputActionValue& Value);

	ANightGameMode* GetMode() const;

	UExplorationModeComponent* GetExploration() const;

	UPROPERTY(EditDefaultsOnly, Category = "Night") TSoftObjectPtr<UInputMappingContext> ExplorationContext;

	UPROPERTY(EditDefaultsOnly, Category = "Night") TSoftObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditDefaultsOnly, Category = "Night") TSoftObjectPtr<UInputAction> LookAction;

	UPROPERTY(EditDefaultsOnly, Category = "Night") TSoftObjectPtr<UInputAction> SprintAction;

	UPROPERTY(EditDefaultsOnly, Category = "Night") TSoftObjectPtr<UInputAction> CrouchAction;

	UPROPERTY(EditDefaultsOnly, Category = "Night") TSoftObjectPtr<UInputAction> JumpAction;

	// Same as the excursion's controller.
	UPROPERTY(EditDefaultsOnly, Category = "Night") float LookSensitivity = 0.75f;

	// Share of the sensitivity left while aiming.
	UPROPERTY(EditDefaultsOnly, Category = "Night") float AimSensitivity = 0.6f;

	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> NightContext;

	UPROPERTY(Transient) TMap<FName, TObjectPtr<UInputAction>> Actions;

	UPROPERTY(Transient) TObjectPtr<UNightSurvivorComponent> Controlled;

	FNightOrderTarget OrderPreview;

	FNightOrderTarget LastOrder;

	TArray<FNightOrderNotice> Notices;

	TWeakObjectPtr<UNightSurvivorComponent> LastExecutor;

	float SinceOrder = 1000.0f;

	float SinceSwitch = 1000.0f;

	// How long interact has been down, or negative when it is not.
	float InteractHeld = -1.0f;

	// The lens the survivor's body came with.
	float OwnArm = 0.0f;

	float OwnShoulder = 0.0f;

	float OwnFov = 90.0f;

	bool bOrdering = false;

	bool bGamepad = false;
};
