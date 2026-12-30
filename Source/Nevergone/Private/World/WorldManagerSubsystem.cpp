// Copyright Xyzto Works


#include "World/WorldManagerSubsystem.h"
#include "ActorComponents/SaveableComponent.h"
#include "Data/ActorSaveData.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "EngineUtils.h"


void UWorldManagerSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	FWorldDelegates::OnWorldInitializedActors.AddUObject(
		this,
		&UWorldManagerSubsystem::HandleWorldInitializedActors
	);
}

void UWorldManagerSubsystem::Deinitialize()
{
	FWorldDelegates::OnWorldInitializedActors.RemoveAll(this);

	Super::Deinitialize();
}

void UWorldManagerSubsystem::HandleWorldInitializedActors(const FActorsInitializedParams& Params)
{
	// The delegate is of every world.
	if (Params.World == GetWorld())
	{
		CallPostRestore();
	}
}

void UWorldManagerSubsystem::CollectWorldSaveData(FLevelSaveData& OutLevel) const
{
	UWorld* World = GetWorld();
	if (!World) return;

	OutLevel.Actors.Reset();

	for (TActorIterator<AActor> It(World); It; ++It)
	{
		USaveableComponent* SaveComp = It->FindComponentByClass<USaveableComponent>();
		if (!SaveComp) continue;

		FActorSaveData Data;
		SaveComp->WriteSaveData(Data);
		OutLevel.Actors.Add(Data);
	}

	OutLevel.bHasBeenVisited = true;
}

// ---------------------------------------------------------------------------
// RestoreWorldState
// ---------------------------------------------------------------------------

void UWorldManagerSubsystem::RestoreWorldState(const FLevelSaveData& Level)
{
	if (!Level.bHasBeenVisited) return;

	RestoreSaveableActors(Level.Actors);
	SpawnMissingActors(Level.Actors);
	CallPostRestore();
}

// ---------------------------------------------------------------------------
// RestoreSaveableActors
// ---------------------------------------------------------------------------

void UWorldManagerSubsystem::RestoreSaveableActors(const TArray<FActorSaveData>& SavedActors)
{
	UWorld* World = GetWorld();
	if (!World) return;

	// Build an identifier lookup for O(1) access during iteration.
	TMap<FName, const FActorSaveData*> SavedByIdentifier;
	for (const FActorSaveData& Data : SavedActors)
	{
		if (!Data.ActorIdentifier.IsNone())
			SavedByIdentifier.Add(Data.ActorIdentifier, &Data);
	}

	// Collect actors to destroy after iteration — never mutate the world mid-loop.
	TArray<AActor*> ActorsToDestroy;

	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		USaveableComponent* SaveComp = Actor->FindComponentByClass<USaveableComponent>();
		if (!SaveComp) continue;

		const FName Identifier = SaveComp->GetSaveIdentifier();

		if (const FActorSaveData* Data = SavedByIdentifier.FindRef(Identifier))
		{
			// Actor exists in both world and save — restore its state.
			SaveComp->ReadSaveData(*Data);
		}
		else if (!SaveComp->bPersistAcrossLoads)
		{
			// Actor is level-placed (bPersistAcrossLoads = false) and absent from
			// the current save. Since placed actors have stable FName identifiers,
			// absence from the save means it was collected in a previous session.
			//
			// Runtime-spawned actors (pawn, dropped items) have bPersistAcrossLoads = true
			// and are never destroyed here — they are handled by SpawnMissingActors.
			UE_LOG(LogTemp, Log,
				TEXT("[WorldManagerSubsystem] RestoreSaveableActors: '%s' (id='%s') was collected — destroying."),
				*GetNameSafe(Actor), *Identifier.ToString());
			ActorsToDestroy.Add(Actor);
		}
	}

	for (AActor* Actor : ActorsToDestroy)
	{
		Actor->Destroy();
	}
}

// ---------------------------------------------------------------------------
// SpawnMissingActors
// ---------------------------------------------------------------------------

void UWorldManagerSubsystem::SpawnMissingActors(const TArray<FActorSaveData>& SavedActors)
{
	UWorld* World = GetWorld();
	if (!World) return;

	for (const FActorSaveData& Data : SavedActors)
	{
		if (Data.ActorClass.IsNull()) continue;

		// Use the bPersistAcrossLoads value recorded at save time — NOT the CDO.
		if (!Data.bPersistAcrossLoads) continue;

		// Check if the actor already exists in the world.
		bool bExists = false;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (USaveableComponent* SaveComp = It->FindComponentByClass<USaveableComponent>())
			{
				if (SaveComp->GetSaveIdentifier() == Data.ActorIdentifier)
				{
					bExists = true;
					break;
				}
			}
		}

		if (bExists) continue;

		UClass* ActorClass = Data.ActorClass.LoadSynchronous();
		if (!ActorClass) continue;

		AActor* SpawnedActor = World->SpawnActor<AActor>(ActorClass, Data.Transform);
		if (!SpawnedActor) continue;

		if (USaveableComponent* SaveComp = SpawnedActor->FindComponentByClass<USaveableComponent>())
		{
			// Reclaim the saved identifier so this new instance is recognized
			// on the next RestoreSaveableActors pass.
			SaveComp->SetSaveIdentifier(Data.ActorIdentifier);
			SaveComp->ReadSaveData(Data);
		}

		UE_LOG(LogTemp, Log,
			TEXT("[WorldManagerSubsystem] SpawnMissingActors: respawned '%s' (id='%s') at %s."),
			*GetNameSafe(SpawnedActor),
			*Data.ActorIdentifier.ToString(),
			*Data.Transform.GetTranslation().ToString());
	}
}

// ---------------------------------------------------------------------------
// Utilities
// ---------------------------------------------------------------------------

void UWorldManagerSubsystem::CallPostRestore()
{
	UWorld* World = GetWorld();
	if (!World) return;

	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		if (!IsValid(Actor)) continue;

		USaveableComponent* SaveComp = Actor->FindComponentByClass<USaveableComponent>();
		if (!SaveComp) continue;

		SaveComp->OnPostRestore();
	}
}

FName UWorldManagerSubsystem::GetSanitizedLevelKey() const
{
	UWorld* World = GetWorld();
	if (!World) { return NAME_None; }

	FString PackageName = World->GetOutermost()->GetName();

	// Strip PIE prefixes so the key is stable across editor sessions.
	PackageName.ReplaceInline(TEXT("UEDPIE_0_"), TEXT(""));
	PackageName.ReplaceInline(TEXT("UEDPIE_1_"), TEXT(""));
	PackageName.ReplaceInline(TEXT("UEDPIE_2_"), TEXT(""));

	return FName(*PackageName);
}
