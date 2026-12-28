// Copyright Xyzto Works

#include "Cycle/CycleHUD.h"

#include "Cycle/CycleMenu.h"
#include "Cycle/CyclePlayerController.h"
#include "Cycle/CycleShelterGameMode.h"
#include "Cycle/CycleSubsystem.h"

#include "Engine/Canvas.h"
#include "Framework/Application/SlateApplication.h"

#define LOCTEXT_NAMESPACE "Cycle"

namespace
{
	const FLinearColor CycleInk(0.92f, 0.9f, 0.84f, 0.95f);
	const FLinearColor CycleFaint(0.75f, 0.73f, 0.68f, 0.8f);
	const FLinearColor CycleAccent(1.0f, 0.68f, 0.28f, 1.0f);
	const FLinearColor CycleAlarm(1.0f, 0.36f, 0.24f, 1.0f);
	const FLinearColor CycleShade(0.0f, 0.0f, 0.0f, 0.55f);

	constexpr float CycleTall = 1080.0f;
	constexpr int32 CycleColumns = 6;
}

void ACycleHUD::Remember(float X, float Y, float Width, float Height, int32 Row, int32 Column)
{
	Areas.Add({ FBox2D(FVector2D(X, Y) * Unit, FVector2D(X + Width, Y + Height) * Unit), Row, Column });
}

bool ACycleHUD::FindRow(const FVector2D& Point, int32& OutRow, int32& OutColumn) const
{
	// The cells of the board and the arrows are inside the rows, and come after them.
	for (int32 Index = Areas.Num() - 1; Index >= 0; --Index)
	{
		if (Areas[Index].Box.IsInside(Point))
		{
			OutRow = Areas[Index].Row;
			OutColumn = Areas[Index].Column;

			return true;
		}
	}

	return false;
}

float ACycleHUD::Paragraph(const FText& What, float X, float Y, float Width, float Size, const FLinearColor& Colour)
{
	TArray<FString> Words;

	// Runs of spaces are kept: they set figures apart.
	What.ToString().ParseIntoArray(Words, TEXT(" "), /*InCullEmpty=*/false);

	const float LineHeight = Size * 1.4f;

	float At = Y;
	FString Line;

	for (const FString& Word : Words)
	{
		const FString Longer = Line.IsEmpty() ? Word : Line + TEXT(" ") + Word;

		if (!Line.IsEmpty() && Measure(FText::AsCultureInvariant(Longer), Size) > Width)
		{
			Text(FText::AsCultureInvariant(Line), X, At, Size, Colour);
			At += LineHeight;
			Line = Word;
		}
		else
		{
			Line = Longer;
		}
	}

	Text(FText::AsCultureInvariant(Line), X, At, Size, Colour);

	return At + LineHeight - Y;
}

void ACycleHUD::DrawHUD()
{
	// Past the night's own drawing: nothing of it is true by day.
	AHUD::DrawHUD();

	Areas.Reset();

	const ACyclePlayerController* Controller = Cast<ACyclePlayerController>(GetOwningPlayerController());

	Player = const_cast<ACyclePlayerController*>(Controller);

	if (!Controller || !Controller->GetMenu() || !Canvas || !FSlateApplication::IsInitialized())
	{
		return;
	}

	Unit = Canvas->SizeY / CycleTall;
	Wide = Canvas->SizeX / Unit;

	if (Controller->GetMenu()->IsOpen())
	{
		DrawMenu(*Controller->GetMenu());
	}
	else
	{
		DrawWalk();
	}
}

