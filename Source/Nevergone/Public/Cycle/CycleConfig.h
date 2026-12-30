// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Cycle/CycleRules.h"
#include "Engine/DataAsset.h"
#include "CycleConfig.generated.h"

class UBuildingConfig;
class UContainerDefinition;
class UItemDefinition;
class ULootTable;
class USoundBase;
class UStaticMesh;

// Something the group has in the shelter, over the night's own level.
USTRUCT(BlueprintType)
struct NEVERGONE_API FCycleProp
{
	GENERATED_BODY()

	// A key of UCycleConfig::Meshes.
	UPROPERTY(EditAnywhere, Category = "Cycle") FName Mesh;

	UPROPERTY(EditAnywhere, Category = "Cycle") FTransform Where;

	// Stops people, zombies and their paths.
	UPROPERTY(EditAnywhere, Category = "Cycle") bool bSolid = true;
};

// ---------------------------------------------------------------------------
// UCycleConfig
//
// The numbers and the assets of a campaign. Made by
// Scripts/cycle/build_assets.py, which starts from the defaults of
// CycleRules.cpp: a number meant to stay goes there.
// ---------------------------------------------------------------------------
UCLASS(BlueprintType)
class NEVERGONE_API UCycleConfig : public UDataAsset
{
	GENERATED_BODY()

public:

	// The one in the project settings. Never null: without the asset, one with
	// the defaults, and an Error in the log.
	static const UCycleConfig* Get();

	// The item that stands for something the rules know by name, or whose path
	// the name is. Null when there is none.
	UItemDefinition* FindItem(FName Id) const;

	// The other way round.
	FName GetItemId(const UItemDefinition* Item) const;

	// What the screens call it.
	FText GetItemName(FName Id) const;

	UPROPERTY(EditAnywhere, Category = "Cycle", meta = (ShowOnlyInnerProperties)) FCycleNumbers Numbers;

	// By the names of CycleItems.
	UPROPERTY(EditAnywhere, Category = "Cycle") TMap<FName, TSoftObjectPtr<UItemDefinition>> Items;

	// What a container may hold in a campaign besides its share of
	// FCyclePlace::Holds. For one placed by hand, instead of what it has of its
	// own.
	UPROPERTY(EditAnywhere, Category = "Cycle") TSoftObjectPtr<ULootTable> Loot;

	// The kind of container those are.
	UPROPERTY(EditAnywhere, Category = "Cycle") TSoftObjectPtr<UContainerDefinition> Container;

	// The level the shelter is in, by day and by night.
	UPROPERTY(EditAnywhere, Category = "Cycle", meta = (AllowedClasses = "/Script/Engine.World")) FSoftObjectPath ShelterLevel;

	UPROPERTY(EditAnywhere, Category = "Cycle", meta = (AllowedClasses = "/Script/Engine.World")) FSoftObjectPath ExcursionLevel;

	// What the places of the city are built from.
	UPROPERTY(EditAnywhere, Category = "Cycle") TSoftObjectPtr<UBuildingConfig> Building;

	UPROPERTY(EditAnywhere, Category = "Cycle") TArray<FCycleProp> Props;

	// Where each one is in the morning, the player's first.
	UPROPERTY(EditAnywhere, Category = "Cycle") TArray<FTransform> Places;

	UPROPERTY(EditAnywhere, Category = "Cycle") TMap<FName, TObjectPtr<UStaticMesh>> Meshes;

	UPROPERTY(EditAnywhere, Category = "Cycle") TMap<FName, TObjectPtr<USoundBase>> Sounds;

	UStaticMesh* Mesh(FName Name) const;
	USoundBase* Sound(FName Name) const;
};
