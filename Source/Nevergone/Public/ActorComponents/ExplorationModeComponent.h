// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "ActorComponents/CharacterModeComponent.h"
#include "Interfaces/ExplorationInputReceiver.h"
#include "Types/ExcursionAptitude.h"
#include "ExplorationModeComponent.generated.h"

class ACharacter;
class UCharacterMovementComponent;
class UInteractableComponent;
class UNoiseDefinition;
class UExcursionPistolComponent;
class UExcursionThrowComponent;
class UExcursionCommandComponent;
class UExcursionCoverComponent;
class UExcursionStrikeComponent;

// ---------------------------------------------------------------------------
// UExplorationModeComponent
//
// The survivor's whole moveset while exploring: moving, looking for something
// to interact with, crouching, sprinting and the stamina behind the sprint.
// AExplorationPlayerController feeds it through IExplorationInputReceiver.
//
// Stamina lives here and nowhere else. It fills up when the mode starts, is
// never saved, and does not survive the excursion: an excursion is a single
// session, so there is nothing to carry over. When it runs out the survivor
// only goes back to walking, with no speed penalty, but starts panting, and
// panting is a noise enemies can hear.
// ---------------------------------------------------------------------------
UCLASS( ClassGroup=(Custom), meta=(BlueprintSpawnableComponent) )
class NEVERGONE_API UExplorationModeComponent : public UCharacterModeComponent, public IExplorationInputReceiver
{
	GENERATED_BODY()

public:	
	UExplorationModeComponent();
	
	virtual void TickComponent(
	float DeltaTime,
	ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction) override;
	
	virtual void EnterMode() override;
	virtual void ExitMode() override;

	// Something else than the pistol is being aimed or chosen: it waits.
	bool IsToolInHand() const;

	virtual void Input_Move(float Right, float Forward) override;
	virtual void Input_JumpStart() override;
	virtual void Input_JumpStop() override;
	virtual void Input_SprintPressed() override;
	virtual void Input_SprintReleased() override;
	virtual void Input_CrouchPressed() override;
	virtual void Input_CrouchReleased() override;
	virtual void Input_InteractPressed() override;
	virtual void Input_InteractReleased() override;
	virtual void Input_ThrowPressed() override;
	virtual void Input_ThrowReleased() override;
	virtual void Input_CommandPressed() override;
	virtual void Input_CommandReleased() override;
	virtual void Input_StrikePressed() override;
	virtual void Input_DrawPressed() override;
	virtual void Input_FirePressed() override;
	virtual void Input_FireReleased() override;
	virtual void Input_AimPressed() override;
	virtual void Input_AimReleased() override;
	virtual void Input_ReloadPressed() override;
	virtual void Input_ToolRingPressed() override;
	virtual void Input_ToolRingReleased() override;
	virtual void Input_ToolRingPoint(const FVector2D& Delta) override;
	virtual void Input_ToolRingStick(const FVector2D& Stick) override;

	// Stamina left, from 0 to 1. For the HUD.
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Exploration|Stamina")
	float GetStaminaFraction() const;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Exploration|Movement")
	bool IsSprinting() const { return bSprinting; }

	// Ends a sprint in progress, as taking cover does. The button stays as
	// it was: a sprint pressed again, or held through leaving cover, resumes.
	void EndSprint();

	// The survivor may start taking cover: no screen has its input, and no
	// throw aim, tool ring or order aim is in progress.
	bool AllowsCover() const;

	// What a full bar is worth to this survivor. Fills it.
	void SetMaxStamina(float Amount);

	// What this survivor is good at. Average until somebody says otherwise.
	void SetAptitude(const FExcursionAptitude& InAptitude) { Aptitude = InAptitude; }

	// Of any actor: average for one that is nobody's survivor.
	static FExcursionAptitude GetAptitudeOf(const AActor* Actor);

	// Spends stamina at once, on something other than a sprint. Reaching zero
	// leaves the survivor panting, as running does.
	void SpendStamina(float Amount);

	// Suspends the survivor's own input while a screen is open (dialogue,
	// inventory, container, pause menu). Driven by
	// AExplorationPlayerController from its input mode. Unlike ExitMode it
	// keeps the stance and the stamina: the survivor is still standing in
	// the same corridor, crouched or not.
	void SetInputSuspended(bool bSuspended);

protected:
	UPROPERTY()
	UInteractableComponent* HighlightedInteractable = nullptr;

	UPROPERTY(EditAnywhere, Category="Interaction")
	float MaxInteractionDistance = 200.0f;

	// How long interact must be held on a target that has a hold action
	// (the latch of a door) before it counts as a hold instead of a tap.
	UPROPERTY(EditAnywhere, Category="Interaction", meta = (ClampMin = "0.05", Units = "s"))
	float InteractHoldSeconds = 0.4f;

	// --- Movement ---

