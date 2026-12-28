// Copyright Xyzto Works

#include "ExcursionValidationCommandlet.h"

#include "ExcursionContent.h"
#include "ExcursionValidationSettings.h"
#include "Nevergone.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Editor.h"
#include "EditorValidatorSubsystem.h"
#include "Engine/Brush.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "UObject/StrongObjectPtr.h"

UExcursionValidationCommandlet::UExcursionValidationCommandlet()
{
	IsClient = false;
	IsServer = false;
	IsEditor = true;
	LogToConsole = true;
}

int32 UExcursionValidationCommandlet::Main(const FString& Params)
{
	IAssetRegistry::GetChecked().SearchAllAssets(true);

	const TArray<FAssetData> Assets = ExcursionContent::GatherAssets();

	int32 New = 0;

	// A partitioned level comes without its actors unless they are asked for.
	TArray<TStrongObjectPtr<UObject>> Maps;

	for (const FAssetData& Asset : Assets)
	{
		if (!ExcursionContent::IsMap(Asset))
		{
			continue;
		}

		UWorld* World = Cast<UWorld>(Asset.GetAsset({ ULevel::LoadAllExternalObjectsTag }));

		Maps.Emplace(World);

		int32 Bodies = 0;

		for (const AActor* Actor : World ? World->PersistentLevel->Actors : TArray<TObjectPtr<AActor>>())
		{
			Bodies += Actor && !Actor->IsA<ABrush>() && Actor->FindComponentByClass<UPrimitiveComponent>() ? 1 : 0;
		}

		UE_LOG(LogNevergone, Display, TEXT("[ExcursionValidation] %s: %d actors to check"), *Asset.PackageName.ToString(), Bodies);

		if (Bodies == 0)
		{
			++New;

			UE_LOG(LogNevergone, Display, TEXT("[ExcursionValidation] FAULT %s: opened with nothing in it, so nothing in it was checked"), *Asset.PackageName.ToString());
		}
	}

	if (Maps.Num() != GetDefault<UExcursionValidationSettings>()->Maps.Num())
	{
		++New;

		UE_LOG(LogNevergone, Display, TEXT("[ExcursionValidation] FAULT a map of the settings does not exist"));
	}

	FValidateAssetsSettings Settings;
	Settings.bCollectPerAssetDetails = true;
	Settings.bSilent = true;
	Settings.bSkipExcludedDirectories = false;
	Settings.ValidationUsecase = EDataValidationUsecase::Commandlet;

	// Only what a validator says. What loading an asset logs is not new here.
	Settings.bCaptureAssetLoadLogs = false;
	Settings.bCaptureLogsDuringValidation = false;

	FValidateAssetsResults Results;

	GEditor->GetEditorSubsystem<UEditorValidatorSubsystem>()->ValidateAssetsWithSettings(Assets, Settings, Results);

	const TArray<FKnownContentFault>& Known = GetDefault<UExcursionValidationSettings>()->KnownFaults;

	TSet<int32> Seen;

	for (const TPair<FString, FValidateAssetsDetails>& Asset : Results.AssetsDetails)
	{
		for (const FText& Error : Asset.Value.ValidationErrors)
		{
			const FString Message = Error.ToString();
			const FString Package = Asset.Value.PackageName.ToString();

			const int32 Index = Known.IndexOfByPredicate([&](const FKnownContentFault& Each) { return Each.Package == Package && Message.Contains(Each.Message); });

			if (Index != INDEX_NONE)
			{
				Seen.Add(Index);
			}
			else
			{
				++New;
			}

			UE_LOG(LogNevergone, Display, TEXT("[ExcursionValidation] %s %s: %s"), Index != INDEX_NONE ? TEXT("KNOWN") : TEXT("FAULT"), *Package, *Message);
		}
	}

	// One that was corrected would hide the next.
	for (int32 Index = 0; Index < Known.Num(); ++Index)
	{
		if (!Seen.Contains(Index))
		{
			++New;

			UE_LOG(LogNevergone, Display, TEXT("[ExcursionValidation] FAULT %s: listed as known (%s) and no longer there; take it off the list"), *Known[Index].Package, *Known[Index].Message);
		}
	}

	const bool bPassed = New == 0 && Results.NumChecked > 0;

	UE_LOG(LogNevergone, Display, TEXT("[ExcursionValidation] VALIDATION: %s (%d assets, %d known faults, %d to correct)"),
		bPassed ? TEXT("PASS") : TEXT("FAIL"), Results.NumChecked, Seen.Num(), New);

	return bPassed ? 0 : 1;
}
