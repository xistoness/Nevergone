// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Cycle/CycleTypes.h"
#include "GameFramework/Actor.h"
#include "CycleProps.generated.h"

class UCycleConfig;
class UStaticMeshComponent;
struct FCycleNumbers;

// ---------------------------------------------------------------------------
// ACycleProps
//
// What the group brought into the shelter: the task board, the benches, the
// stove, the cots. Put in by code from UCycleConfig, because the level is the
// night's and stays as it is. The board, the vials and the water show the
// campaign's state.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API ACycleProps : public AActor
{
	GENERATED_BODY()

public:

	ACycleProps();

	static ACycleProps* Spawn(UWorld& World, const UCycleConfig& Config);

	void Show(const FCycleState& State, const FCycleNumbers& Numbers);

	// Where somebody stands to use the board.
	FVector GetBoardFront() const;

	// Where people are in the morning.
	const TArray<FTransform>& GetPlaces() const { return Places; }

	// --- For the tests ---

	int32 GetShownTags() const;
	int32 GetShownVials() const;

private:

	void Build(const UCycleConfig& Config);

	UStaticMeshComponent* AddPart(const UCycleConfig& Config, FName Mesh, const FTransform& Where, bool bSolid);

	void AddLight(const UStaticMeshComponent& On, FName Socket, float Candelas, float Radius, const FLinearColor& Colour);

	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Board;

	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Bench;

	// One for each person of the group, by their place in it.
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> NameTags;

	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Vials;

	TArray<FTransform> Places;
};
