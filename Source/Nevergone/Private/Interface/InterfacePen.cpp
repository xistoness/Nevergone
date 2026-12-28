// Copyright Xyzto Works

#include "Interface/InterfacePen.h"

#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Rendering/RenderingCommon.h"
#include "Styling/CoreStyle.h"

namespace
{
	// The same line always shakes the same way.
	float Shake(float At)
	{
		return FMath::Sin(At * 12.9f) * 0.6f + FMath::Sin(At * 31.7f + 1.3f) * 0.4f;
	}

	FText Capitals(const FText& What, EInterfaceFont Font)
	{
		return Font == EInterfaceFont::Hand ? What.ToUpper() : What;
	}
}

FInterfacePen::FInterfacePen(const UInterfaceStyle& InStyle, const FGeometry& InGeometry, FSlateWindowElementList& InOut, int32 InLayer, bool bInGamepad)
	: Style(InStyle), bGamepad(bInGamepad), Geometry(InGeometry), Out(InOut), Layer(InLayer)
{
	const FVector2D Size(InGeometry.GetLocalSize());

	Unit = FMath::Max(0.01f, float(FMath::Min(Size.X / 1920.0, Size.Y / 1080.0)));
	Wide = Size.X / Unit;
	Tall = Size.Y / Unit;
}

FPaintGeometry FInterfacePen::Place(float X, float Y, float Width, float Height, float Angle) const
{
	const FVector2f Size = FVector2f(Width, Height) * Unit;
	const FSlateLayoutTransform Where(FVector2f(X + Origin.X, Y + Origin.Y) * Unit);

	return Angle == 0.0f ? Geometry.ToPaintGeometry(Size, Where)
		: Geometry.ToPaintGeometry(Size, Where, FSlateRenderTransform(FQuat2f(FMath::DegreesToRadians(Angle))), FVector2f(0.5f, 0.5f));
}

float FInterfacePen::Measure(const FText& What, float Size, EInterfaceFont Font) const
{
	return FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Capitals(What, Font), Style.GetFont(Font, Size * Unit, false)).X / Unit;
}

void FInterfacePen::Write(const FText& What, float X, float Y, float Size, const FLinearColor& Colour, EInterfaceAlign Align, EInterfaceFont Font, float Angle, bool bChalk)
{
	if (What.IsEmpty())
	{
		return;
	}

	const FText Written = Capitals(What, Font);
	const float Width = Measure(What, Size, Font);

	X -= Align == EInterfaceAlign::Left ? 0.0f : Align == EInterfaceAlign::Centre ? Width * 0.5f : Width;

	FSlateDrawElement::MakeText(Out, Layer, Place(X, Y, Width, Size * 1.3f, Angle), Written, Style.GetFont(Font, Size * Unit, bChalk), ESlateDrawEffect::None, Colour);
}

void FInterfacePen::Text(const FText& What, float X, float Y, float Size, const FLinearColor& Colour, EInterfaceAlign Align, EInterfaceFont Font, float Angle)
{
	Write(What, X, Y, Size, Colour, Align, Font, Angle, Font == EInterfaceFont::Hand);
}

void FInterfacePen::Pen(const FText& What, float X, float Y, float Size, const FLinearColor& Colour, EInterfaceAlign Align, float Angle)
{
	Write(What, X, Y, Size, Colour, Align, EInterfaceFont::Hand, Angle, false);
}

float FInterfacePen::Paragraph(const FText& What, float X, float Y, float Width, float Size, const FLinearColor& Colour, EInterfaceFont Font)
{
	TArray<FString> Words;
	What.ToString().ParseIntoArray(Words, TEXT(" "));

	const float LineHeight = Size * 1.35f;

	float At = Y;
	FString Line;

	for (const FString& Word : Words)
	{
		const FString Longer = Line.IsEmpty() ? Word : Line + TEXT(" ") + Word;

		if (!Line.IsEmpty() && Measure(FText::AsCultureInvariant(Longer), Size, Font) > Width)
		{
			Text(FText::AsCultureInvariant(Line), X, At, Size, Colour, EInterfaceAlign::Left, Font);
			At += LineHeight;
			Line = Word;
		}
		else
		{
			Line = Longer;
		}
	}

	Text(FText::AsCultureInvariant(Line), X, At, Size, Colour, EInterfaceAlign::Left, Font);

	return At + LineHeight - Y;
}

