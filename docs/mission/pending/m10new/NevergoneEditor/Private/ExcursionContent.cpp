// Copyright Xyzto Works

#include "ExcursionContent.h"

#include "ActorComponents/ExcursionStrikeComponent.h"
#include "ActorComponents/ExcursionThrowComponent.h"
#include "Actors/ContainerActor.h"
#include "Actors/Door.h"
#include "Actors/ExcursionDevice.h"
#include "Actors/ExcursionExit.h"
#include "Actors/ExcursionScentBait.h"
#include "Actors/ExcursionThrowable.h"
#include "Actors/KnockableProp.h"
#include "Characters/ExcursionSurvivorNPC.h"
#include "Characters/ExplorationEnemyCharacter.h"
#include "Characters/NevergoneCharacter.h"
#include "Data/ExplorationEnemyDefinition.h"
#include "ExcursionValidationSettings.h"
#include "Level/WorldItemActor.h"

#include "Animation/AnimBlueprintGeneratedClass.h"
#include "Animation/AnimMontage.h"
#include "AnimNodes/AnimNode_Slot.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Blueprint.h"
#include "Engine/SkeletalMesh.h"

namespace
{
	const TArray<UClass*>& GetActorClasses()
	{
		static const TArray<UClass*> Classes = { AExplorationEnemyCharacter::StaticClass(), AExcursionSurvivorNPC::StaticClass(), ANevergoneCharacter::StaticClass(),
			ADoor::StaticClass(), AContainerActor::StaticClass(), AWorldItemActor::StaticClass(), AExcursionDevice::StaticClass(), AExcursionExit::StaticClass(),
			AExcursionScentBait::StaticClass(), AExcursionThrowable::StaticClass(), AKnockableProp::StaticClass() };

		return Classes;
	}

	// Blueprints whose native class is, or comes from, one of these.
	TArray<FAssetData> FindBlueprints(const TArray<UClass*>& Bases)
	{
		TArray<FAssetData> All;

		IAssetRegistry::GetChecked().GetAssetsByClass(UBlueprint::StaticClass()->GetClassPathName(), All, false);

		return All.FilterByPredicate([&Bases](const FAssetData& Asset)
		{
			FString Native;

			if (!Asset.PackagePath.ToString().StartsWith(TEXT("/Game")) || !Asset.GetTagValue(FBlueprintTags::NativeParentClassPath, Native))
			{
				return false;
			}

			const UClass* Class = FindObject<UClass>(nullptr, *FPackageName::ExportTextPathToObjectPath(Native));

			return Class && Bases.ContainsByPredicate([Class](const UClass* Base) { return Class->IsChildOf(Base); });
		});
	}

	TArray<UClass*> LoadClasses(UClass* Base)
	{
		TArray<UClass*> Classes;

		for (const FAssetData& Asset : FindBlueprints({ Base }))
		{
			if (const UBlueprint* Blueprint = Cast<UBlueprint>(Asset.GetAsset()); Blueprint && Blueprint->GeneratedClass)
			{
				Classes.Add(Blueprint->GeneratedClass);
			}
		}

		return Classes;
	}

	TArray<const UExplorationEnemyDefinition*> LoadEnemyTypes()
	{
		TArray<FAssetData> Assets;

		IAssetRegistry::GetChecked().GetAssetsByClass(UExplorationEnemyDefinition::StaticClass()->GetClassPathName(), Assets, true);

		TArray<const UExplorationEnemyDefinition*> Types;

		for (const FAssetData& Asset : Assets)
		{
			if (const UExplorationEnemyDefinition* Type = Cast<UExplorationEnemyDefinition>(Asset.GetAsset()))
			{
				Types.Add(Type);
			}
		}

		return Types;
	}

	const USkeletalMeshComponent* GetBody(const UClass* Class)
	{
		const ACharacter* Default = Class ? Cast<ACharacter>(Class->GetDefaultObject()) : nullptr;

		return Default ? Default->GetMesh() : nullptr;
	}

	const UObject* GetAsset(const UClass* Class)
	{
		return Class->ClassGeneratedBy ? Class->ClassGeneratedBy.Get() : static_cast<const UObject*>(Class);
	}
}

bool ExcursionContent::IsMap(const FAssetData& Asset)
{
	return GetDefault<UExcursionValidationSettings>()->Maps.ContainsByPredicate([&Asset](const FSoftObjectPath& Map) { return Map.GetLongPackageFName() == Asset.PackageName; });
}

bool ExcursionContent::IsActorBlueprint(const UObject* Asset)
{
	const UBlueprint* Blueprint = Cast<UBlueprint>(Asset);

	return Blueprint && Blueprint->GeneratedClass && GetActorClasses().ContainsByPredicate([Blueprint](const UClass* Base) { return Blueprint->GeneratedClass->IsChildOf(Base); });
}

TArray<FAssetData> ExcursionContent::GatherAssets()
{
	TArray<FAssetData> Assets = FindBlueprints(GetActorClasses());

	for (const UExplorationEnemyDefinition* Type : LoadEnemyTypes())
	{
		Assets.Add(FAssetData(Type));
	}

	for (const FSoftObjectPath& Map : GetDefault<UExcursionValidationSettings>()->Maps)
	{
		Assets.Add(IAssetRegistry::GetChecked().GetAssetByObjectPath(Map));
	}

	return Assets;
}

