// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Widgets/ExcursionResultWidget.h"
#include "CycleResultWidget.generated.h"

class UTextBlock;
class UVerticalBox;

// ---------------------------------------------------------------------------
// UCycleResultWidget
//
// The end-of-excursion screen a campaign falls back on while the exploration
// controller has no layout of its own set (ExcursionResultWidgetClass):
// without a screen to confirm there would be no way home. Same words, plain
// look, laid out in code.
// ---------------------------------------------------------------------------
UCLASS(NotBlueprintable)
class NEVERGONE_API UCycleResultWidget : public UExcursionResultWidget
{
	GENERATED_BODY()

protected:

	virtual void NativeOnInitialized() override;

private:

	UTextBlock* AddText(UVerticalBox& Column, int32 Size, const FLinearColor& Colour, float Above, const FText& Text = FText::GetEmpty());
};
