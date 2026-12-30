// Copyright Xyzto Works


#include "GameInstance/GameContextManager.h"

#include "Characters/CharacterBase.h"
#include "GameMode/CombatManager.h"
#include "GameMode/BattlePreparationContext.h"
#include "Actors/BattlefieldSpawnZone.h"
#include "GameMode/BattlefieldLayoutSubsystem.h"
#include "GameMode/BattlefieldQuerySubsystem.h"
#include "GameMode/BattleResultsContext.h"
#include "GameInstance/MyGameInstance.h"
#include "Level/EncounterGeneratorSubsystem.h"
#include "Level/FloorEncounterVolume.h"
#include "Level/GridManager.h"
#include "Party/PartyManagerSubsystem.h"
#include "ActorComponents/SaveableComponent.h"
#include "Types/LevelTypes.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameMode/BattleResultsContext.h"
#include "Kismet/GameplayStatics.h"
#include "World/WorldManagerSubsystem.h"


void UGameContextManager::RequestExploration()
{
	if (!CanEnterState(EGameContextState::Exploration))
		return;

	EnterState(EGameContextState::Exploration);
}

void UGameContextManager::RequestBattlePreparation(
	AFloorEncounterVolume* EncounterSource)
{
	UE_LOG(LogTemp, Warning, TEXT("[GameContextManager]: Requesting battle preparation..."));

	if (!CanEnterState(EGameContextState::BattlePreparation))
		return;
	
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(GetWorld(), 0);
	if (ACharacterBase* Character = Cast<ACharacterBase>(Pawn))
	{
		ActiveBattleSession.Reset();
		ActiveBattleSession.bSessionActive = true;
		ActiveBattleSession.ExplorationCharacterClass = Character->GetClass();
		ActiveBattleSession.ExplorationCharacterTransform = Character->GetActorTransform();

		if (APlayerController* PC = Cast<APlayerController>(Character->GetController()))
		{
			ActiveBattleSession.ExplorationControlRotation = PC->GetControlRotation();
		}

		if (Character->GetCameraBoom())
		{
			// Never the shortened length of the cover framing.
			ActiveBattleSession.ExplorationArmLength = Character->GetExplorationArmLength();
		}

		UE_LOG(LogTemp, Warning,
			TEXT("[GameContextManager]: Saved exploration character: %s"),
			*GetNameSafe(Character));
		
		DestroyExplorationCharacter(Character);
	}
	else
	{
		UE_LOG(LogTemp, Error,
			TEXT("[GameContextManager]: Failed to save exploration character. Pawn=%s"),
			*GetNameSafe(Pawn));
	}

	ActiveBattleSession.EncounterSource = EncounterSource;

	// NOTE: EnterState is called LAST in this function, after the context is fully
	// populated. The broadcast fires HandleGameContextChanged on TowerFloorGameMode,
	// which immediately calls SetPreparationContext() on BattlePreparationController —
	// so ActiveBattlePrepContext must be ready before that happens.

	// Create battle preparation context
	ActiveBattlePrepContext = NewObject<UBattlePreparationContext>(this);
	ActiveBattlePrepContext->Initialize();
	ActiveBattlePrepContext->EncounterSource = EncounterSource;

	// Create combat manager
	CreateCombatManager();

	// 1. Generate encounter data
	auto* EncounterGen = GetWorld()->GetSubsystem<UEncounterGeneratorSubsystem>();
	EncounterGen->GenerateEncounter(
		EncounterSource->EncounterData,
		*ActiveBattlePrepContext
	);

	// 2. Generate player party
	auto* PartyManager =
		GetGameInstance()->GetSubsystem<UPartyManagerSubsystem>();

	PartyManager->BuildBattleParty(
		EncounterSource->EncounterData,
		ActiveBattlePrepContext->PlayerParty
	);
	
	ActiveBattleSession.GeneratedParty = ActiveBattlePrepContext->PlayerParty;
	ActiveBattleSession.TotalEnemies = ActiveBattlePrepContext->EnemyParty.Num();

	// 3. Generate tactical grid directly from the encounter volume's BattleBox
	UGridManager* Grid = GetWorld()->GetSubsystem<UGridManager>();
	Grid->GenerateGrid(EncounterSource, GetWorld());

	// 4. Plan battlefield layout
	auto* BattlefieldQuery =
		GetWorld()->GetSubsystem<UBattlefieldQuerySubsystem>();

	BattlefieldQuery->BuildCache();

	// Guard: if either team has no spawn zones in this level, auto-abort and
	// mark the encounter as resolved so the player is not softlocked.
	{
		TArray<ABattlefieldSpawnZone*> EnemyZones;
		TArray<ABattlefieldSpawnZone*> AllyZones;
		BattlefieldQuery->GetSpawnZones(ESpawnZoneTeam::Enemy, EnemyZones);
		BattlefieldQuery->GetSpawnZones(ESpawnZoneTeam::Ally, AllyZones);

		const bool bMissingEnemy = EnemyZones.Num() == 0;
		const bool bMissingAlly  = AllyZones.Num()  == 0;

		if (bMissingEnemy || bMissingAlly)
		{
			UE_LOG(LogTemp, Error,
				TEXT("[GameContextManager] RequestBattlePreparation: missing spawn zones — "
				     "Enemy zones: %d, Ally zones: %d. "
				     "Auto-aborting encounter and marking it as resolved. "
				     "Place at least one BP_EnemySpawnZone and one BP_AllySpawnZone inside the BattleBox."),
				EnemyZones.Num(), AllyZones.Num());

			EncounterSource->DeactivateEncounter();

			ActiveCombatManager->Cleanup();
			ActiveCombatManager = nullptr;
			ActiveBattlePrepContext = nullptr;
			ActiveBattleSession.ResetCombatResults();

			//Force return to exploration 
			//This needs to happen because state is already Exploration
			//Without forcing, CanEnterState blocks this return
			ReturnToExploration(true);
			return;
		}
	}

	auto* Layout =
		GetWorld()->GetSubsystem<UBattlefieldLayoutSubsystem>();

	Layout->PlanSpawns(
		*BattlefieldQuery,
		*Grid,
		*ActiveBattlePrepContext
	);

	// 5. Enter preparation phase on the combat manager
	ActiveCombatManager->EnterPreparation(*ActiveBattlePrepContext);


	UE_LOG(LogTemp, Log, TEXT("[GameContextManager] Battle preparation ready — handing control to BattlePreparationController"));
	EnterState(EGameContextState::BattlePreparation);
}

