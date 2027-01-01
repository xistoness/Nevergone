// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SaveableComponent.generated.h"


// ---------------------------------------------------------------------------
// USaveableComponent
//
// Gives an actor a name that is the same every time its level is built, and has
// it told when the world is ready (UWorldManagerSubsystem):
//
//   - For LEVEL-PLACED actors (bNetStartup == true):
//       The save id is the actor's FName, which is serialized in the level
//       .uasset by the engine and remains stable across all sessions.
//
//   - For RUNTIME-SPAWNED actors (bNetStartup == false):
//       The save id is generated at registration time as a stringified GUID.
//       Used for dropped items and any other actor that does
//       not exist in the level asset.
//
// Whoever places an actor by code gives it its name (SetSaveIdentifier).
// ---------------------------------------------------------------------------
UCLASS( ClassGroup=(Custom), meta=(BlueprintSpawnableComponent) )
class NEVERGONE_API USaveableComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USaveableComponent();

	virtual void OnRegister() override;

	// Returns the persistent identifier for this actor.
	// For placed actors, returns the actor's FName (stable, level-asset serialized).
	// For spawned actors, returns the generated runtime save id (FName stringified GUID).
	FName GetSaveIdentifier();

	// Manually sets the runtime save id (used after respawning a saved actor
	// so the new instance reclaims the same identifier as before).
	// No-op for placed actors — their id is the actor FName, set by the engine.
	void SetSaveIdentifier(FName NewIdentifier);

	// The world is ready and nothing has begun play yet (ISaveParticipant).
	void OnPostRestore();

private:

	// Runtime-only identifier for spawned actors. Empty for placed actors
	// (which are identified by GetOwner()->GetFName()).
	// Generated lazily on first GetSaveIdentifier() call when the owner is
	// not a NetStartup actor, or set explicitly via SetSaveIdentifier when
	// respawning a saved actor.
	UPROPERTY(Transient)
	FName RuntimeSaveId;
};
