// Copyright Xyzto Works


#include "Widgets/LoadingScreenWidget.h"

#include "Interface/InterfacePen.h"
#include "Interface/InterfaceStyle.h"

void ULoadingScreenWidget::OnLoadingStarted()
{
	// Default: do nothing (Blueprint can call this too)
}

void ULoadingScreenWidget::OnLoadingFinished()
{
	// Default: do nothing
}

int32 ULoadingScreenWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
	int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	LayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);

	const UInterfaceStyle* Style = UInterfaceStyle::Get();

	if (!Style || AllottedGeometry.GetLocalSize().IsNearlyZero())
	{
		return LayerId;
	}

	FInterfacePen Pen(*Style, AllottedGeometry, OutDrawElements, LayerId + 1, false);

	Pen.Box(0.0f, 0.0f, Pen.Wide, Pen.Tall, FLinearColor(0.004f, 0.004f, 0.004f));
	Pen.Over();

	if (const FSlateBrush* Brush = Style->FindPicture(Picture))
	{
		// As big as it is, up to a third of the screen, and hardly lit.
		const FVector2D Size = FVector2D(Brush->ImageSize) * FMath::Min(1.0, Pen.Tall / 3.0 / FMath::Max(1.0, static_cast<double>(Brush->ImageSize.Y)));

		Pen.Picture(Picture, (Pen.Wide - Size.X) * 0.5, (Pen.Tall - Size.Y) * 0.5, Size.X, Size.Y, FLinearColor(0.35f, 0.32f, 0.28f));
	}

	return Pen.GetLayer() + 1;
}