void UGameContextManager::RequestAbortBattle()
{
	ActiveCombatManager->CancelPreparation(ActiveBattleSession.EncounterSource);
	ActiveBattlePrepContext = nullptr;
}

void UGameContextManager::RequestBattleStart()
{
	UE_LOG(LogTemp, Warning, TEXT("[GameContextManager]: Requesting battle start..."));
	if (!CanEnterState(EGameContextState::Battle))
		return;
	UE_LOG(LogTemp, Warning, TEXT("[GameContextManager]: Can enter battle state!"));
	if (!ActiveBattlePrepContext ||
		!ActiveBattlePrepContext->IsReadyToStartCombat())
	{
		return;
	}
	UE_LOG(LogTemp, Warning, TEXT("[GameContextManager]: Battle preparation context is ready to start combat!"));

	EnterState(EGameContextState::Battle);

	check(ActiveCombatManager);

	ActiveCombatManager->StartCombat(*ActiveBattlePrepContext);

	// Context is now immutable and discarded
	ActiveBattlePrepContext = nullptr;
}

void UGameContextManager::RequestBattleEnd()
{
	if (ActiveCombatManager)
	{
		ActiveCombatManager->EndCombatWithWinner(EBattleUnitTeam::Enemy);
	}
}

void UGameContextManager::RequestTransition()
{
	EnterState(EGameContextState::Transition);
}

void UGameContextManager::EnterBattleResults()
{
	if (!CanEnterState(EGameContextState::BattleResults))
	{
		return;
	}

	// Build the context snapshot before entering the state so the
	// TowerFloorGameMode handler can pass it to the controller immediately.
	ActiveResultsContext = NewObject<UBattleResultsContext>(this);
	ActiveResultsContext->Initialize(ActiveBattleSession);
	ActiveResultsContext->DumpToLog();

	// Enter state — TowerFloorGameMode::HandleGameContextChanged spawns
	// BattleResultsController and calls SetResultsContext on it.
	EnterState(EGameContextState::BattleResults);
}

