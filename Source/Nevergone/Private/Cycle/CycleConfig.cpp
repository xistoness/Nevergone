// Copyright Xyzto Works

#include "Cycle/CycleConfig.h"

#include "Data/ContainerDefinition.h"
#include "Data/ItemDefinition.h"
#include "World/CycleAssetSettings.h"
#include "Nevergone.h"

#include "Engine/StaticMesh.h"
#include "Sound/SoundBase.h"

const UCycleConfig* UCycleConfig::Get()
{
	const TSoftObjectPtr<UCycleConfig>& Asset = GetDefault<UCycleAssetSettings>()->Config;

	if (const UCycleConfig* Loaded = Asset.LoadSynchronous())
	{
		return Loaded;
	}

	UE_LOG(LogNevergone, Error, TEXT("[CycleConfig] %s is missing; run Scripts/cycle/build_assets.py"), *Asset.ToString());

	return GetDefault<UCycleConfig>();
}

UItemDefinition* UCycleConfig::FindItem(FName Id) const
{
	if (const TSoftObjectPtr<UItemDefinition>* Item = Items.Find(Id))
	{
		return Item->LoadSynchronous();
	}

	return Id.ToString().StartsWith(TEXT("/")) ? Cast<UItemDefinition>(FSoftObjectPath(Id.ToString()).TryLoad()) : nullptr;
}

FName UCycleConfig::GetItemId(const UItemDefinition* Item) const
{
	const FSoftObjectPath Path(Item);

	for (const auto& Each : Items)
	{
		if (Each.Value.ToSoftObjectPath() == Path)
		{
			return Each.Key;
		}
	}

	return Item ? FName(*Path.ToString()) : NAME_None;
}

FText UCycleConfig::GetItemName(FName Id) const
{
	const UItemDefinition* Item = FindItem(Id);

	const FText Name = Item ? Item->DisplayName : FText::FromName(Id);

	// The shelter counts safeguards; the item has the name of the tool it is.
	return Id == CycleItems::Safeguard ? FText::Format(NSLOCTEXT("Cycle", "SafeguardItem", "Safeguard ({0})"), Name) : Name;
}

UStaticMesh* UCycleConfig::Mesh(FName Name) const
{
	const TObjectPtr<UStaticMesh>* Found = Meshes.Find(Name);

	if (!Found || !*Found)
	{
		UE_LOG(LogNevergone, Warning, TEXT("[CycleConfig] No mesh %s"), *Name.ToString());
		return nullptr;
	}

	return *Found;
}

USoundBase* UCycleConfig::Sound(FName Name) const
{
	const TObjectPtr<USoundBase>* Found = Sounds.Find(Name);

	return Found ? Found->Get() : nullptr;
}
