// Copyright Xyzto Works

#include "Cycle/CycleHUD.h"

#include "Cycle/CycleConfig.h"
#include "Cycle/CyclePlayerController.h"
#include "Cycle/CycleSubsystem.h"
#include "Interface/InterfacePen.h"

#define LOCTEXT_NAMESPACE "Cycle"

void ACycleHUD::Paint(FInterfacePen& Pen)
{
	// Past the night's own drawing: nothing of it is true by day.
	const ACyclePlayerController* Controller = Cast<ACyclePlayerController>(Player);

	const UCycleSubsystem* Cycle = UCycleSubsystem::Get(this);

	if (!Controller || !Cycle || !Cycle->IsActive())
	{
		return;
	}

	const UInterfaceStyle& Style = Pen.Style;

	const FCycleState& State = Cycle->GetState();

	const auto Write = [&Pen, &Style](const FText& What, float X, float Y, float Size, EInterfaceAlign Align)
	{
		Pen.Pen(What, X + 3.0f, Y + 3.0f, Size, Style.Shadow, Align);
		Pen.Over();
		Pen.Text(What, X, Y, Size, Style.Chalk, Align);
	};

	const bool bDusk = State.Phase == ECyclePhase::Preparation;

	Write(FText::Format(bDusk ? LOCTEXT("NightTitle", "Night {0}") : LOCTEXT("DayOf", "Day {0}"), FText::AsNumber(State.Day)), 82.0f, 54.0f, 76.0f, EInterfaceAlign::Left);

	if (bDusk)
	{
		// What mounting defences is paid with.
		Write(FText::Format(INVTEXT("{0}  {1}"), UCycleConfig::Get()->GetItemName(CycleItems::Material), FText::AsNumber(State.Stock.Get(CycleItems::Material))),
			Pen.Wide - 82.0f, Pen.Tall - 122.0f, 56.0f, EInterfaceAlign::Right);
	}

	const FCycleUse& Use = Controller->GetUse();

	if (Use.Kind != ECycleUse::None && Use.bAllowed)
	{
		DrawPrompt(Pen, { INVTEXT("E"), INVTEXT("X"), Use.Text });
	}
	else if (Use.Kind != ECycleUse::None)
	{
		Pen.Text(Use.Text, Pen.Wide * 0.5f, Pen.Tall * 0.69f, 28.0f, Style.Alarm, EInterfaceAlign::Centre, EInterfaceFont::Print);
	}
}

#undef LOCTEXT_NAMESPACE