void UGameContextManager::ReturnToExploration(bool bForce)
{
	// bForce is used when CurrentState is already Exploration but we still need
	// to re-broadcast — e.g. when battle preparation aborts before EnterState
	// was ever called, so the state never actually changed.
	if (!bForce && !CanEnterState(EGameContextState::Exploration))
	{
		UE_LOG(LogTemp, Error, TEXT("[GameContextManager] ReturnToExploration: cannot enter Exploration state."));
		return;
	}

	ACharacterBase* NewCharacter = SpawnExplorationActor();
	if (!IsValid(NewCharacter)) { return; }

	ActiveBattleSession.ExplorationCharacter = NewCharacter;
	ActiveResultsContext = nullptr;

	if (bForce)
	{
		// Bypass EnterState's same-state guard — update and broadcast directly.
		CurrentState = EGameContextState::Exploration;
		UE_LOG(LogTemp, Warning, TEXT("[GameContextManager] ReturnToExploration (forced): broadcasting Exploration state."));
		OnGameContextChanged.Broadcast(EGameContextState::Exploration);
	}
	else
	{
		EnterState(EGameContextState::Exploration);
	}
}

ACharacterBase* UGameContextManager::SpawnExplorationActor()
{
	UWorld* World = GetWorld();
	if (!World) { return nullptr; }

	FTransform SpawnTransform = ActiveBattleSession.ExplorationCharacterTransform;
	if (SpawnTransform.GetTranslation().IsNearlyZero())
	{
		if (ActiveBattleSession.EncounterSource.IsValid())
		{
			SpawnTransform = ActiveBattleSession.EncounterSource->GetActorTransform();
			UE_LOG(LogTemp, Warning,
				TEXT("[GameContextManager] SpawnExplorationActor: transform zero — using EncounterVolume fallback."));
		}
	}
	
	UE_LOG(LogTemp, Log,
	TEXT("[GameContextManager] SpawnExplorationActorFromClass: SpawnTransform = %s"),
	*SpawnTransform.GetTranslation().ToString());

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride =
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	ACharacterBase* NewCharacter = World->SpawnActor<ACharacterBase>(
		ActiveBattleSession.ExplorationCharacterClass,
		SpawnTransform,
		SpawnParams);

	if (!IsValid(NewCharacter))
	{
		UE_LOG(LogTemp, Error,
			TEXT("[GameContextManager] SpawnExplorationActor: spawn failed."));
		return nullptr;
	}

	return NewCharacter;
}

bool UGameContextManager::CanEnterState(EGameContextState TargetState) const
{
	switch (TargetState)
	{
	case EGameContextState::Exploration:
		return true;

	case EGameContextState::BattlePreparation:
	case EGameContextState::Battle:
		return true;
	case EGameContextState::BattleResults:

	default:
		return true;
	}
}

void UGameContextManager::EnterState(EGameContextState NewState)
{
	if (CurrentState == NewState)
	{
		return;
	}

	const EGameContextState OldState = CurrentState;

	ExitState(OldState);
	CurrentState = NewState;

	UE_LOG(LogTemp, Verbose, TEXT("Broadcast -> Manager: %p"), this);
	UE_LOG(LogTemp, Verbose, 
		TEXT("[GameContextManager]: Broadcasting GameContextChanged! State=%d | HasListeners=%d"),
		(int32)NewState, OnGameContextChanged.IsBound() ? 1 : 0);
	OnGameContextChanged.Broadcast(NewState);
	UE_LOG(LogTemp, Log, 
		TEXT("[GameContextManager]: Broadcast complete for State=%d | HasListeners=%d"),
		(int32)NewState, OnGameContextChanged.IsBound() ? 1 : 0);
}

void UGameContextManager::ExitState(EGameContextState OldState)
{
	// Destroy / disable systems related to OldState
}

void UGameContextManager::CreateCombatManager()
{
	if (ActiveCombatManager)
	{
		ActiveCombatManager->Cleanup();
		ActiveCombatManager = nullptr;
	}

	ActiveCombatManager = NewObject<UCombatManager>(this);
	ActiveCombatManager->Initialize();
	ActiveCombatManager->OnCombatFinished.AddDynamic(this, &UGameContextManager::HandleCombatFinished);
}

