// Copyright Xyzto Works

#include "Interface/InterfaceStyle.h"

#include "Cycle/CycleTypes.h"

#include "Engine/FontFace.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInterface.h"
#include "Styling/CoreStyle.h"
#include "UObject/Package.h"

namespace
{
	// As a picture shows it.
	FLinearColor Paint(uint8 R, uint8 G, uint8 B, float Alpha = 1.0f)
	{
		FLinearColor Colour = FLinearColor::FromSRGBColor(FColor(R, G, B));
		Colour.A = Alpha;
		return Colour;
	}
}

UInterfaceStyle::UInterfaceStyle()
{
	Chalk = Paint(224, 218, 200);
	ChalkFaint = Paint(224, 218, 200, 0.6f);
	Selected = Paint(228, 186, 62);
	Alarm = Paint(204, 56, 44);

	Said = Paint(236, 230, 214);
	SaidFaint = Paint(236, 230, 214, 0.62f);

	Ink = Paint(34, 27, 20);
	InkFaint = Paint(34, 27, 20, 0.45f);
	MapInk = Paint(26, 34, 52);
	Blood = Paint(132, 18, 16);

	Highlighters.Add(TEXT("Medicine"), Paint(72, 128, 52, 0.72f));
	Highlighters.Add(TEXT("Food"), Paint(206, 168, 36, 0.72f));
	Highlighters.Add(TEXT("Material"), Paint(206, 108, 40, 0.72f));
	Highlighters.Add(TEXT("Shells"), Paint(186, 62, 74, 0.66f));
	HighlightSelected = Paint(222, 170, 32, 0.6f);

	Shade = FLinearColor(0.0f, 0.0f, 0.0f, 0.62f);
	Shadow = FLinearColor(0.0f, 0.0f, 0.0f, 0.55f);
}

const UInterfaceStyle* UInterfaceStyle::Get()
{
	static TWeakObjectPtr<const UInterfaceStyle> Loaded;

	if (!Loaded.IsValid())
	{
		Loaded = LoadObject<UInterfaceStyle>(nullptr, TEXT("/Game/Interface/DA_Interface.DA_Interface"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	return Loaded.IsValid() ? Loaded.Get() : GetDefault<UInterfaceStyle>();
}

FSlateFontInfo UInterfaceStyle::GetFont(EInterfaceFont Font, float Size, bool bChalk) const
{
	UFontFace* Face = Font == EInterfaceFont::Hand ? Hand : Print;

	// Slate counts in points, at 96 to the inch.
	const float Points = FMath::Max(5.0f, Size * 0.75f);

	if (!Face)
	{
		return FCoreStyle::GetDefaultFontStyle(Font == EInterfaceFont::Hand ? "Bold" : "Regular", Points);
	}

	TSharedPtr<const FCompositeFont>& Composite = Composites[static_cast<int32>(Font)];

	if (!Composite)
	{
		// The one that keeps its faces from being collected.
		const TSharedRef<FStandaloneCompositeFont> Made = MakeShared<FStandaloneCompositeFont>();

		FTypefaceEntry& Entry = Made->DefaultTypeface.Fonts.Emplace_GetRef(TEXT("Regular"));
		Entry.Font = FFontData(Face);

		Composite = Made;
	}

	FSlateFontInfo Info(Composite, Points, TEXT("Regular"));

	if (bChalk)
	{
		Info.FontMaterial = ChalkText;
	}

	return Info;
}

const FSlateBrush* UInterfaceStyle::FindPicture(FName Name) const
{
	const TObjectPtr<UTexture2D>* Texture = Pictures.Find(Name);

	if (!Texture || !*Texture)
	{
		return nullptr;
	}

	FSlateBrush& Brush = Brushes.FindOrAdd(Name);

	if (Brush.GetResourceObject() != *Texture)
	{
		Brush.SetResourceObject(*Texture);
		Brush.DrawAs = ESlateBrushDrawType::Image;
		Brush.ImageSize = FVector2f((*Texture)->GetSizeX(), (*Texture)->GetSizeY());
	}

	return &Brush;
}

const FSlateBrush* UInterfaceStyle::GetStroke() const
{
	if (!ChalkStroke)
	{
		return nullptr;
	}

	if (StrokeBrush.GetResourceObject() != ChalkStroke)
	{
		StrokeBrush.SetResourceObject(ChalkStroke);
		StrokeBrush.DrawAs = ESlateBrushDrawType::Image;
		StrokeBrush.ImageSize = FVector2f(64.0f, 64.0f);
	}

	return &StrokeBrush;
}