void ACycleHUD::DrawWalk()
{
	const ACyclePlayerController* Controller = CastChecked<ACyclePlayerController>(Player);

	const UCycleSubsystem* Cycle = UCycleSubsystem::Get(this);

	if (!Cycle || !Cycle->IsActive())
	{
		return;
	}

	const FCycleState& State = Cycle->GetState();

	const bool bMorning = State.Phase == ECyclePhase::Morning;

	Box(34.0f, 40.0f, 620.0f, 92.0f, CycleShade);

	Text(FText::Format(bMorning ? LOCTEXT("WalkMorning", "Day {0}, morning") : LOCTEXT("WalkDusk", "Day {0}, before the night"),
		FText::AsNumber(State.Day)), 48.0f, 48.0f, 30.0f, CycleInk, EAlign::Left, true);

	Text(bMorning ? LOCTEXT("WalkMorningHint", "Decide the day at the task board, by the south wall")
		: LOCTEXT("WalkDuskHint", "Mount defences, arm the group; the board begins the night"), 48.0f, 92.0f, 20.0f, CycleFaint);

	const FCycleStock& Stock = State.Stock;

	Text(FText::Format(LOCTEXT("WalkStock", "Material {0}    Shells {1}    Medicine {2}    Food {3}    Safeguards {4}"),
		FText::AsNumber(Stock.Get(CycleItems::Material)), FText::AsNumber(Stock.Get(CycleItems::Shells)), FText::AsNumber(Stock.Get(CycleItems::Medicine)),
		FText::AsNumber(Stock.Get(CycleItems::Food)), FText::AsNumber(Stock.Get(CycleItems::Safeguard))), Wide - 48.0f, CycleTall - 72.0f, 20.0f, CycleFaint, EAlign::Right);

	const FCycleUse& Use = Controller->GetUse();

	if (Use.Kind != ECycleUse::None)
	{
		Text(FText::Format(INVTEXT("{0}   {1}"), KeyName(TEXT("E"), TEXT("X")), Use.Text), Wide * 0.5f, CycleTall * 0.69f, 24.0f,
			Use.bAllowed ? CycleInk : CycleFaint, EAlign::Centre);
	}
}

void ACycleHUD::DrawMenu(const UCycleMenu& Menu)
{
	Box(0.0f, 0.0f, Wide, CycleTall, FLinearColor(0.0f, 0.0f, 0.0f, 0.62f));

	const bool bBoard = Menu.GetScreen() == ECycleScreen::Board;

	const float Width = bBoard ? 1360.0f : 860.0f;
	const float X = (Wide - Width) * 0.5f;

	float Y = bBoard ? 110.0f : 190.0f;

	Text(Menu.GetTitle(), X, Y, 46.0f, CycleInk, EAlign::Left, true);
	Y += 78.0f;

	for (const FText& Line : Menu.GetText())
	{
		Y += Paragraph(Line, X, Y, Width, 22.0f, CycleInk) + 4.0f;
	}

	Y += 26.0f;

	if (bBoard)
	{
		DrawBoard(Menu, X, Y, Width);
	}
	else
	{
		for (int32 Index = 0; Index < Menu.GetRows().Num(); ++Index)
		{
			const FCycleRow& Row = Menu.GetRows()[Index];

			const bool bHere = Index == Menu.GetCursor();
			const float Height = Row.Detail.IsEmpty() ? 46.0f : 70.0f;

			Box(X - 14.0f, Y, Width + 28.0f, Height, bHere ? FLinearColor(0.32f, 0.2f, 0.06f, 0.75f) : FLinearColor(0.0f, 0.0f, 0.0f, 0.35f));

			if (bHere)
			{
				Box(X - 14.0f, Y, 4.0f, Height, CycleAccent);
			}

			const FLinearColor Colour = !Row.bEnabled ? FLinearColor(0.5f, 0.48f, 0.45f, 0.6f) : Row.bAlarm ? CycleAlarm : CycleInk;

			Text(Row.Label, X, Y + 8.0f, 25.0f, Colour, EAlign::Left, bHere);

			const FText Value = Row.Turn ? FText::Format(INVTEXT("<  {0}  >"), Row.Value) : Row.Value;

			if (!Row.Value.IsEmpty())
			{
				Text(Value, X + Width, Y + 8.0f, 24.0f, Row.bEnabled ? CycleAccent : CycleFaint, EAlign::Right);
			}

			if (!Row.Detail.IsEmpty())
			{
				Text(Row.Detail, X, Y + 41.0f, 17.0f, CycleFaint);
			}

			Remember(X - 14.0f, Y, Width + 28.0f, Height, Index);

			if (Row.Turn)
			{
				// Each arrow, wider than it is drawn.
				Remember(X + Width - Measure(Value, 24.0f) - 24.0f, Y, 48.0f, Height, Index, 0);
				Remember(X + Width - 34.0f, Y, 48.0f, Height, Index, 1);
			}

			Y += Height + 6.0f;
		}
	}

	Text(FText::Format(LOCTEXT("MenuKeys", "{0} choose      {1} change      {2} accept      {3} back"),
		KeyName(TEXT("Up / down"), TEXT("D-pad")), KeyName(TEXT("Left / right"), TEXT("D-pad")), KeyName(TEXT("Enter"), TEXT("A")), KeyName(TEXT("Esc"), TEXT("B"))),
		Wide * 0.5f, CycleTall - 64.0f, 19.0f, CycleFaint, EAlign::Centre);
}

