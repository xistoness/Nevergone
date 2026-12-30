// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "ActorComponents/UnitStatsComponent.h"
#include "Data/ActorSaveData.h"
#include "GameFramework/SaveGame.h"
#include "Data/PartyData.h"
#include "Data/ProgressionData.h"
#include "Data/ItemDefinition.h"
#include "Types/ItemTypes.h"
#include "MySaveGame.generated.h"

UCLASS()
class NEVERGONE_API UMySaveGame : public USaveGame
{
    GENERATED_BODY()

public:
    
    UPROPERTY(SaveGame)
    FString SaveSlotName;
    
    UPROPERTY(SaveGame)
    FPartyData PartyData;

    UPROPERTY(SaveGame)
    FProgressionData ProgressionData;

    // ---------------------------------------------------------------------------
    // Shared Inventory
    // ---------------------------------------------------------------------------

    // All items currently carried by the party. Up to 30 slots.
    // Items equipped by a character are NOT in this array — they live in
    // FPartyMemberData::EquipmentLoadout and are removed from inventory on equip.
    UPROPERTY(SaveGame)
    TArray<FInventoryEntry> SharedInventory;

    // Player preferred sort order — up to 4 stacked layers.
    // Applied in index order; ties in layer N fall through to layer N+1.
    UPROPERTY(SaveGame)
    TArray<FInventorySortLayer> InventorySortLayers;
    
    UPROPERTY(SaveGame)
    TMap<FName, bool> GlobalFlags;
    
    UPROPERTY(SaveGame)
    TMap<FName, FLevelSaveData> SavedActorsByLevel;
    
    // Display name shown in the Load Game list (e.g. "Floor 3 — Encounter 2")
    UPROPERTY(SaveGame)
    FString SaveDisplayName;
 
    // Total playtime in seconds — increment this in your game loop
    UPROPERTY(SaveGame)
    float PlaytimeSeconds = 0.f;
 
    // UTC timestamp of when this save was last written
    UPROPERTY(SaveGame)
    FDateTime LastSavedAt;
 
    // Which level the player was on when this was saved
    UPROPERTY(SaveGame)
    FName SavedLevelName = NAME_None;
};
