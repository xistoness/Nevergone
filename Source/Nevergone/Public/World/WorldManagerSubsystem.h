// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "WorldManagerSubsystem.generated.h"

struct FActorSaveData;
struct FLevelSaveData;

// Collects and restores the state of the level, actor by actor, and tells the
// saveable actors that their world is ready before any of them begins play
// (USaveableComponent::OnPostRestore). Where the state is kept belongs to
// whoever asks for it.
UCLASS()
class NEVERGONE_API UWorldManagerSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:

	// Subsystem lifecycle
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// Writes every saveable actor of the world as it is now.
	void CollectWorldSaveData(FLevelSaveData& OutLevel) const;

	// Puts the world back as it was collected: restores the actors both have,
	// destroys the placed ones that were gone and spawns the ones that are
	// missing. Does nothing with a level never collected.
	void RestoreWorldState(const FLevelSaveData& Level);

	// Stable name of this level, to keep its state under.
	FName GetSanitizedLevelKey() const;

private:

	void HandleWorldInitializedActors(const FActorsInitializedParams& Params);

	// Restore pipeline steps
	void RestoreSaveableActors(const TArray<FActorSaveData>& SavedActors);
	void SpawnMissingActors(const TArray<FActorSaveData>& SavedActors);
	void CallPostRestore();
};
