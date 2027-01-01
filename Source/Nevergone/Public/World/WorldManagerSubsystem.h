// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "WorldManagerSubsystem.generated.h"

// Tells the actors of a level that their world is ready, before any of them
// begins play (USaveableComponent::OnPostRestore).
UCLASS()
class NEVERGONE_API UWorldManagerSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:

	// Subsystem lifecycle
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:

	void HandleWorldInitializedActors(const FActorsInitializedParams& Params);

	void CallPostRestore();
};
