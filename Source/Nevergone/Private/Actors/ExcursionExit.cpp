// Copyright Xyzto Works

#include "Actors/ExcursionExit.h"

#include "Nevergone.h"
#include "ActorComponents/InteractableComponent.h"
#include "Characters/PlayerControllers/ExplorationPlayerController.h"
#include "World/ExcursionSubsystem.h"

#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Pawn.h"

AExcursionExit::AExcursionExit()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	ExitMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ExitMesh"));
	ExitMesh->SetupAttachment(Root);

	const auto MakePart = [this](const TCHAR* Name)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(Root);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		return Part;
	};

	SignMesh = MakePart(TEXT("SignMesh"));
	BarMesh = MakePart(TEXT("BarMesh"));
	DayMesh = MakePart(TEXT("DayMesh"));
	DayMesh->SetCastShadow(false);

	DayLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("DayLight"));
	DayLight->SetupAttachment(Root);
	DayLight->SetCastShadows(false);
	DayLight->SetIntensityUnits(ELightUnits::Candelas);
	DayLight->SetIntensity(0.0f);

	// Trace-only volume, so the prompt works from a comfortable distance
	// whatever the mesh's own collision is. InteractableComponent promotes
	// the Interactable channel to Block on registration.
	InteractionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionSphere"));
	InteractionSphere->SetupAttachment(Root);
	InteractionSphere->SetSphereRadius(110.0f);
	InteractionSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionSphere->SetCollisionObjectType(ECC_WorldDynamic);
	InteractionSphere->SetCollisionResponseToAllChannels(ECR_Ignore);

	InteractableComponent = CreateDefaultSubobject<UInteractableComponent>(TEXT("InteractableComponent"));
}

void AExcursionExit::Interact_Implementation(AActor* Interactor)
{
	UExcursionSubsystem* Excursion = UExcursionSubsystem::Get(this);

	if (!Excursion)
	{
		UE_LOG(LogNevergone, Warning,
			TEXT("[ExcursionExit] %s: no UExcursionSubsystem in this world"),
			*GetNameSafe(this));

		return;
	}

	if (Excursion->HasEnded())
	{
		return;
	}

	UE_LOG(LogNevergone, Log,
		TEXT("[ExcursionExit] %s used by %s"),
		*GetNameSafe(this), *GetNameSafe(Interactor));

	const APawn* Leaver = Cast<APawn>(Interactor);

	// A player is asked first: nobody comes back to a building they left.
	if (AExplorationPlayerController* Player = Leaver ? Cast<AExplorationPlayerController>(Leaver->GetController()) : nullptr)
	{
		Player->AskToLeave();
		return;
	}

	Excursion->ExitExcursion();
}
