// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Characters/PlayerControllers/LookInput.h"
#include "GameFramework/PlayerController.h"
#include "Night/NightAlly.h"
#include "NightPlayerController.generated.h"

class ANightGameMode;
enum class ECycleScreen : uint8;
class UExplorationModeComponent;
class UInputAction;
class UInputMappingContext;
class UMenuHostComponent;
class UNightSurvivorComponent;
struct FInputActionValue;

// ---------------------------------------------------------------------------
// ANightPlayerController
//
// The player during the night. Walking, looking, sprinting, crouching, jumping,
// using and pausing are the actions and keys of every mode (CommonControls);
// the rest (shooting, switching, ordering) is added by a mapping context built
// here, above it.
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

	virtual void PostProcessInput(const float DeltaTime, const bool bGamePaused) override;

	// --- Input ---

	void Input_Move(float Right, float Forward);

	// In degrees, to the right and up.
	void Input_Look(float Yaw, float Pitch);

	// A shot threw the view, in degrees. It comes back by itself.
	void KickView(float Yaw, float Pitch) { Recoil.Kick(FVector2D(Yaw, Pitch)); }

	void Input_Sprint(bool bHeld);

	void Input_Crouch(bool bHeld);

	// A screen opened: whatever was held is let go of, for the release never comes.
	void LetGo(ECycleScreen Screen);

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

	void Input_Pause();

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

	UMenuHostComponent* GetHost() const { return Host; }

	virtual bool InputKey(const FInputKeyEventArgs& Params) override;

protected:

	virtual bool CanPlay() const;

	// The screens: pause, the end of the night and, by day, the shelter's.
	UPROPERTY(VisibleAnywhere, Category = "Night") TObjectPtr<UMenuHostComponent> Host;

private:

	void OpenResult();

	void BuildActions();

	void HandleHelpless(UNightSurvivorComponent* Person);

	void HandleOrderEnded(UNightSurvivorComponent* Person, const FNightOrderTarget& Order, ENightOrderEnd End);

	void UpdateCamera(float DeltaTime);

	// What the player sees through: the body's lens, or the fixed gun's.
	AActor* GetOwnView() const;

	// The lens the survivor's body came with, and back to it: whoever was let go
	// of while aiming does not keep the aim's.
	void ReadOwnLens();

	void RestoreLens(UNightSurvivorComponent& Person) const;

	void OnMove(const FInputActionValue& Value);

	void OnLook(const FInputActionValue& Value);

	ANightGameMode* GetMode() const;

	UExplorationModeComponent* GetExploration() const;

	void Turn(const FVector2D& Degrees);

	FLookInput Look;

	FLookRecoil Recoil;

	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> NightContext;
	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> PauseContext;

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

	float OwnArm = 0.0f;

	float OwnFov = 90.0f;

	// How much further over the shoulder than the body's own lens.
	float Shoulder = 0.0f;

	// Since the view went to the fixed gun, or zero away from it.
	float AtGun = 0.0f;

	bool bOrdering = false;

	bool bToldResult = false;
};
