// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "GameInstance/MySaveGame.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Types/BattleTypes.h"
#include "GameContextManager.generated.h"

class UCombatManager;
class UBattlePreparationContext;
class UGridManager;
class AFloorEncounterVolume;
class UBattleResultsContext;

enum class EGameContextState : uint8;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnGameContextChanged, EGameContextState);

UCLASS()
class NEVERGONE_API UGameContextManager : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	/** State control */

	void RequestExploration();
	void RequestBattlePreparation(class AFloorEncounterVolume* EncounterSource);
	void RequestBattleStart();
	void RequestBattleEnd();
	void RequestTransition();
	void RequestAbortBattle();
	void EnterBattleResults();
	void ReturnToExploration(bool bForce = false);

	
	UCombatManager* GetActiveCombatManager() const { return ActiveCombatManager; }

	ACharacterBase* GetSavedExplorationCharacter() const;
	TSubclassOf<ACharacterBase> GetExplorationCharacterClass() const;
	FTransform GetSavedExplorationTransform() const;
	float GetSavedExplorationArmLength() const;
	
	UBattlePreparationContext* GetActivePrepContext() const;
	UBattleResultsContext* GetActiveResultsContext() const;
	FRotator GetSavedExplorationControlRotation() const;
	EGameContextState GetCurrentState() const { return CurrentState; }
	
	
	void ClearBattleSession();
	void DestroyExplorationCharacter(ACharacterBase* Character);
	
	FOnGameContextChanged OnGameContextChanged;

private:
	bool CanEnterState(EGameContextState TargetState) const;
	void EnterState(EGameContextState NewState);
	void ExitState(EGameContextState OldState);
	
	void CreateCombatManager();

	// Spawns a fresh exploration actor from the saved session data.
	// Used by ReturnToExploration after combat ends.
	ACharacterBase* SpawnExplorationActor();

	UFUNCTION()
	void HandleCombatFinished(EBattleUnitTeam WinningTeam);

private:
	EGameContextState CurrentState = EGameContextState::None;
	
	UPROPERTY()
	UCombatManager* ActiveCombatManager = nullptr;
	UPROPERTY()
	UBattlePreparationContext* ActiveBattlePrepContext = nullptr;
	
	// Active battle session
	UPROPERTY()
	FBattleSessionData ActiveBattleSession;
	
	UPROPERTY()
	UBattleResultsContext* ActiveResultsContext = nullptr;

};