void ACycleHUD::DrawBoard(const UCycleMenu& Menu, float X, float Y, float Width)
{
	const float Names = 330.0f;
	const float Cell = (Width - Names) / CycleColumns;

	for (int32 Column = 0; Column < CycleColumns; ++Column)
	{
		const ECycleTask Task = static_cast<ECycleTask>(Column);

		Text(UCycleMenu::TaskName(Task), X + Names + Cell * (Column + 0.5f), Y, 23.0f, CycleRules::IsTaskOpen(Task) ? CycleInk : CycleFaint, EAlign::Centre, true);

		if (!CycleRules::IsTaskOpen(Task))
		{
			Text(LOCTEXT("Locked", "locked"), X + Names + Cell * (Column + 0.5f), Y + 28.0f, 16.0f, CycleFaint, EAlign::Centre);
		}
	}

	Y += 56.0f;

	for (int32 Index = 0; Index < Menu.GetRows().Num(); ++Index)
	{
		const FCycleRow& Row = Menu.GetRows()[Index];

		const bool bHere = Index == Menu.GetCursor();
		const bool bPerson = Row.Column != INDEX_NONE;
		const float Height = bPerson ? 84.0f : 48.0f;

		if (!bPerson && Index > 0 && Menu.GetRows()[Index - 1].Column != INDEX_NONE)
		{
			Y += 16.0f;
		}

		Box(X - 14.0f, Y, Width + 28.0f, Height, bHere ? FLinearColor(0.32f, 0.2f, 0.06f, 0.7f) : FLinearColor(0.0f, 0.0f, 0.0f, 0.35f));
		Remember(X - 14.0f, Y, Width + 28.0f, Height, Index);

		if (bHere)
		{
			Box(X - 14.0f, Y, 4.0f, Height, CycleAccent);
		}

		Text(Row.Label, X, Y + 8.0f, 26.0f, Row.bEnabled ? CycleInk : CycleFaint, EAlign::Left, bHere);

		if (bPerson)
		{
			Text(Row.Detail, X, Y + 55.0f, 16.0f, Row.bAlarm ? CycleAlarm : CycleFaint);

			for (int32 Column = 0; Column < CycleColumns; ++Column)
			{
				const float At = X + Names + Cell * Column;
				const bool bSet = Column == Row.Column;
				const bool bOpen = CycleRules::IsTaskOpen(static_cast<ECycleTask>(Column));

				Box(At + 8.0f, Y + 9.0f, Cell - 16.0f, 40.0f, bSet ? CycleAccent : FLinearColor(1.0f, 1.0f, 1.0f, bOpen ? 0.08f : 0.02f));

				if (bSet)
				{
					Text(Row.Value, At + Cell * 0.5f, Y + 16.0f, 20.0f, FLinearColor(0.08f, 0.05f, 0.02f, 1.0f), EAlign::Centre, true);
				}

				if (bOpen)
				{
					Remember(At + 8.0f, Y + 9.0f, Cell - 16.0f, 40.0f, Index, Column);
				}
			}
		}
		else
		{
			Text(Row.Value, X + Names + 24.0f, Y + 9.0f, 24.0f, Row.bEnabled ? CycleAccent : CycleFaint);
		}

		Y += Height + 6.0f;
	}
}

#undef LOCTEXT_NAMESPACE
