// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Interface/InterfaceStyle.h"
#include "Layout/Geometry.h"

class FSlateWindowElementList;

enum class EInterfaceAlign : uint8
{
	Left,
	Centre,
	Right,
};

// A button and what it does here.
struct FInterfaceKey
{
	const TCHAR* Keyboard;
	const TCHAR* Gamepad;

	FText Does;
};

// ---------------------------------------------------------------------------
// FInterfacePen
//
// Draws one frame of a screen or of a HUD, over Slate, with UInterfaceStyle.
// Everything is in units of a 1080-line screen, and grows with the screen; a
// screen narrower than 16:9 keeps its 1920 units across and gets taller.
// ---------------------------------------------------------------------------
class NEVERGONE_API FInterfacePen
{
public:

	FInterfacePen(const UInterfaceStyle& InStyle, const FGeometry& InGeometry, FSlateWindowElementList& InOut, int32 InLayer, bool bInGamepad);

	const UInterfaceStyle& Style;

	const bool bGamepad;

	// How far the screen goes.
	float Wide = 1920.0f;
	float Tall = 1080.0f;

	// Where a screen of exactly 1920 by 1080, in the middle, starts.
	FVector2D GetPage() const { return FVector2D((Wide - 1920.0f) * 0.5f, (Tall - 1080.0f) * 0.5f); }

	// Added to every position from here on.
	FVector2D Origin = FVector2D::ZeroVector;

	// A point of the viewport, in pixels, in the units of the pen.
	FVector2D FromPixels(const FVector2D& Pixels) const { return Pixels / (Unit * Geometry.Scale); }

	// Everything drawn next goes over what was drawn before.
	void Over() { ++Layer; }

	int32 GetLayer() const { return Layer; }

	// Y is the top of the line; Angle is in degrees, about the text's middle.
	void Text(const FText& What, float X, float Y, float Size, const FLinearColor& Colour, EInterfaceAlign Align = EInterfaceAlign::Left,
		EInterfaceFont Font = EInterfaceFont::Hand, float Angle = 0.0f);

	// Writing without the grain: pen on paper, or a hand too small to break up.
	void Pen(const FText& What, float X, float Y, float Size, const FLinearColor& Colour, EInterfaceAlign Align = EInterfaceAlign::Left, float Angle = 0.0f);

	// In lines that fit Width. Returns the height it took.
	float Paragraph(const FText& What, float X, float Y, float Width, float Size, const FLinearColor& Colour, EInterfaceFont Font = EInterfaceFont::Print);

	float Measure(const FText& What, float Size, EInterfaceFont Font = EInterfaceFont::Hand) const;

	void Box(float X, float Y, float Width, float Height, const FLinearColor& Colour);

	void Picture(FName Name, float X, float Y, float Width, float Height, const FLinearColor& Tint = FLinearColor::White, float Angle = 0.0f);

	// The picture of a whole screen, with black where it does not reach.
	void Backdrop(FName Name);

	// Chalk along these points, as much of it as Share says.
	void Stroke(TArrayView<const FVector2D> Points, float Thickness, const FLinearColor& Colour, float Share = 1.0f);
	void Stroke(const FVector2D& From, const FVector2D& To, float Thickness, const FLinearColor& Colour, float Share = 1.0f);

	// A thin clean line.
	void Line(const FVector2D& From, const FVector2D& To, float Thickness, const FLinearColor& Colour);

	// The mark of a highlighter behind Width by Height of writing.
	void Highlight(float X, float Y, float Width, float Height, const FLinearColor& Colour);

	// A hand-drawn cross.
	void Cross(float X, float Y, float Size, const FLinearColor& Colour);

	// A ringed button and what it does. Returns where the next one starts.
	float Key(const FInterfaceKey& Key, float X, float Y, float Size = 26.0f);

	// How wide Key draws it.
	float MeasureKey(const FInterfaceKey& Key, float Size = 26.0f) const;

private:

	void Write(const FText& What, float X, float Y, float Size, const FLinearColor& Colour, EInterfaceAlign Align, EInterfaceFont Font, float Angle, bool bChalk);

	FPaintGeometry Place(float X, float Y, float Width, float Height, float Angle) const;

	const FGeometry& Geometry;
	FSlateWindowElementList& Out;
	int32 Layer;

	// Slate units in one of ours.
	float Unit = 1.0f;
};
