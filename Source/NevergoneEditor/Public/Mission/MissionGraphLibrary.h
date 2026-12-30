// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "MissionGraphLibrary.generated.h"

class UWidgetBlueprint;

// Temporary, for order 19.436 only: takes what left the code out of the widget Blueprints that stay.
// Driven by Scripts/mission/widgets.py; leaves with it.
UCLASS()
class UMissionGraphLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	// The hierarchy, one line per widget.
	UFUNCTION(BlueprintCallable, Category = "Mission")
	static TArray<FString> DumpTree(UWidgetBlueprint* Blueprint);

	// Removes the event nodes with these names (or of these widgets) and every node only they reach.
	// Returns what left, one line per node.
	UFUNCTION(BlueprintCallable, Category = "Mission")
	static TArray<FString> RemoveEvents(UWidgetBlueprint* Blueprint, const TArray<FName>& Events);

	// Removes these widgets with what hangs from them, and the calls made on them: the execution goes on
	// from the node before to the node after.
	UFUNCTION(BlueprintCallable, Category = "Mission")
	static TArray<FString> RemoveWidgets(UWidgetBlueprint* Blueprint, const TArray<FName>& Widgets);

	// Refreshes and compiles. Returns the errors and warnings.
	UFUNCTION(BlueprintCallable, Category = "Mission")
	static TArray<FString> Compile(UWidgetBlueprint* Blueprint);
};
