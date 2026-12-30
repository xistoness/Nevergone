// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "FlagsSubsystem.generated.h"

/**
 * UFlagsSubsystem
 *
 * The global boolean flags (e.g. "found_secret_key") that dialogues set and ask
 * for. They live for one excursion.
 */
UCLASS()
class NEVERGONE_API UFlagsSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	// --- Flag access ---
	UFUNCTION(BlueprintCallable, Category = "Flags")
	bool HasFlag(FName Flag) const;

	UFUNCTION(BlueprintCallable, Category = "Flags")
	void SetFlag(FName Flag);

	UFUNCTION(BlueprintCallable, Category = "Flags")
	void ClearFlag(FName Flag);

	// Forgets them all.
	void Reset();

private:

	TMap<FName, bool> Flags;
};