// Copyright Xyzto Works

#include "Level/WorldItemActor.h"

#include "ActorComponents/InteractableComponent.h"
#include "ActorComponents/SaveableComponent.h"
#include "Data/ItemDefinition.h"
#include "EngineTools/CollisionChannels.h"
#include "World/InventorySubsystem.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"

// ---------------------------------------------------------------------------
// Construction
// ---------------------------------------------------------------------------

AWorldItemActor::AWorldItemActor()
{
    PrimaryActorTick.bCanEverTick = false;

    InteractionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionSphere"));
    InteractionSphere->SetSphereRadius(80.f);

    // Collision setup:
    // - QueryAndPhysics so overlap events fire and line traces register hits.
    // - WorldDynamic object type matches interaction trace filters.
    // - Visibility / Camera ignored to avoid false positives.
    // - Interactable channel blocked so interaction line traces hit this sphere.
    // - All other channels overlapped.
    InteractionSphere->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    InteractionSphere->SetCollisionObjectType(ECC_WorldDynamic);
    InteractionSphere->SetCollisionResponseToAllChannels(ECR_Overlap);
    InteractionSphere->SetCollisionResponseToChannel(ECC_Visibility,        ECR_Ignore);
    InteractionSphere->SetCollisionResponseToChannel(ECC_Camera,            ECR_Ignore);
    InteractionSphere->SetCollisionResponseToChannel(NevergoneCollision::Interactable, ECR_Block);
    RootComponent = InteractionSphere;

    PickupMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PickupMesh"));
    PickupMesh->SetupAttachment(RootComponent);
    PickupMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    Nameplate = CreateDefaultSubobject<UWidgetComponent>(TEXT("Nameplate"));
    Nameplate->SetupAttachment(RootComponent);
    Nameplate->SetRelativeLocation(FVector(0.f, 0.f, 100.f));
    Nameplate->SetWidgetSpace(EWidgetSpace::Screen);
    Nameplate->SetDrawSize(FVector2D(200.f, 40.f));

    InteractableComponent = CreateDefaultSubobject<UInteractableComponent>(TEXT("InteractableComponent"));

    SaveableComponent = CreateDefaultSubobject<USaveableComponent>(TEXT("SaveableComponent"));
}

// ---------------------------------------------------------------------------
// Lifecycle
// ---------------------------------------------------------------------------

void AWorldItemActor::BeginPlay()
{
    Super::BeginPlay();
    RefreshVisuals();
}

// ---------------------------------------------------------------------------
// Item setup
// ---------------------------------------------------------------------------

void AWorldItemActor::SetItemDefinition(UItemDefinition* InItemDef)
{
    if (!InItemDef)
    {
        UE_LOG(LogTemp, Warning, TEXT("[WorldItemActor] SetItemDefinition: called with null."));
        return;
    }

    ItemDefinition = InItemDef;
    RefreshVisuals();

    UE_LOG(LogTemp, Log, TEXT("[WorldItemActor] ItemDefinition set to '%s'."),
        *InItemDef->DisplayName.ToString());
}

UItemDefinition* AWorldItemActor::GetItemDefinition() const
{
    return ItemDefinition.Get();
}

void AWorldItemActor::InitializeAsDroppedItem(UItemDefinition* InItemDef, int32 InWear)
{
    if (!InItemDef)
    {
        UE_LOG(LogTemp, Warning, TEXT("[WorldItemActor] InitializeAsDroppedItem: called with null."));
        return;
    }

    Wear = InWear;

    SetItemDefinition(InItemDef);

    UE_LOG(LogTemp, Log, TEXT("[WorldItemActor] InitializeAsDroppedItem: '%s', wear=%d."),
        *InItemDef->DisplayName.ToString(), Wear);
}

void AWorldItemActor::RefreshVisuals()
{
    UItemDefinition* Def = ItemDefinition.Get();
    if (!Def) return;
    BP_OnVisualsReady(Def);
}

// ---------------------------------------------------------------------------
// IInteractable
// ---------------------------------------------------------------------------

void AWorldItemActor::Interact_Implementation(AActor* Interactor)
{
    UE_LOG(LogTemp, Log, TEXT("[WorldItemActor] Interact called by '%s'."),
        Interactor ? *Interactor->GetName() : TEXT("null"));
    PickUp(Interactor);
}

void AWorldItemActor::PickUp(AActor* Interactor)
{
    UItemDefinition* Def = ItemDefinition.LoadSynchronous();
    if (!Def)
    {
        UE_LOG(LogTemp, Warning, TEXT("[WorldItemActor] PickUp: ItemDefinition could not be loaded."));
        Destroy();
        return;
    }

    UInventorySubsystem* Inventory = GetGameInstance()
        ? GetGameInstance()->GetSubsystem<UInventorySubsystem>()
        : nullptr;

    if (!Inventory)
    {
        UE_LOG(LogTemp, Warning, TEXT("[WorldItemActor] PickUp: InventorySubsystem not found."));
        return;
    }

    const EInventoryResult Result = Inventory->AddWornItem(Def, 1, { Wear });
    if (Result == EInventoryResult::Success)
    {
        UE_LOG(LogTemp, Log, TEXT("[WorldItemActor] PickUp: '%s' added to inventory. Destroying actor."),
            *Def->DisplayName.ToString());

        Destroy();
    }
    else
    {
        UE_LOG(LogTemp, Log, TEXT("[WorldItemActor] PickUp: '%s' rejected by inventory — Result=%d."),
            *Def->DisplayName.ToString(), (int32)Result);
        BP_OnPickupFailed(Result);
    }
}

// ---------------------------------------------------------------------------
// ISaveParticipant
// ---------------------------------------------------------------------------

void AWorldItemActor::OnPostRestore_Implementation()
{
    RefreshVisuals();
}