void UGameContextManager::HandleCombatFinished(EBattleUnitTeam WinningTeam)
{
	if (!ActiveCombatManager)
	{
		return;
	}

	// -- Abort: discard everything and return to exploration with no side effects
	if (WinningTeam == EBattleUnitTeam::None)
	{
		UE_LOG(LogTemp, Warning, TEXT("[GameContextManager] Combat aborted — discarding combat results and returning to exploration."));
		ActiveCombatManager->Cleanup();
		ActiveCombatManager = nullptr;
		ActiveBattleSession.ResetCombatResults(); // Preserves exploration restore data
		ReturnToExploration();
		return;
	}

	ActiveBattleSession.WinningTeam     = WinningTeam;
	ActiveBattleSession.bCombatFinished = true;
	ActiveBattleSession.SurvivingAllies  = ActiveCombatManager->GetAliveAllies();
	ActiveBattleSession.SurvivingEnemies = ActiveCombatManager->GetAliveEnemies();

	// -- Player won: deactivate the encounter so it won't trigger again
	if (WinningTeam == EBattleUnitTeam::Ally)
	{
		if (ActiveBattleSession.EncounterSource.IsValid())
		{
			ActiveBattleSession.EncounterSource->DeactivateEncounter();
		}
	}
	// -- Enemy won: keep the encounter active so the player can retry it

	if (UPartyManagerSubsystem* PartyManager =
		GetGameInstance()->GetSubsystem<UPartyManagerSubsystem>())
	{
		// Build SourceIndex -> actor map so WriteBackBattleResults can correlate
		// survivors correctly regardless of array ordering.
		// GeneratedParty[i] was spawned as SourceIndex=i; units absent from the
		// map (died or failed to spawn) will be written back with HP=0.
		TMap<int32, ACharacterBase*> AliveBySourceIndex;
		for (ACharacterBase* Ally : ActiveCombatManager->GetSpawnedAllies())
		{
			if (!IsValid(Ally)) { continue; }
			const int32 Idx = ActiveCombatManager->FindStableSourceIndexForUnit(Ally, EBattleUnitTeam::Ally);
			if (Idx != INDEX_NONE)
			{
				AliveBySourceIndex.Add(Idx, Ally);
			}
		}

		PartyManager->WriteBackBattleResults(
			AliveBySourceIndex,
			ActiveBattleSession.GeneratedParty
		);
	}

	ActiveCombatManager->Cleanup();
	ActiveCombatManager = nullptr;

	EnterBattleResults();
}

UBattlePreparationContext* UGameContextManager::GetActivePrepContext() const
{
	return ActiveBattlePrepContext;
}

UBattleResultsContext* UGameContextManager::GetActiveResultsContext() const
{
	return ActiveResultsContext;
}

ACharacterBase* UGameContextManager::GetSavedExplorationCharacter() const
{
	return ActiveBattleSession.ExplorationCharacter;
}

TSubclassOf<ACharacterBase> UGameContextManager::GetExplorationCharacterClass() const
{
	return ActiveBattleSession.ExplorationCharacterClass;
}

FTransform UGameContextManager::GetSavedExplorationTransform() const
{
	return ActiveBattleSession.ExplorationCharacterTransform;
}

float UGameContextManager::GetSavedExplorationArmLength() const
{
	return ActiveBattleSession.ExplorationArmLength;
}

FRotator UGameContextManager::GetSavedExplorationControlRotation() const
{
	return ActiveBattleSession.ExplorationControlRotation;
}

void UGameContextManager::ClearBattleSession()
{
	ActiveBattleSession.Reset();
}

void UGameContextManager::DestroyExplorationCharacter(ACharacterBase* Character)
{
	if (!Character)
	{
		return;
	}

	if (AController* Controller = Character->GetController())
	{
		Controller->UnPossess();
	}

	UE_LOG(LogTemp, Warning,
		TEXT("[GameContextManager]: Destroying exploration character: %s"),
		*GetNameSafe(Character));

	Character->Destroy();
}

// ---------------------------------------------------------------------------
// Mid-combat save restore
// ---------------------------------------------------------------------------
