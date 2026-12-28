// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "InterfaceWidget.generated.h"

class FInterfacePen;
class UInterfaceStyle;

DECLARE_DELEGATE_OneParam(FOnInterfacePaint, FInterfacePen&);

// ---------------------------------------------------------------------------
// UInterfaceWidget
//
// A sheet over the whole viewport that asks its owner to draw on it, every
// frame. It takes no input: who draws knows where things are.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API UInterfaceWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	// Null without a local player, or before Slate is there.
	static UInterfaceWidget* Show(APlayerController* Player, int32 ZOrder);

	FOnInterfacePaint OnInterfacePaint;

	// The keys named on screen are the gamepad's.
	bool bGamepad = false;

	// A point of the viewport, in pixels, where the sheet was last drawn.
	FVector2D FromPixels(const FVector2D& Pixels) const { return Pixels * UnitsPerPixel; }

protected:

	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:

	UPROPERTY(Transient) TObjectPtr<const UInterfaceStyle> Style;

	mutable float UnitsPerPixel = 1.0f;
};
