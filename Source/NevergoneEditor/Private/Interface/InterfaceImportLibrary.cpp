// Copyright Xyzto Works

#include "Interface/InterfaceImportLibrary.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/FontFace.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

bool UInterfaceImportLibrary::ImportFontFace(const FString& File, const FString& PackageName)
{
	TArray<uint8> Bytes;

	if (!FFileHelper::LoadFileToArray(Bytes, *File) || Bytes.IsEmpty())
	{
		return false;
	}

	UPackage* Package = CreatePackage(*PackageName);

	// The one there before is replaced, and a package half loaded cannot be saved.
	Package->FullyLoad();

	UFontFace* Face = NewObject<UFontFace>(Package, *FPackageName::GetShortName(PackageName), RF_Public | RF_Standalone);
	Face->InitializeFromBulkData(File, EFontHinting::Default, Bytes.GetData(), Bytes.Num());

	FAssetRegistryModule::AssetCreated(Face);

	FSavePackageArgs Args;
	Args.TopLevelFlags = RF_Public | RF_Standalone;

	return UPackage::SavePackage(Package, Face, *FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension()), Args);
}