	UPROPERTY(EditAnywhere, Category="Movement", meta = (ClampMin = "0.0"))
	float WalkSpeed = 300.0f;

	UPROPERTY(EditAnywhere, Category="Movement", meta = (ClampMin = "0.0"))
	float SprintSpeed = 550.0f;

	UPROPERTY(EditAnywhere, Category="Movement", meta = (ClampMin = "0.0"))
	float CrouchSpeed = 150.0f;

	// Capsule half height while crouched. Lower than the standing one is what
	// lets the survivor hide behind furniture from an enemy's line of sight.
	UPROPERTY(EditAnywhere, Category="Movement", meta = (ClampMin = "1.0"))
	float CrouchedHalfHeight = 55.0f;

	// --- Stamina ---

	UPROPERTY(EditAnywhere, Category="Movement|Stamina", meta = (ClampMin = "1.0"))
	float MaxStamina = 100.0f;

	UPROPERTY(EditAnywhere, Category="Movement|Stamina", meta = (ClampMin = "0.0"))
	float StaminaDrainPerSecond = 20.0f;

	UPROPERTY(EditAnywhere, Category="Movement|Stamina", meta = (ClampMin = "0.0"))
	float StaminaRecoveryPerSecond = 12.5f;

	// Time after the sprint ends before stamina starts coming back.
	UPROPERTY(EditAnywhere, Category="Movement|Stamina", meta = (ClampMin = "0.0"))
	float StaminaRecoveryDelaySeconds = 1.0f;

	// Stamina needed to start a sprint. Above zero on purpose: without it the
	// sprint would stutter on and off at the bottom of the bar.
	UPROPERTY(EditAnywhere, Category="Movement|Stamina", meta = (ClampMin = "0.0"))
	float MinStaminaToSprint = 15.0f;

	// --- Panting ---

	// Emitted repeatedly after stamina runs out. Loudness and sound live in
	// the asset, like every other noise.
	UPROPERTY(EditAnywhere, Category="Movement|Stamina")
	TObjectPtr<UNoiseDefinition> PantingNoise;

	UPROPERTY(EditAnywhere, Category="Movement|Stamina", meta = (ClampMin = "0.0"))
	float PantingDurationSeconds = 4.0f;

	UPROPERTY(EditAnywhere, Category="Movement|Stamina", meta = (ClampMin = "0.1"))
	float PantingIntervalSeconds = 1.0f;
	
	void UpdateInteractionTrace();

private:

	void UpdateStamina(float DeltaTime);

	void UpdatePanting(float DeltaTime);

	void StartPanting();

	void SetSprinting(bool bNewSprinting);

	// Pushes WalkSpeed or SprintSpeed into the movement component. The
	// crouched speed is handled by the engine through MaxWalkSpeedCrouched.
	void ApplyMovementSpeed();

	ACharacter* GetCharacter() const;

	UCharacterMovementComponent* GetMovement() const;

	// The sprint button is held. Whether the survivor is actually sprinting
	// is decided every tick by UpdateStamina.
	bool bSprintRequested = false;

	bool bSprinting = false;

	float Stamina = 0.0f;

	FExcursionAptitude Aptitude;

	float RecoveryDelayLeft = 0.0f;

	float PantingTimeLeft = 0.0f;

	float NextPantingIn = 0.0f;

	bool bInputSuspended = false;

	// --- Hold interact ---

	// Counts a press held on a target with a hold action. Done when the
	// hold fires, the button is released (a tap) or the target changes.
	void UpdateInteractHold(float DeltaTime);

	void CancelInteractHold();

	// Target of the press being held, null when no hold is pending.
	UPROPERTY()
	TObjectPtr<UInteractableComponent> PendingHoldTarget = nullptr;

	float InteractHoldElapsed = 0.0f;

	// Sibling on the same survivor. Throw input is forwarded to it.
	UExcursionThrowComponent* GetThrowComponent() const;

	// Sibling on the same survivor. Command input is forwarded to it.
	UExcursionCommandComponent* GetCommandComponent() const;

	// Sibling on the player's body alone. The pistol's input is forwarded to it.
	UExcursionPistolComponent* GetPistol() const;

	// The pistol is being aimed: no other aim, no ring and no strike.
	bool IsPistolAimed() const;

	// Sibling on the same survivor. Move input goes through it, and it takes
	// the survivor out of cover when something else asks for the body.
	UExcursionCoverComponent* GetCoverComponent() const;

	// True while the survivor is in cover.
	bool IsInCover() const;

	// Aims out of a peek once it is held, and drops the aim when the peek ends
	// without a release (the cover left, the peek cut short).
	void UpdatePeekThrow();

	// The throw button started this peek and is still held.
	bool bPeekThrowRequested = false;

	// Ends a held throw aim, tool ring or command aim with nothing done.
	void CancelHeldAims();
};
