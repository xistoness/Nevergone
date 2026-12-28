// Copyright Xyzto Works

#include "Cycle/CycleResultWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Styling/CoreStyle.h"

#define LOCTEXT_NAMESPACE "Cycle"

namespace
{
	const FLinearColor ResultInk(0.93f, 0.90f, 0.84f);
	const FLinearColor ResultFaint(0.62f, 0.59f, 0.54f);
}

UTextBlock* UCycleResultWidget::AddText(UVerticalBox& Column, int32 Size, const FLinearColor& Colour, float Above, const FText& Text)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>();

	Block->SetFont(FCoreStyle::GetDefaultFontStyle(Size > 20 ? "Bold" : "Regular", Size));
	Block->SetColorAndOpacity(Colour);
	Block->SetAutoWrapText(true);
	Block->SetText(Text);

	Column.AddChildToVerticalBox(Block)->SetPadding(FMargin(0.0f, Above, 0.0f, 0.0f));

	return Block;
}

void UCycleResultWidget::NativeOnInitialized()
{
	UBorder* Backdrop = WidgetTree->ConstructWidget<UBorder>();
	Backdrop->SetBrushColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.72f));
	Backdrop->SetHorizontalAlignment(HAlign_Center);
	Backdrop->SetVerticalAlignment(VAlign_Center);
	WidgetTree->RootWidget = Backdrop;

	USizeBox* Page = WidgetTree->ConstructWidget<USizeBox>();
	Page->SetWidthOverride(720.0f);
	Backdrop->SetContent(Page);

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
	Page->SetContent(Column);

	HeaderText = AddText(*Column, 32, ResultInk, 0.0f);
	ConditionText = AddText(*Column, 18, ResultInk, 14.0f);

	AddText(*Column, 14, ResultFaint, 26.0f, LOCTEXT("ResultSurvivors", "Survivors"));
	SurvivorsText = AddText(*Column, 18, ResultInk, 2.0f);

	ItemsFoundLabel = AddText(*Column, 14, ResultFaint, 20.0f);
	ItemsFoundText = AddText(*Column, 18, ResultInk, 2.0f);

	AddText(*Column, 14, ResultFaint, 20.0f, LOCTEXT("ResultSpent", "Spent"));
	ItemsSpentText = AddText(*Column, 18, ResultInk, 2.0f);

	ContinueButton = WidgetTree->ConstructWidget<UButton>();
	Column->AddChildToVerticalBox(ContinueButton)->SetPadding(FMargin(0.0f, 34.0f, 0.0f, 0.0f));

	UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>();
	Label->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 18));
	Label->SetColorAndOpacity(FLinearColor(0.06f, 0.05f, 0.04f));
	Label->SetJustification(ETextJustify::Center);
	Label->SetText(LOCTEXT("ResultHome", "Back to the shelter"));
	ContinueButton->AddChild(Label);

	// Listens to the button.
	Super::NativeOnInitialized();
}

#undef LOCTEXT_NAMESPACE
