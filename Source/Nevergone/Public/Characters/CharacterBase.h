// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "NevergoneCharacter.h"
#include "Interfaces/SaveParticipant.h"
#include "Perception/AISightTargetInterface.h"
#include "CharacterBase.generated.h"

class UInputMappingContext;
class UInputAction;
class USaveableComponent;
class UInteractableComponent;
class UCharacterModeComponent;
class UExplorationModeComponent;
class UExcursionThrowComponent;
class UExcursionCommandComponent;
class UExcursionCoverComponent;
class UExcursionStrikeComponent;
class UUnitStatsComponent;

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
	

	ACharacterBase();
	
	void EnableExplorationMode();
	
	// Camera
	void ResetCamera();

	// The camera arm length an exploration save keeps. The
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

	// Save system
	virtual void WriteSaveData_Implementation(FActorSaveData& OutData) const override;
	virtual void ReadSaveData_Implementation(const FActorSaveData& InData) override;
	virtual void OnPostRestore_Implementation() override;
	
	// Getters
	UUnitStatsComponent* GetUnitStats() const;
	
	bool IsInExplorationMode();

protected:

	virtual void BeginDestroy() override;
	virtual void Destroyed() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void UnPossessed() override;
	virtual void OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	virtual void OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	
	void SetMode(UCharacterModeComponent* NewMode);
	
	// Camera persistence
	float ArmLength;
	FRotator ControllerRot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Modes")
	UExplorationModeComponent* ExplorationMode;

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
	

private:	
	// Applies the strongest facing claim, or the saved flags when none is left.
	void ApplyFacing();

	// One bit per EFacingSource.
	uint8 FacingClaims = 0;

	bool bSavedOrientRotationToMovement = true;

	bool bSavedUseControllerDesiredRotation = false;
};
