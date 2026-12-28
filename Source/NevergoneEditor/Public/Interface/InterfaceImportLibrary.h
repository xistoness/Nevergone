// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "InterfaceImportLibrary.generated.h"

// What Scripts/interface/build_assets.py cannot do by itself.
UCLASS()
class NEVERGONEEDITOR_API UInterfaceImportLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:

	// Makes and saves a font face from a .ttf. The engine's import factory asks
	// Slate to forget its fonts, and there is no Slate in a commandlet.
	UFUNCTION(BlueprintCallable, Category = "Interface")
	static bool ImportFontFace(const FString& File, const FString& PackageName);
};