void FInterfacePen::Box(float X, float Y, float Width, float Height, const FLinearColor& Colour)
{
	FSlateDrawElement::MakeBox(Out, Layer, Place(X, Y, Width, Height, 0.0f), FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None, Colour);
}

void FInterfacePen::Picture(FName Name, float X, float Y, float Width, float Height, const FLinearColor& Tint, float Angle)
{
	if (const FSlateBrush* Brush = Style.FindPicture(Name))
	{
		FSlateDrawElement::MakeBox(Out, Layer, Place(X, Y, Width, Height, Angle), Brush, ESlateDrawEffect::None, Tint);
	}
}

void FInterfacePen::Backdrop(FName Name)
{
	Box(-Origin.X, -Origin.Y, Wide, Tall, FLinearColor::Black);
	Over();
	Picture(Name, 0.0f, 0.0f, 1920.0f, 1080.0f);
	Over();
}

void FInterfacePen::Line(const FVector2D& From, const FVector2D& To, float Thickness, const FLinearColor& Colour)
{
	const TArray<FVector2f> Points = { FVector2f(From + Origin) * Unit, FVector2f(To + Origin) * Unit };

	FSlateDrawElement::MakeLines(Out, Layer, Geometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, Colour, true, Thickness * Unit);
}

void FInterfacePen::Stroke(const FVector2D& From, const FVector2D& To, float Thickness, const FLinearColor& Colour, float Share)
{
	// A straight line by hand is not one.
	constexpr int32 Steps = 8;

	const FVector2D Along = To - From;
	const FVector2D Side = FVector2D(-Along.Y, Along.X).GetSafeNormal();

	TArray<FVector2D> Points;

	for (int32 Step = 0; Step <= Steps; ++Step)
	{
		const float At = float(Step) / Steps;

		Points.Add(From + Along * At + Side * Shake(At + From.X * 0.013f + From.Y * 0.029f) * FMath::Min(2.2, Along.Size() * 0.012));
	}

	Stroke(Points, Thickness, Colour, Share);
}

void FInterfacePen::Stroke(TArrayView<const FVector2D> Points, float Thickness, const FLinearColor& Colour, float Share)
{
	float Length = 0.0f;

	for (int32 Index = 1; Index < Points.Num(); ++Index)
	{
		Length += FVector2D::Distance(Points[Index - 1], Points[Index]);
	}

	float Left = Length * FMath::Clamp(Share, 0.0f, 1.0f);

	if (Left <= 0.0f)
	{
		return;
	}

	TArray<FVector2D> Path = { Points[0] };

	for (int32 Index = 1; Index < Points.Num() && Left > 0.0f; ++Index)
	{
		const float Piece = FVector2D::Distance(Points[Index - 1], Points[Index]);

		if (Piece > 0.0f)
		{
			Path.Add(FMath::Lerp(Points[Index - 1], Points[Index], FMath::Min(1.0f, Left / Piece)));
			Left -= Piece;
		}
	}

	const FSlateBrush* Brush = Style.GetStroke();

	if (!Brush)
	{
		for (int32 Index = 1; Index < Path.Num(); ++Index)
		{
			Line(Path[Index - 1], Path[Index], Thickness, Colour);
		}

		return;
	}

	const FSlateRenderTransform& Transform = Geometry.GetAccumulatedRenderTransform();
	const FColor Tint = Colour.ToFColor(true);

	TArray<FSlateVertex> Vertices;
	TArray<SlateIndex> Indices;

	float Run = 0.0f;

	for (int32 Index = 0; Index < Path.Num(); ++Index)
	{
		const FVector2D Way = (Path[FMath::Min(Index + 1, Path.Num() - 1)] - Path[FMath::Max(Index - 1, 0)]).GetSafeNormal();
		const FVector2D Side(-Way.Y, Way.X);

		Run += Index > 0 ? FVector2D::Distance(Path[Index - 1], Path[Index]) : 0.0f;

		const float Half = Thickness * 0.5f * (1.0f + 0.16f * Shake(Run * 0.02f + Path[0].Y));

		for (const float Sign : { -1.0f, 1.0f })
		{
			Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(Path[Index] + Origin + Side * Half * Sign) * Unit,
				FVector2f(Run / Thickness, Sign * 0.5f + 0.5f), Tint));
		}

		if (Index > 0)
		{
			const SlateIndex At = Index * 2;

			Indices.Append({ SlateIndex(At - 2), SlateIndex(At - 1), At, At, SlateIndex(At - 1), SlateIndex(At + 1) });
		}
	}

	FSlateDrawElement::MakeCustomVerts(Out, Layer, Brush->GetRenderingResource(), Vertices, Indices, nullptr, 0, 0);
}