TArray<FMontageUse> ExcursionContent::GatherMontages()
{
	TArray<FMontageUse> Uses;

	const TArray<UClass*> Players = LoadClasses(ANevergoneCharacter::StaticClass());
	const TArray<UClass*> Survivors = LoadClasses(AExcursionSurvivorNPC::StaticClass());

	const auto Add = [&Uses](const UAnimMontage* Montage, const UClass* AnimClass, const UObject* Receiver, const UObject* Source, const TCHAR* Moment, bool bDeath)
	{
		if (Montage)
		{
			Uses.Add({ Montage, AnimClass, Receiver, Source, Moment, bDeath });
		}
	};

	const auto AddToAll = [&Add](const UAnimMontage* Montage, const TArray<UClass*>& Receivers, const UObject* Source, const TCHAR* Moment, bool bDeath)
	{
		for (const UClass* Each : Receivers)
		{
			if (const USkeletalMeshComponent* Body = GetBody(Each))
			{
				Add(Montage, Body->GetAnimClass(), GetAsset(Each), Source, Moment, bDeath);
			}
		}
	};

	for (const UExplorationEnemyDefinition* Type : LoadEnemyTypes())
	{
		for (const FExplorationEnemyVisualVariant& Variant : Type->VisualVariants)
		{
			if (!Variant.IsUsable())
			{
				continue;
			}

			const UClass* Anim = Variant.AnimClass.LoadSynchronous();
			const UObject* Mesh = Variant.Mesh.LoadSynchronous();

			const auto Own = [&](const UAnimMontage* Montage, const TCHAR* Moment, bool bDeath = false) { Add(Montage, Anim, Mesh, Type, Moment, bDeath); };

			Own(Type->SuspicionSignal.Montage, TEXT("the suspicion signal"));
			Own(Type->InvestigationSignal.Montage, TEXT("the investigation signal"));
			Own(Type->ChaseSignal.Montage, TEXT("the scream"));
			Own(Type->GiveUpSignal.Montage, TEXT("giving up"));
			Own(Type->SniffSignal.Montage, TEXT("sniffing"));
			Own(Type->EatSignal.Montage, TEXT("eating"));
			Own(Type->KnockSignal.Montage, TEXT("knocking at a door"));
			Own(Type->BreakSignal.Montage, TEXT("breaking a door"));
			Own(Type->StaggerMontage, TEXT("being struck"));
			Own(Type->SafeguardAnimation.EnemyMontage, TEXT("dying by a safeguard"), true);
			Own(Type->BiteAnimation.EnemyMontage, TEXT("biting"));
			Own(Type->KillAnimation.EnemyMontage, TEXT("killing"));
			Own(Type->DevourFollowerAnimation.EnemyMontage, TEXT("devouring a follower"));
		}

		AddToAll(Type->SafeguardAnimation.VictimMontage, Players, Type, TEXT("using a safeguard"), false);
		AddToAll(Type->BiteAnimation.VictimMontage, Players, Type, TEXT("being bitten"), false);
		AddToAll(Type->KillAnimation.VictimMontage, Players, Type, TEXT("being killed"), true);
		AddToAll(Type->DevourFollowerAnimation.VictimMontage, Survivors, Type, TEXT("being devoured"), true);
	}

	for (UClass* Class : Players)
	{
		TArray<const UActorComponent*> Components;

		AActor::GetActorClassDefaultComponents(Class, UActorComponent::StaticClass(), Components);

		for (const UActorComponent* Component : Components)
		{
			if (const UExcursionThrowComponent* Throw = Cast<UExcursionThrowComponent>(Component))
			{
				AddToAll(Throw->GetThrowMontage(), { Class }, GetAsset(Class), TEXT("throwing"), false);
			}
			else if (const UExcursionStrikeComponent* Strike = Cast<UExcursionStrikeComponent>(Component))
			{
				AddToAll(Strike->GetStrikeMontage(), { Class }, GetAsset(Class), TEXT("striking"), false);
			}
		}
	}

	for (UClass* Class : Survivors)
	{
		AddToAll(GetDefault<AExcursionSurvivorNPC>(Class)->GetHoldDoorMontage(), { Class }, GetAsset(Class), TEXT("holding a door"), false);
	}

	return Uses;
}

TArray<FMortalBody> ExcursionContent::GatherBodies()
{
	TArray<FMortalBody> Bodies;

	for (const UExplorationEnemyDefinition* Type : LoadEnemyTypes())
	{
		for (const FExplorationEnemyVisualVariant& Variant : Type->VisualVariants)
		{
			Bodies.Add({ Variant.Mesh.LoadSynchronous(), Type });
		}
	}

	for (UClass* Base : { ANevergoneCharacter::StaticClass(), AExcursionSurvivorNPC::StaticClass() })
	{
		for (const UClass* Class : LoadClasses(Base))
		{
			if (const USkeletalMeshComponent* Body = GetBody(Class))
			{
				Bodies.Add({ Body->GetSkeletalMeshAsset(), GetAsset(Class) });
			}
		}
	}

	return Bodies.FilterByPredicate([](const FMortalBody& Body) { return Body.Mesh != nullptr; });
}

TArray<FName> ExcursionContent::GetGraphSlots(const UClass* AnimClass)
{
	TArray<FName> Slots;

	// The compiled graph: a node that is there but connected to nothing is not
	// in it.
	if (const UAnimBlueprintGeneratedClass* Class = Cast<UAnimBlueprintGeneratedClass>(AnimClass))
	{
		const UObject* Default = Class->GetDefaultObject();

		for (const FStructProperty* Property : Class->GetAnimNodeProperties())
		{
			if (Property->Struct->IsChildOf(FAnimNode_Slot::StaticStruct()))
			{
				Slots.AddUnique(Property->ContainerPtrToValuePtr<FAnimNode_Slot>(Default)->SlotName);
			}
		}
	}

	return Slots;
}
