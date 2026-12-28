// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "EditorValidatorBase.h"
#include "ExcursionValidators.generated.h"

// What muffles noise: the components of an actor Blueprint, inherited ones
// included, and of every actor of an excursion map.
UCLASS()
class UExcursionCollisionValidator : public UEditorValidatorBase
{
	GENERATED_BODY()

public:

	virtual bool CanValidateAsset_Implementation(const FAssetData& InAssetData, UObject* InObject, FDataValidationContext& InContext) const override;
	virtual EDataValidationResult ValidateLoadedAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& Context) override;
};

// Every montage the code plays on somebody has its slot in the anim Blueprint
// of whoever receives it. Checked from either end: the montage, the anim
// Blueprint, the enemy type or the character.
UCLASS()
class UExcursionMontageValidator : public UEditorValidatorBase
{
	GENERATED_BODY()

public:

	virtual bool CanValidateAsset_Implementation(const FAssetData& InAssetData, UObject* InObject, FDataValidationContext& InContext) const override;
	virtual EDataValidationResult ValidateLoadedAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& Context) override;
};

// Whoever can die has a physics asset to fall with, and a death montage that
// ends: its last frame is the pose a body keeps when physics fails.
UCLASS()
class UExcursionBodyValidator : public UEditorValidatorBase
{
	GENERATED_BODY()

public:

	virtual bool CanValidateAsset_Implementation(const FAssetData& InAssetData, UObject* InObject, FDataValidationContext& InContext) const override;
	virtual EDataValidationResult ValidateLoadedAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& Context) override;
};
