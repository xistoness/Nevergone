// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/SlateBrush.h"
#include "InterfaceStyle.generated.h"

class UFontFace;
class UMaterialInterface;
class UTexture2D;

// The two hands of the interface.
enum class EInterfaceFont : uint8
{
	// Chalk and pen. Always in capitals.
	Hand,

	// What people say, and the buttons.
	Print,
};

// ---------------------------------------------------------------------------
// UInterfaceStyle
//
// Every font, colour, texture and material of the interface. The one the
// screens read is /Game/Interface/DA_Interface, made by
// Scripts/interface/build_assets.py from these defaults. No screen has a
// colour or a font of its own.
// ---------------------------------------------------------------------------
UCLASS(BlueprintType)
class NEVERGONE_API UInterfaceStyle : public UDataAsset
{
	GENERATED_BODY()

public:

	UInterfaceStyle();

	// Never null: without the asset, plain fonts and no pictures.
	static const UInterfaceStyle* Get();

	// Size is the em, in the units of whoever draws.
	FSlateFontInfo GetFont(EInterfaceFont Font, float Size, bool bChalk) const;

	// Null when there is no such picture.
	const FSlateBrush* FindPicture(FName Name) const;

	// Null without the asset.
	const FSlateBrush* GetStroke() const;

	UPROPERTY(EditAnywhere, Category = "Fonts") TObjectPtr<UFontFace> Hand;
	UPROPERTY(EditAnywhere, Category = "Fonts") TObjectPtr<UFontFace> Print;

	// Break up whatever they draw with the grain of chalk.
	UPROPERTY(EditAnywhere, Category = "Chalk") TObjectPtr<UMaterialInterface> ChalkText;
	UPROPERTY(EditAnywhere, Category = "Chalk") TObjectPtr<UMaterialInterface> ChalkStroke;

	UPROPERTY(EditAnywhere, Category = "Pictures") TMap<FName, TObjectPtr<UTexture2D>> Pictures;

	// --- On the board and over the world ---
	UPROPERTY(EditAnywhere, Category = "Colours") FLinearColor Chalk;
	UPROPERTY(EditAnywhere, Category = "Colours") FLinearColor ChalkFaint;

	// Who the player drives, and what the cursor is on.
	UPROPERTY(EditAnywhere, Category = "Colours") FLinearColor Selected;

	// Bitten, and whatever cannot be undone.
	UPROPERTY(EditAnywhere, Category = "Colours") FLinearColor Alarm;

	// --- Buttons and what people say ---
	UPROPERTY(EditAnywhere, Category = "Colours") FLinearColor Said;
	UPROPERTY(EditAnywhere, Category = "Colours") FLinearColor SaidFaint;

	// --- On paper ---
	UPROPERTY(EditAnywhere, Category = "Colours") FLinearColor Ink;
	UPROPERTY(EditAnywhere, Category = "Colours") FLinearColor InkFaint;
	UPROPERTY(EditAnywhere, Category = "Colours") FLinearColor MapInk;
	UPROPERTY(EditAnywhere, Category = "Colours") FLinearColor Blood;

	// The highlighter of each resource, by the names of CycleItems, and of what
	// the cursor is on.
	UPROPERTY(EditAnywhere, Category = "Colours") TMap<FName, FLinearColor> Highlighters;
	UPROPERTY(EditAnywhere, Category = "Colours") FLinearColor HighlightSelected;

	// Over the world, behind a screen.
	UPROPERTY(EditAnywhere, Category = "Colours") FLinearColor Shade;

	// Behind writing over the world, so that it reads against anything.
	UPROPERTY(EditAnywhere, Category = "Colours") FLinearColor Shadow;

	// Behind the pictures, on a screen wider than they are, and inside the ring of a key.
	UPROPERTY(EditAnywhere, Category = "Colours") FLinearColor Behind = FLinearColor::Black;
	UPROPERTY(EditAnywhere, Category = "Colours") FLinearColor KeyFill = FLinearColor(0.0f, 0.0f, 0.0f, 0.25f);

	// Seconds the chalk takes to strike somebody out.
	UPROPERTY(EditAnywhere, Category = "Chalk") float StrikeSeconds = 0.55f;

private:

	mutable TSharedPtr<const FCompositeFont> Composites[2];

	mutable TMap<FName, FSlateBrush> Brushes;
	mutable FSlateBrush StrokeBrush;
};