void FInterfacePen::Cross(float X, float Y, float Size, const FLinearColor& Colour)
{
	Stroke(FVector2D(X - Size, Y - Size * 1.05f), FVector2D(X + Size, Y + Size * 0.95f), 6.0f, Colour);
	Stroke(FVector2D(X + Size * 1.05f, Y - Size), FVector2D(X - Size * 0.95f, Y + Size), 6.0f, Colour);
}

void FInterfacePen::Highlight(float X, float Y, float Width, float Height, const FLinearColor& Colour)
{
	// Two passes that do not quite match, as the pen does.
	Box(X - 8.0f, Y + 1.0f, Width + 15.0f, Height - 2.0f, Colour);

	FLinearColor Again = Colour;
	Again.A *= 0.35f;

	Box(X - 5.0f, Y - 2.0f, Width + 14.0f, Height + 3.0f, Again);
}

float FInterfacePen::Key(const FInterfaceKey& Key, float X, float Y, float Size)
{
	const FText Name = FText::AsCultureInvariant(bGamepad ? Key.Gamepad : Key.Keyboard);

	const float Height = Size * 1.45f;
	const float Width = MeasureKey(Key, Size) - Size * 0.42f - Measure(Key.Does, Size, EInterfaceFont::Print);

	const FSlateRoundedBoxBrush Ring(FLinearColor(0.0f, 0.0f, 0.0f, 0.25f), Height * 0.5f * Unit, Style.SaidFaint, FMath::Max(1.0f, 1.8f * Unit));

	FSlateDrawElement::MakeBox(Out, Layer, Place(X, Y, Width, Height, 0.0f), &Ring, ESlateDrawEffect::None, Ring.TintColor.GetSpecifiedColor());
	Over();

	Text(Name, X + Width * 0.5f, Y + Height * 0.5f - Size * 0.47f, Size * 0.78f, Style.Said, EInterfaceAlign::Centre, EInterfaceFont::Print);
	Text(Key.Does, X + Width + Size * 0.42f, Y + Height * 0.5f - Size * 0.62f, Size, Style.Said, EInterfaceAlign::Left, EInterfaceFont::Print);

	return X + MeasureKey(Key, Size) + Size * 1.6f;
}

float FInterfacePen::MeasureKey(const FInterfaceKey& Key, float Size) const
{
	const float Letters = Measure(FText::AsCultureInvariant(bGamepad ? Key.Gamepad : Key.Keyboard), Size * 0.78f, EInterfaceFont::Print);

	// The ring is round around one letter, and longer around more.
	return FMath::Max(Size * 1.45f, Letters + Size * 0.75f) + Size * 0.42f + Measure(Key.Does, Size, EInterfaceFont::Print);
}
