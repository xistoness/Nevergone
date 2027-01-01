// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interfaces/Interactable.h"
#include "ExcursionExit.generated.h"

class UInteractableComponent;
class UPointLightComponent;
class USceneComponent;
class USphereComponent;
class UStaticMeshComponent;

// ---------------------------------------------------------------------------
// AExcursionExit
//
// The building's way out. A player who interacts with it is asked whether to
// leave, and leaving ends the excursion; the result screen follows.
//
// It has to be told from the doors inside: the day comes in round its leaf, it
// has a bar to push and, in what is not a home, a sign over it.
//
// Survivors count as rescued only if they are following at that moment: one
// waiting or carrying out an order stays inside.
//
// Component layout mirrors ADoor:
//   Root (USceneComponent)
//   ├── ExitMesh          (UStaticMeshComponent — visual and blocker)
//   ├── SignMesh, BarMesh, DayMesh, DayLight (looks only, each may be empty)
//   └── InteractionSphere (USphereComponent     — QueryOnly trace volume)
// ---------------------------------------------------------------------------
UCLASS(Blueprintable)
class NEVERGONE_API AExcursionExit : public AActor, public IInteractable
{
	GENERATED_BODY()

public:

	AExcursionExit();

	// --- IInteractable ---
	virtual void Interact_Implementation(AActor* Interactor) override;

protected:

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> ExitMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> SignMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> BarMesh;

	// What of the day is seen between the leaf and its frame.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> DayMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UPointLightComponent> DayLight;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USphereComponent> InteractionSphere;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UInteractableComponent> InteractableComponent;
};
