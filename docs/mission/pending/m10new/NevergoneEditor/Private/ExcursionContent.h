// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "AssetRegistry/AssetData.h"

class UAnimMontage;
class UBlueprint;
class USkeletalMesh;

// A montage the code plays on somebody of the excursion.
struct FMontageUse
{
	const UAnimMontage* Montage = nullptr;

	// Whose body: the anim class that receives it, and where it came from (an
	// enemy type or a Blueprint).
	const UClass* AnimClass = nullptr;
	const UObject* Receiver = nullptr;

	// Who asks for it, and for what.
	const UObject* Source = nullptr;
	FString Moment;

	// The body stays in its last frame.
	bool bDeath = false;
};

// Somebody who can die in an excursion.
struct FMortalBody
{
	const USkeletalMesh* Mesh = nullptr;
	const UObject* Source = nullptr;
};

// ---------------------------------------------------------------------------
// ExcursionContent
//
// Which assets are the excursion's, and what the code asks of them.
//
// The excursion's: every UExplorationEnemyDefinition; every Blueprint whose
// native class is one of the actors the excursion is made of; the maps in
// UExcursionValidationSettings, with every actor in them; and the anim
// Blueprints, montages and meshes those point at. Nothing else: not the
// night's, not the store packages.
// ---------------------------------------------------------------------------
namespace ExcursionContent
{
	bool IsMap(const FAssetData& Asset);

	// Blueprints of the excursion's actors.
	bool IsActorBlueprint(const UObject* Asset);

	// Everything to check without anybody saving it.
	TArray<FAssetData> GatherAssets();

	TArray<FMontageUse> GatherMontages();

	TArray<FMortalBody> GatherBodies();

	// The slots an anim class plays montages in.
	TArray<FName> GetGraphSlots(const UClass* AnimClass);
}
