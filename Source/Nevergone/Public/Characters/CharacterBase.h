// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "NevergoneCharacter.h"
#include "Interfaces/SaveParticipant.h"
#include "Components/DecalComponent.h"
#include "Perception/AISightTargetInterface.h"
#include "CharacterBase.generated.h"

class UInputMappingContext;
class UInputAction;
class USaveableComponent;
class UInteractableComponent;
class UCharacterModeComponent;
class UExplorationModeComponent;
class UBattleModeComponent;
class UExcursionThrowComponent;
class UExcursionCommandComponent;
class UExcursionCoverComponent;
class UExcursionStrikeComponent;
class UUnitStatsComponent;
class UMyAbilitySystemComponent;
class UFloatingCombatTextWidget;
enum class EFloatingTextType : uint8;

// Who is asking for the body's facing. Aiming turns the body with the camera,
// cover turns its back to the surface, and aiming wins while both ask.
enum class EFacingSource : uint8
{
	Cover,

	Aim,
};

UCLASS()
class NEVERGONE_API ACharacterBase : public ANevergoneCharacter, public ISaveParticipant, public IAISightTargetInterface
{
	GENERATED_BODY()

public:
	
	DECLARE_MULTICAST_DELEGATE(FOnPathMoveFinished);
	FOnPathMoveFinished OnPathMoveFinished;
	
	ACharacterBase();
	
	void EnableExplorationMode();
	void EnableBattleMode();
	
	void SetSelected(bool bSelected);
	
	// Camera
	void ResetCamera();

	// The camera arm length an exploration save or a battle session keeps. The
	// cover does not change it: it only moves the shoulder.
	float GetExplorationArmLength() const;

	UExcursionCoverComponent* GetCoverComponent() const { return CoverComponent; }

	// The one owner of how the body turns (bOrientRotationToMovement and
	// bUseControllerDesiredRotation). Each source claims and releases its
	// own way; the strongest claim in force sets the flags, and the flags
	// the body had come back only when the last claim is released, whatever
	// the order of the releases.
	void SetFacingClaim(EFacingSource Source, bool bClaim);

	// --- Sight ---

	// Whether an enemy at the observer's location sees this body. Out of cover
	// one trace to its centre, the engine's own rule. In cover the points its
	// cover gives (UExcursionCoverComponent::GetSightPoints), seen when any of
	// them is, with the share of them as the strength.
	virtual UAISense_Sight::EVisibilityResult CanBeSeenFrom(const FCanBeSeenFromContext& Context,
		FVector& OutSeenLocation, int32& OutNumberOfLoSChecksPerformed, int32& OutNumberOfAsyncLosCheckRequested,
		float& OutSightStrength, int32* UserData = nullptr,
		const FOnPendingVisibilityQueryProcessedDelegate* Delegate = nullptr) override;

	// How exposed this body is to who sees it from Viewer, above 0 and up to 1:
	// 1 in the open, less while it peeks out of cover.
	float GetSightExposure(const FVector& Viewer) const;

	FVector GetGroundAlignedLocation(const FVector& GroundLocation) const;

	// Save system
	virtual void WriteSaveData_Implementation(FActorSaveData& OutData) const override;
	virtual void ReadSaveData_Implementation(const FActorSaveData& InData) override;
	virtual void OnPostRestore_Implementation() override;
	
	// Getters
	UUnitStatsComponent* GetUnitStats() const;
	
	UBattleModeComponent* GetBattleModeComponent() const;
	
	UMyAbilitySystemComponent* GetAbilitySystemComponent();
	
	bool IsInExplorationMode();
	bool IsInBattleMode();
	
	// Setters
	
	void MoveToLocation(const FVector& InLocation, const TArray<FVector>& WorldPoints);

	/**
	 * Spawns a floating text in world space above this character.
	 *
	 * Text is FText (not FString) so the value participates in localization
	 * automatically: callers pass NSLOCTEXT/LOCTEXT/Format-derived FTexts and
	 * the widget re-resolves them when the active culture changes.
	 *
	 * @param Text    Text to display (e.g., "42", "STUN", "MISS")
	 * @param Type    Semantic type — controls color and icon in the Blueprint
	 * @param Icon    Optional icon; nullptr = no icon
	 */
	void SpawnFloatingText(const FText& Text, EFloatingTextType Type, UTexture2D* Icon = nullptr);

	/**
	 * Called when this unit's HP reaches zero during combat.
	 * Hides the mesh and disables capsule collision so the actor stays in memory
	 * without blocking movement or cluttering the viewport.
	 * Declared as BlueprintNativeEvent so Blueprint subclasses can layer a death
	 * animation on top without replacing the C++ behaviour.
	 */
	UFUNCTION(BlueprintNativeEvent, Category = "Combat")
	void PlayDeathVisual();
	virtual void PlayDeathVisual_Implementation();

protected:

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void BeginDestroy() override;
	virtual void Destroyed() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void UnPossessed() override;
	virtual void OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	virtual void OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	
	void SetMode(UCharacterModeComponent* NewMode);
	
	// Path movement
	UFUNCTION(BlueprintCallable, Category="Movement")
	void MoveAlongPath_Lerped(const TArray<FVector>& WorldPoints);
	
	// Camera persistence
	float ArmLength;
	FRotator ControllerRot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Modes")
	UExplorationModeComponent* ExplorationMode;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Modes")
	UBattleModeComponent* BattleMode;

	// Distraction throwing during excursions. Driven by ExplorationMode.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Excursion")
	TObjectPtr<UExcursionThrowComponent> ThrowComponent;

	// Ordering the follower during excursions. Driven by ExplorationMode.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Excursion")
	TObjectPtr<UExcursionCommandComponent> CommandComponent;

	// Taking cover during excursions. Driven by ExplorationMode.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Excursion")
	TObjectPtr<UExcursionCoverComponent> CoverComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UExcursionStrikeComponent> StrikeComponent;
	
	UPROPERTY()
	UCharacterModeComponent* ActiveMode;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Save")
	USaveableComponent* SaveableComponent;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Stats")
	UUnitStatsComponent* UnitStatsComponent;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	UMyAbilitySystemComponent* AbilitySystemComponent;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Selection")
	UDecalComponent* SelectionIndicator;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Widgets")
	TSubclassOf<UFloatingCombatTextWidget> FloatingTextClass;

private:	
	// --- Lerp movement state ---
	UPROPERTY()
	TArray<FVector> PendingPathPoints;

	int32 CurrentPathIndex = INDEX_NONE;

	UPROPERTY()
	bool bIsMovingAlongPath = false;

	UPROPERTY(EditAnywhere, Category="Movement|Lerp")
	float MoveSpeedUnitsPerSec = 600.0f;

	UPROPERTY(EditAnywhere, Category="Movement|Lerp")
	float AcceptRadius = 5.0f;
	
	/**
	 * Tracks how many floating text widgets are currently alive above this character.
	 * Used to stagger each new widget upward so they do not overlap.
	 */
	int32 ActiveFloatingTextCount = 0;

	// Applies the strongest facing claim, or the saved flags when none is left.
	void ApplyFacing();

	// One bit per EFacingSource.
	uint8 FacingClaims = 0;

	bool bSavedOrientRotationToMovement = true;

	bool bSavedUseControllerDesiredRotation = false;

	// Advances movement toward current point
	void TickPathMove(float DeltaSeconds);

	// Stops and clears state
	void StopPathMove();
	void FinishPathMove();
};
