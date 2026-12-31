// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interfaces/Interactable.h"
#include "Interfaces/SaveParticipant.h"
#include "Interfaces/ItemSource.h"
#include "Types/ContainerLook.h"
#include "Types/ItemTypes.h"
#include "ContainerActor.generated.h"

class USphereComponent;
class UContainerDefinition;
class UInteractableComponent;
class USaveableComponent;
class UItemDefinition;
class USoundBase;
class UStaticMesh;
struct FRolledLoot;

// ---------------------------------------------------------------------------
// AContainerActor
//
// Placed actor representing a chest, barrel, drawer, or any other in-world
// item storage. Implements:
//
//   - IInteractable   — opens the transfer UI when the player presses Interact
//   - ISaveParticipant — persists Items + bHasBeenLooted via SaveableComponent
//   - IItemSource     — exposes its contents to UItemContainerSubsystem
//
// First-open loot:
//   bHasBeenLooted starts false. On the first Interact, the optional loot
//   table on Definition is rolled once and the rolled items are added to
//   Items, then the flag is set. Save/restore preserves both Items and the
//   flag so future opens read the persisted state.
//
// No weight limit — see UContainerDefinition comment.
// ---------------------------------------------------------------------------
UCLASS(Blueprintable)
class NEVERGONE_API AContainerActor : public AActor,
                                      public IInteractable,
                                      public ISaveParticipant,
                                      public IItemSource
{
    GENERATED_BODY()

public:

    AContainerActor();

    // -----------------------------------------------------------------------
    // IInteractable
    // -----------------------------------------------------------------------
    virtual void Interact_Implementation(AActor* Interactor) override;

    // Until it is searched, and after that while something was left in it.
    virtual bool ShinesNearby() const override { return !bSearched || !Items.IsEmpty(); }

    // Everything a container placed by code needs. What is in it is given, so
    // opening it rolls nothing. Depth moves the body down to the floor.
    void Stock(UContainerDefinition* InDefinition, const FContainerLook& Look, double Depth, const TArray<FRolledLoot>& Contents);

    // More in it, as Stock does. Nothing else is rolled for it.
    void Put(const TArray<FRolledLoot>& Contents);

    // Exactly what it had in a visit before. Nothing else is rolled for it.
    void Restore(const TArray<FInventoryEntry>& Contents, bool bWasSearched);

    // Somebody opened it.
    bool IsSearched() const { return bSearched; }

    // Shut for whoever has less Skill than this (FExcursionAptitude): it rattles
    // and stays shut. Whoever has it opens it for good. The padlock of its look
    // shows it, or straps of Bar around the body. Call after Stock.
    void Lock(int32 Skill, int32 Straps, UStaticMesh* Bar, USoundBase* Rattle, USoundBase* Unlocked);

    // The Skill it asks for, or 0 when anybody can open it.
    int32 GetLock() const { return RequiredSkill; }

    // Moves the parts of its look, also while a screen pauses the world.
    void OnContainerOpen();
    void OnContainerClose();

    virtual void Tick(float DeltaSeconds) override;

    // -----------------------------------------------------------------------
    // ISaveParticipant
    // -----------------------------------------------------------------------
    virtual void WriteSaveData_Implementation(FActorSaveData& OutData) const override;
    virtual void ReadSaveData_Implementation(const FActorSaveData& InData) override;
    virtual void OnPostRestore_Implementation() override;

    // -----------------------------------------------------------------------
    // IItemSource
    // -----------------------------------------------------------------------
    virtual TArray<FInventoryEntry> GetItemEntries() const override { return Items; }
    virtual int32 GetMaxSlots() const override;
    virtual int32 GetUsedSlots() const override { return Items.Num(); }
    virtual bool HasItem(const UItemDefinition* ItemDef, int32 Quantity) const override;
    virtual bool CanAcceptItem(const UItemDefinition* ItemDef, int32 Quantity) const override;
    virtual EInventoryResult ReceiveTransfer(UItemDefinition* ItemDef, int32 Quantity, const TArray<int32>& Wear) override;
    virtual EInventoryResult ProvideTransfer(UItemDefinition* ItemDef, int32 Quantity, TArray<int32>& OutWear) override;
    virtual FText GetSourceDisplayName() const override;

    // -----------------------------------------------------------------------
    // Public read access used by the UI
    // -----------------------------------------------------------------------

    UFUNCTION(BlueprintPure, Category = "Container")
    UContainerDefinition* GetDefinition() const { return Definition; }

    // Sum of (Quantity * WeightPerUnit) across all entries.
    // Display-only — containers do not enforce a weight cap.
    UFUNCTION(BlueprintPure, Category = "Container")
    float GetTotalWeight() const;

    // -----------------------------------------------------------------------
    // Delegate fired after every successful AddItem / RemoveItem.
    // The transfer widget subscribes to refresh both panels.
    // -----------------------------------------------------------------------
    DECLARE_MULTICAST_DELEGATE(FOnContainerContentsChanged);
    FOnContainerContentsChanged OnContentsChanged;

protected:

    virtual void BeginPlay() override;
    
    // -----------------------------------------------------------------------
    // Blueprint functions for opening/closing the container if applicable
    // -----------------------------------------------------------------------
    UFUNCTION(BlueprintImplementableEvent, Category = "Container")
    void BP_ContainerOpen();
    
    UFUNCTION(BlueprintImplementableEvent, Category = "Container")
    void BP_ContainerClose();

    // Archetype reference. Required.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Container")
    TObjectPtr<UContainerDefinition> Definition;
    
    // Collision sphere for interaction detection.
    // Profile: QueryAndPhysics | ObjectType: WorldDynamic
    // Responses: Ignore Visibility/Camera, Overlap all others, Block Interactable.
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    USphereComponent* InteractionSphere;

    // Visual mesh. No collision — interaction is handled by InteractionSphere.
    // BP subclass must assign a mesh asset here.
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    UStaticMeshComponent* ContainerMesh;

    // Components — created in the constructor for editor visibility.
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Container")
    TObjectPtr<UInteractableComponent> InteractableComponent;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Container")
    TObjectPtr<USaveableComponent> SaveableComponent;

    // Persistent contents. SaveGame so it round-trips through FActorSaveData
    // when serialized via FObjectAndNameAsStringProxyArchive in WriteSaveData.
    UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Container")
    TArray<FInventoryEntry> Items;

    // True once the loot table has been rolled. Prevents re-rolling on every
    // load. Persisted with the actor.
    UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Container")
    bool bHasBeenLooted = false;

    // Shown by its shine alone.
    bool bSearched = false;

private:

    // Whether it opens for Interactor, with what is seen and heard either way.
    bool TryLock(const AActor* Interactor);

    void PlaceParts();

    // In the order of the look's parts.
    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> PartMeshes;

    UPROPERTY(Transient)
    FContainerLook Look;

    // From shut to open, 0 to 1, and where it is going.
    double Opening = 0.0;
    double OpeningGoal = 0.0;

    // The crate shaking in somebody's hands.
    void Shake();

    int32 RequiredSkill = 0;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> LockParts;

    UPROPERTY(Transient)
    TObjectPtr<USoundBase> RattleSound;

    UPROPERTY(Transient)
    TObjectPtr<USoundBase> UnlockedSound;

    FTimerHandle ShakeTimer;

    double ShakeStart = 0.0;

    // Called from Interact_Implementation on the first open. Idempotent.
    void EnsureInitialized();

    // Adds Quantity units of ItemDef to Items, merging into an existing stack
    // when one has room. Returns the post-mutation result code without
    // broadcasting OnContentsChanged — callers must broadcast themselves so
    // bulk operations can fire one event for many adds (e.g. EnsureInitialized).
    EInventoryResult AddInternal(UItemDefinition* ItemDef, int32 Quantity, const TArray<int32>& Wear = {});
};
