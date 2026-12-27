// Copyright Xyzto Works

#include "ExcursionValidators.h"

#include "Data/ExplorationEnemyDefinition.h"
#include "EngineTools/ExcursionContentRules.h"
#include "ExcursionContent.h"

#include "Animation/AnimBlueprint.h"
#include "Animation/AnimMontage.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/Blueprint.h"
#include "Engine/Level.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"


namespace
{
	// The kinds of asset both ends of a montage or of a body can be.
	bool IsCharacterContent(const UObject* Asset)
	{
		return Asset && (Asset->IsA<UExplorationEnemyDefinition>() || Asset->IsA<UAnimBlueprint>() || Asset->IsA<UAnimMontage>()
			|| Asset->IsA<USkeletalMesh>() || ExcursionContent::IsActorBlueprint(Asset));
	}

	bool IsAbout(const FMontageUse& Use, const UObject* Asset)
	{
		return Use.Montage == Asset || Use.Source == Asset || Use.Receiver == Asset || (Use.AnimClass && Use.AnimClass->ClassGeneratedBy == Asset);
	}
}

// ---------------------------------------------------------------------------
// Collision
// ---------------------------------------------------------------------------

bool UExcursionCollisionValidator::CanValidateAsset_Implementation(const FAssetData& InAssetData, UObject* InObject, FDataValidationContext& InContext) const
{
	return ExcursionContent::IsActorBlueprint(InObject) || (InObject && InObject->IsA<UWorld>() && ExcursionContent::IsMap(InAssetData));
}

EDataValidationResult UExcursionCollisionValidator::ValidateLoadedAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& Context)
{
	bool bFailed = false;

	const auto Check = [&](const AActor& Actor, const UActorComponent* Component, const FString& Where)
	{
		const UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(Component);

		if (const FString Fault = Primitive ? ExcursionContentRules::ExplainNoiseOcclusion(Actor, *Primitive) : FString(); !Fault.IsEmpty())
		{
			bFailed = true;

			AssetFails(InAsset, FText::FromString(Where + Fault));
		}
	};

	if (const UBlueprint* Blueprint = Cast<UBlueprint>(InAsset))
	{
		TArray<const UActorComponent*> Components;

		AActor::GetActorClassDefaultComponents(Blueprint->GeneratedClass.Get(), UActorComponent::StaticClass(), Components);

		for (const UActorComponent* Component : Components)
		{
			Check(*GetDefault<AActor>(Blueprint->GeneratedClass), Component, FString());
		}
	}
	else if (const UWorld* World = Cast<UWorld>(InAsset))
	{
		for (const AActor* Actor : World->PersistentLevel->Actors)
		{
			if (!Actor || Actor->IsEditorOnly())
			{
				continue;
			}

			for (const UActorComponent* Component : Actor->GetComponents())
			{
				Check(*Actor, Component, Actor->GetActorLabel() + TEXT(": "));
			}
		}
	}

	if (!bFailed)
	{
		AssetPasses(InAsset);
	}

	return GetValidationResult();
}

// ---------------------------------------------------------------------------
// Montages
// ---------------------------------------------------------------------------

bool UExcursionMontageValidator::CanValidateAsset_Implementation(const FAssetData& InAssetData, UObject* InObject, FDataValidationContext& InContext) const
{
	return IsCharacterContent(InObject);
}

EDataValidationResult UExcursionMontageValidator::ValidateLoadedAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& Context)
{
	bool bFailed = false;

	for (const FMontageUse& Use : ExcursionContent::GatherMontages())
	{
		if (!IsAbout(Use, InAsset))
		{
			continue;
		}

		TArray<FName> Slots;

		for (const FSlotAnimationTrack& Track : Use.Montage->SlotAnimTracks)
		{
			Slots.AddUnique(Track.SlotName);
		}

		for (const FName Slot : ExcursionContentRules::FindMissingSlots(Slots, ExcursionContent::GetGraphSlots(Use.AnimClass)))
		{
			bFailed = true;

			AssetFails(InAsset, FText::FromString(FString::Printf(TEXT("%s, played by %s for %s on %s, uses slot %s, and %s plays no such slot: the montage would be ignored"),
				*GetNameSafe(Use.Montage), *GetNameSafe(Use.Source), *Use.Moment, *GetNameSafe(Use.Receiver), *Slot.ToString(), *GetNameSafe(Use.AnimClass))));
		}
	}

	if (!bFailed)
	{
		AssetPasses(InAsset);
	}

	return GetValidationResult();
}

// ---------------------------------------------------------------------------
// Bodies
// ---------------------------------------------------------------------------

bool UExcursionBodyValidator::CanValidateAsset_Implementation(const FAssetData& InAssetData, UObject* InObject, FDataValidationContext& InContext) const
{
	return IsCharacterContent(InObject);
}

EDataValidationResult UExcursionBodyValidator::ValidateLoadedAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& Context)
{
	bool bFailed = false;

	for (const FMortalBody& Body : ExcursionContent::GatherBodies())
	{
		if ((Body.Source == InAsset || Body.Mesh == InAsset) && !Body.Mesh->GetPhysicsAsset())
		{
			bFailed = true;

			AssetFails(InAsset, FText::FromString(FString::Printf(TEXT("%s, used by %s, has no physics asset: whoever dies with it does not fall"),
				*GetNameSafe(Body.Mesh), *GetNameSafe(Body.Source))));
		}
	}

	TSet<const UAnimMontage*> Told;

	for (const FMontageUse& Use : ExcursionContent::GatherMontages())
	{
		if (Use.bDeath && (Use.Source == InAsset || Use.Montage == InAsset) && !Told.Contains(Use.Montage) && ExcursionContentRules::NeverEnds(*Use.Montage))
		{
			Told.Add(Use.Montage);

			bFailed = true;

			AssetFails(InAsset, FText::FromString(FString::Printf(TEXT("%s, played by %s for %s, ends in a loop: a body whose physics fails keeps its last frame"),
				*GetNameSafe(Use.Montage), *GetNameSafe(Use.Source), *Use.Moment)));
		}
	}

	if (!bFailed)
	{
		AssetPasses(InAsset);
	}

	return GetValidationResult();
}

