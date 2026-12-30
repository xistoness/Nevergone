// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ExcursionGameMode.generated.h"

class USoundBase;

// ---------------------------------------------------------------------------
// AExcursionGameMode
//
// The excursion's level: one survivor at the player start, its controller, and
// the music. The body and the controller are the Default Pawn and the Player
// Controller of the Blueprint, BP_ExcursionGameMode.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API AExcursionGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:

	AExcursionGameMode();

protected:

	virtual void BeginPlay() override;

	UPROPERTY(EditDefaultsOnly, Category = "Audio")
	TObjectPtr<USoundBase> Music;
};
