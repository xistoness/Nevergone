// Copyright Xyzto Works

#include "Interface/InterfaceWidget.h"

#include "Interface/InterfacePen.h"
#include "Interface/InterfaceStyle.h"

#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"

UInterfaceWidget* UInterfaceWidget::Show(APlayerController* Player, int32 ZOrder)
{
	if (!Player || !Player->IsLocalController() || !FSlateApplication::IsInitialized())
	{
		return nullptr;
	}

	UInterfaceWidget* Sheet = CreateWidget<UInterfaceWidget>(Player);

	if (Sheet)
	{
		Sheet->Style = UInterfaceStyle::Get();
		Sheet->SetVisibility(ESlateVisibility::HitTestInvisible);
		Sheet->AddToViewport(ZOrder);
	}

	return Sheet;
}

int32 UInterfaceWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
	int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	LayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);

	if (!Style || AllottedGeometry.GetLocalSize().IsNearlyZero())
	{
		return LayerId;
	}

	FInterfacePen Pen(*Style, AllottedGeometry, OutDrawElements, LayerId + 1, bGamepad);

	UnitsPerPixel = Pen.FromPixels(FVector2D::UnitVector).X;

	OnInterfacePaint.ExecuteIfBound(Pen);

	return Pen.GetLayer() + 1;
}
