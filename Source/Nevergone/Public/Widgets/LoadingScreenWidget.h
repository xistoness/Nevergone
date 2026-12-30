// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LoadingScreenWidget.generated.h"

// ---------------------------------------------------------------------------
// ULoadingScreenWidget
//
// What stays on screen while a level opens: the dark, and one thing of the
// shelter in it. No words. Drawn with UInterfaceStyle over whatever the
// Blueprint has. Opening a level stops the game, so it does not move.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API ULoadingScreenWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	// Of UInterfaceStyle. None is only the dark.
	FName Picture;

	// Called when loading starts
	UFUNCTION(BlueprintCallable, Category="Loading")
	virtual void OnLoadingStarted();

	// Called when loading finishes
	UFUNCTION(BlueprintCallable, Category="Loading")
	virtual void OnLoadingFinished();

	// Optional: update tip text
	UFUNCTION(BlueprintImplementableEvent, Category="Loading")
	void UpdateTip(const FText& NewTip);

protected:

	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
};
