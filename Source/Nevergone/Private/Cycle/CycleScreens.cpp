// Copyright Xyzto Works

#include "Cycle/CycleScreens.h"

#include "Cycle/CycleMenu.h"
#include "Interface/InterfacePen.h"

namespace
{
	// The board and the paper of the backgrounds, in units of the pen.
	constexpr float BoardLeft = 144.0f;
	constexpr float BoardRight = 1255.0f;
	constexpr float PaperLeft = 1464.0f;
	constexpr float PaperRight = 1772.0f;

	// From the middle of capitals to the top of their line.
	float Rise(float Size) { return Size * 0.6f; }
}

void FCycleScreens::Remember(const FInterfacePen& Pen, float X, float Y, float Width, float Height, int32 Row, int32 Cell)
{
	FArea& Area = Areas.AddDefaulted_GetRef();
	Area.Box = FBox2D(Pen.Origin + FVector2D(X, Y), Pen.Origin + FVector2D(X + Width, Y + Height));
	Area.Row = Row;
	Area.Cell = Cell;
}

bool FCycleScreens::Find(const FVector2D& Point, int32& OutRow, int32& OutCell, TOptional<ECycleButton>& OutButton) const
{
	// The places are inside the rows, and come after them.
	for (int32 Index = Areas.Num() - 1; Index >= 0; --Index)
	{
		if (Areas[Index].Box.IsInside(Point))
		{
			OutRow = Areas[Index].Row;
			OutCell = Areas[Index].Cell;
			OutButton = Areas[Index].Button;

			return true;
		}
	}

	return false;
}

void FCycleScreens::Draw(FInterfacePen& Pen, const UCycleMenu& Menu)
{
	Areas.Reset();

	Pen.Origin = Pen.GetPage();

	const UInterfaceStyle& Style = Pen.Style;

	const auto Shade = [&Pen, &Style]()
	{
		Pen.Box(-Pen.Origin.X, -Pen.Origin.Y, Pen.Wide, Pen.Tall, Style.Shade);
		Pen.Over();
	};

	switch (Menu.GetScreen())
	{
	case ECycleScreen::Title:
		Pen.Backdrop(TEXT("Menu"));
		Pen.Text(Menu.GetTitle(), 240.0f, 130.0f, 210.0f, Style.Chalk);
		DrawList(Pen, Menu, 252.0f, 622.0f, 68.0f, 62.0f, 0.0f);
		break;

	case ECycleScreen::Campaigns:
		Pen.Backdrop(TEXT("Menu"));
		Pen.Text(Menu.GetTitle(), 240.0f, 150.0f, 130.0f, Style.Chalk);
		DrawList(Pen, Menu, 252.0f, 420.0f, 84.0f, 60.0f, 380.0f, UCycleMenu::CampaignsInSight);
		break;

	case ECycleScreen::Settings:
		Menu.IsInGame() ? Shade() : Pen.Backdrop(TEXT("Menu"));
		Pen.Text(Menu.GetTitle(), 240.0f, 110.0f, 130.0f, Style.Chalk);
		DrawList(Pen, Menu, 252.0f, 340.0f, 68.0f, 56.0f, 720.0f);
		break;

	case ECycleScreen::Pause:
		Shade();
		Pen.Text(Menu.GetTitle(), 240.0f, 150.0f, 130.0f, Style.Chalk);
		DrawList(Pen, Menu, 252.0f, 420.0f, 86.0f, 74.0f, 0.0f);
		DrawControls(Pen, Menu);
		break;

	case ECycleScreen::Leave:
		Shade();
		Pen.Text(Menu.GetTitle(), 240.0f, 150.0f, 130.0f, Style.Chalk);
		Pen.Text(Menu.GetNote(), 252.0f, 310.0f, 48.0f, Style.Chalk);
		DrawList(Pen, Menu, 252.0f, 480.0f, 86.0f, 74.0f, 0.0f);
		break;

	case ECycleScreen::NightOver:
		Shade();
		Pen.Text(Menu.GetTitle(), 144.0f, 100.0f, 130.0f, Style.Chalk);
		DrawTallies(Pen, Menu, true);
		DrawList(Pen, Menu, 1180.0f, 760.0f, 86.0f, 74.0f, 0.0f);

		for (int32 Index = 0; Index < Menu.GetFigures().Num(); ++Index)
		{
			const FCycleFigure& Each = Menu.GetFigures()[Index];

			Pen.Text(Each.Label, 1180.0f, 290.0f + Index * 62.0f, 52.0f, Style.Chalk);
			Pen.Text(Each.Value, 1700.0f, 290.0f + Index * 62.0f, 52.0f, Style.Chalk, EInterfaceAlign::Right);
		}
		break;

	case ECycleScreen::Summary:
	case ECycleScreen::Over:
	case ECycleScreen::Result:
	{
		// The light through the boards is the dawn's.
		const bool bDawn = Menu.IsDawn();

		Pen.Backdrop(bDawn ? TEXT("Dawn") : TEXT("Board"));
		Pen.Text(Menu.GetTitle(), BoardLeft, 108.0f, 116.0f, Style.Chalk);
		Pen.Stroke(FVector2D(BoardLeft, 253.0f), FVector2D(BoardRight, 256.0f), 4.0f, Style.Chalk);
		DrawTallies(Pen, Menu, true);
		DrawPaper(Pen, Menu);
		break;
	}

	case ECycleScreen::Board:
	case ECycleScreen::StartNight:
		DrawBoard(Pen, Menu);
		DrawPaper(Pen, Menu);
		break;

	case ECycleScreen::Backpack:
		DrawBackpack(Pen, Menu);
		break;

	case ECycleScreen::Map:
		DrawMap(Pen, Menu);
		break;

	case ECycleScreen::Talk:
		DrawTalk(Pen, Menu);
		break;

	default:
		break;
	}

	Pen.Over();

	// That one has it under its title.
	if (!Menu.GetNote().IsEmpty() && Menu.GetScreen() != ECycleScreen::Leave)
	{
		// The main menu has its rows down to there.
		Pen.Text(Menu.GetNote(), 252.0f, Menu.GetScreen() == ECycleScreen::Title ? 440.0f : 900.0f, 34.0f, Style.Alarm, EInterfaceAlign::Left, EInterfaceFont::Print);
	}

	DrawHints(Pen, Menu);
}

void FCycleScreens::Frame(FInterfacePen& Pen, float X, float Y, float Width, float Height, float Thickness) const
{
	// Four strokes that miss each other's ends a little.
	const FLinearColor& Colour = Pen.Style.Selected;

	Pen.Stroke(FVector2D(X - 4.0f, Y + 5.0f), FVector2D(X + Width + 3.0f, Y), Thickness, Colour);
	Pen.Stroke(FVector2D(X + Width, Y - 4.0f), FVector2D(X + Width - 3.0f, Y + Height + 3.0f), Thickness, Colour);
	Pen.Stroke(FVector2D(X + Width + 4.0f, Y + Height - 3.0f), FVector2D(X - 2.0f, Y + Height), Thickness, Colour);
	Pen.Stroke(FVector2D(X, Y + Height + 4.0f), FVector2D(X + 2.0f, Y - 3.0f), Thickness, Colour);
}

void FCycleScreens::DrawList(FInterfacePen& Pen, const UCycleMenu& Menu, float X, float Y, float Step, float Size, float ValueX, int32 InSight)
{
	const UInterfaceStyle& Style = Pen.Style;

	const int32 First = Menu.GetFirst();
	const int32 End = FMath::Min(Menu.GetRows().Num(), First + InSight);

	// There is more that way.
	const auto More = [&Pen, &Style, X](float At, float Tip)
	{
		const FVector2D Points[] = { FVector2D(X - 72.0f, At), FVector2D(X - 54.0f, At + Tip), FVector2D(X - 36.0f, At) };

		Pen.Stroke(MakeArrayView(Points), 5.0f, Style.Chalk);
	};

	if (First > 0)
	{
		More(Y + 8.0f, -18.0f);
	}

	if (End < Menu.GetRows().Num())
	{
		More(Y + Step * (InSight - 1) - 8.0f, 18.0f);
	}

	for (int32 Index = First; Index < End; ++Index)
	{
		const FCycleRow& Row = Menu.GetRows()[Index];

		const bool bHere = Index == Menu.GetCursor();
		const float At = Y + Step * (Index - First);

		const FLinearColor& Colour = !Row.bEnabled ? Style.ChalkFaint : Row.bAlarm ? Style.Alarm : bHere ? Style.Selected : Style.Chalk;

		Pen.Text(Row.Label, X, At - Rise(Size), Size, Colour);

		float Right = X + Pen.Measure(Row.Label, Size);

		if (!Row.Value.IsEmpty())
		{
			const float Wide = Pen.Measure(Row.Value, Size);

			if (Row.Turn)
			{
				Pen.Text(INVTEXT("<"), X + ValueX - 60.0f, At - Rise(Size), Size, bHere ? Style.Selected : Style.ChalkFaint);
				Pen.Text(INVTEXT(">"), X + ValueX + Wide + 30.0f, At - Rise(Size), Size, bHere ? Style.Selected : Style.ChalkFaint);
			}

			Pen.Text(Row.Value, X + ValueX, At - Rise(Size), Size, Colour);

			Right = X + ValueX + Wide + (Row.Turn ? 70.0f : 0.0f);
		}

		if (!Row.Detail.IsEmpty())
		{
			const float Small = Size * 0.6f;

			Pen.Text(Row.Detail, Right + 48.0f, At - Rise(Small), Small, Colour);

			Right += 48.0f + Pen.Measure(Row.Detail, Small);
		}

		Remember(Pen, X - 20.0f, At - Step * 0.5f, Right - X + 40.0f, Step, Index);

		if (Row.Turn)
		{
			Remember(Pen, X + ValueX - 80.0f, At - Step * 0.5f, 70.0f, Step, Index, 0);
			Remember(Pen, Right - 50.0f, At - Step * 0.5f, 70.0f, Step, Index, 1);
		}
	}
}

void FCycleScreens::DrawBoard(FInterfacePen& Pen, const UCycleMenu& Menu)
{
	const UInterfaceStyle& Style = Pen.Style;

	Pen.Backdrop(TEXT("Board"));

	Pen.Text(Menu.GetTitle(), BoardLeft, 108.0f, 116.0f, Style.Chalk);

	const TArray<FText>& Columns = Menu.GetColumns();

	// Room for the names, and the rest shared by the columns.
	const float Names = 420.0f;
	const float CellWidth = (BoardRight - Names - 20.0f) / FMath::Max(1, Columns.Num());
	const auto Middle = [&](int32 Column) { return Names + 20.0f + CellWidth * (Column + 0.5f); };

	for (int32 Column = 0; Column < Columns.Num(); ++Column)
	{
		Pen.Text(Columns[Column], Middle(Column), 274.0f - Rise(48.0f), 48.0f, Style.ChalkFaint, EInterfaceAlign::Centre);
	}

	Pen.Stroke(FVector2D(BoardLeft, 316.0f), FVector2D(BoardRight, 319.0f), 4.0f, Style.Chalk);

	const TArray<FCycleRow>& Rows = Menu.GetRows();

	// The last row begins what comes next, under the names.
	const int32 People = FMath::Max(1, Rows.Num() - 1);
	const float Step = FMath::Min(108.0f, 470.0f / People);
	const float Size = FMath::Min(84.0f, Step * 0.95f);

	for (int32 Index = 0; Index < Rows.Num(); ++Index)
	{
		const FCycleRow& Row = Rows[Index];

		const bool bHere = Index == Menu.GetCursor();

		if (Row.Cells.IsEmpty())
		{
			const float At = 868.0f;

			Pen.Text(Row.Label, BoardLeft, At - Rise(70.0f), 70.0f, bHere ? Style.Selected : Style.Chalk);

			const float Width = Pen.Measure(Row.Label, 70.0f);

			if (bHere)
			{
				Pen.Stroke(FVector2D(BoardLeft - 4.0f, At + 30.0f), FVector2D(BoardLeft + Width + 8.0f, At + 27.0f), 5.0f, Style.Selected);
			}

			Remember(Pen, BoardLeft - 20.0f, At - 40.0f, Width + 40.0f, 80.0f, Index);
			continue;
		}

		const float At = 385.0f + Step * Index;

		const FLinearColor& Colour = Row.bAlarm ? Style.Alarm : Row.bMine ? Style.Selected : Style.Chalk;

		Pen.Text(Row.Label, BoardLeft, At - Rise(Size), Size, Colour);

		if (Row.bGuarded)
		{
			// A shield, after the name.
			const FVector2D Where(Names - 7.0f, At);
			const FVector2D Shield[] = { Where + FVector2D(-15.0, -18.0), Where + FVector2D(15.0, -17.0), Where + FVector2D(14.0, 3.0), Where + FVector2D(0.0, 20.0), Where + FVector2D(-14.0, 3.0), Where + FVector2D(-15.0, -19.0) };

			Pen.Stroke(MakeArrayView(Shield), 5.0f, Colour);
		}

		Remember(Pen, BoardLeft - 20.0f, At - Step * 0.5f, BoardRight - BoardLeft + 40.0f, Step, Index);

		for (int32 Column = 0; Column < Row.Cells.Num(); ++Column)
		{
			const FCycleCell& Cell = Row.Cells[Column];

			if (!Cell.Text.IsEmpty())
			{
				// A long name of a place is written smaller.
				float Fit = Size * 0.68f;
				Fit *= FMath::Min(1.0f, (CellWidth - 24.0f) / FMath::Max(1.0f, Pen.Measure(Cell.Text, Fit)));

				Pen.Text(Cell.Text, Middle(Column), At - Rise(Fit), Fit, Row.bMine && Cell.bMarked ? Style.Selected : Style.Chalk, EInterfaceAlign::Centre);
			}
			else if (Cell.bMarked)
			{
				Pen.Cross(Middle(Column), At, 23.0f, Row.bMine ? Style.Selected : Style.Chalk);
			}
			else
			{
				Pen.Stroke(FVector2D(Middle(Column) - 6.0f, At), FVector2D(Middle(Column) + 6.0f, At), 5.0f, Style.ChalkFaint);
			}

			if (bHere && Column == Menu.GetCell())
			{
				Frame(Pen, Middle(Column) - CellWidth * 0.5f + 6.0f, At - Step * 0.44f, CellWidth - 12.0f, Step * 0.88f);
			}

			Remember(Pen, Middle(Column) - CellWidth * 0.5f, At - Step * 0.5f, CellWidth, Step, Index, Column);
		}
	}

	// What to go by when choosing.
	Pen.Text(Menu.DescribeCurrent(), 1842.0f, 1012.0f, 27.0f, Style.Said, EInterfaceAlign::Right, EInterfaceFont::Print);
}

void FCycleScreens::DrawTallies(FInterfacePen& Pen, const UCycleMenu& Menu, bool bStrike)
{
	const UInterfaceStyle& Style = Pen.Style;

	const TArray<FCycleTally>& Tallies = Menu.GetTallies();

	const float Step = FMath::Min(122.0f, 610.0f / FMath::Max(1, Tallies.Num()));
	const float Size = FMath::Min(96.0f, Step * 0.95f);

	int32 Struck = 0;

	for (int32 Index = 0; Index < Tallies.Num(); ++Index)
	{
		const FCycleTally& Each = Tallies[Index];

		const float X = BoardLeft + 24.0f;
		const float At = 345.0f + Step * Index;
		const float Width = Pen.Measure(Each.Name, Size);

		// Struck out by hand, one after the other, and rubbed as it happens.
		const float Share = Each.bDead && bStrike ? FMath::Clamp((Menu.GetAge() - 0.7f) / FMath::Max(0.05f, Style.StrikeSeconds) - 1.4f * Struck++, 0.0f, 1.0f) : 0.0f;

		FLinearColor Colour = Each.bAlarm ? Style.Alarm : Style.Chalk;

		if (Each.bDead)
		{
			Colour = FMath::Lerp(Colour, Style.ChalkFaint, Share);
		}

		Pen.Text(Each.Name, X, At - Rise(Size), Size, Colour);
		Pen.Text(Each.What, 640.0f, At - Rise(Size * 0.66f), Size * 0.66f, Colour);

		if (Share > 0.0f)
		{
			Pen.Over();
			Pen.Stroke(FVector2D(X - 18.0f, At + 6.0f), FVector2D(X + Width + 34.0f, At - 12.0f), 11.0f, Style.Chalk, Share);
		}
	}
}

void FCycleScreens::DrawPaper(FInterfacePen& Pen, const UCycleMenu& Menu)
{
	const UInterfaceStyle& Style = Pen.Style;

	const TArray<FCycleFigure>& Figures = Menu.GetFigures();

	const float Step = FMath::Min(70.0f, 360.0f / FMath::Max(1, Figures.Num()));
	const float Size = FMath::Min(56.0f, Step * 0.86f);

	for (int32 Index = 0; Index < Figures.Num(); ++Index)
	{
		const FCycleFigure& Each = Figures[Index];

		// The paper hangs a little askew.
		const float At = 235.0f + Step * Index;
		const float Slide = Index * -1.2f;

		const FLinearColor& Colour = Each.bAlarm ? Style.Blood : Style.Ink;

		const float Room = PaperRight - PaperLeft - 24.0f - Pen.Measure(Each.Value, Size);
		const float Fit = Size * FMath::Min(1.0f, Room / FMath::Max(1.0f, Pen.Measure(Each.Label, Size)));

		Pen.Pen(Each.Label, PaperLeft + Slide, At - Rise(Fit), Fit, Colour, EInterfaceAlign::Left, 2.0f);
		Pen.Pen(Each.Value, PaperRight + Slide, At + 8.0f - Rise(Size), Size, Colour, EInterfaceAlign::Right, 2.0f);
		Pen.Line(FVector2D(PaperLeft + Slide, At + Step * 0.42f), FVector2D(PaperRight + Slide, At + Step * 0.42f + 10.0f), 1.5f, Style.InkFaint);
	}
}

void FCycleScreens::DrawBackpack(FInterfacePen& Pen, const UCycleMenu& Menu)
{
	const UInterfaceStyle& Style = Pen.Style;

	Pen.Backdrop(TEXT("Backpack"));

	// The five of the picture.
	static const FVector2D Pockets[] = { { 138.0, 130.0 }, { 524.0, 130.0 }, { 908.0, 130.0 }, { 138.0, 545.0 }, { 524.0, 545.0 } };
	constexpr float Width = 312.0f;
	constexpr float Height = 340.0f;

	const TArray<FName> Packed = Menu.GetPacked();

	bool bFramed = false;

	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Pockets); ++Index)
	{
		const FVector2D& At = Pockets[Index];

		if (Index >= Menu.GetPockets())
		{
			// Sewn shut for whoever is not strong enough.
			Pen.Box(At.X, At.Y, Width, Height, Style.Shade);
			continue;
		}

		if (!Packed.IsValidIndex(Index))
		{
			continue;
		}

		const FName Picture = Menu.GetPicture(Packed[Index]);

		if (const FSlateBrush* Brush = Style.FindPicture(Picture))
		{
			const FVector2D Size = FVector2D(Brush->ImageSize) * 1.5;

			Pen.Picture(Picture, At.X + (Width - Size.X) * 0.5f, At.Y + (Height - Size.Y) * 0.5f, Size.X, Size.Y);
		}
		else
		{
			const FText Name = Menu.GetItemName(Packed[Index]);
			const float Fit = 62.0f * FMath::Min(1.0f, (Width - 40.0f) / FMath::Max(1.0f, Pen.Measure(Name, 62.0f)));

			Pen.Text(Name, At.X + Width * 0.5f, At.Y + Height * 0.5f - Rise(Fit), Fit, Style.Chalk, EInterfaceAlign::Centre, EInterfaceFont::Hand, -6.0f);
		}

		Pen.Over();

		if (!bFramed && Packed[Index] == Menu.GetKind())
		{
			bFramed = true;
			Frame(Pen, At.X - 14.0f, At.Y - 14.0f, Width + 28.0f, Height + 28.0f, 7.0f);
		}
	}

	Pen.Text(Menu.GetTitle(), 925.0f, 745.0f - Rise(104.0f), 104.0f, Style.Chalk, EInterfaceAlign::Left, EInterfaceFont::Hand, -4.0f);

	const TArray<FCycleRow>& Rows = Menu.GetRows();

	const float Step = FMath::Min(86.0f, 660.0f / FMath::Max(1, Rows.Num()));
	const float Size = FMath::Min(60.0f, Step * 0.8f);

	for (int32 Index = 0; Index < Rows.Num(); ++Index)
	{
		const FCycleRow& Row = Rows[Index];

		const float At = 232.0f + Step * Index;

		if (Index == Menu.GetCursor())
		{
			Pen.Highlight(1450.0f, At - Step * 0.32f, 360.0f, Step * 0.62f, Style.HighlightSelected);
			Pen.Over();
		}

		const float Fit = Size * FMath::Min(1.0f, 290.0f / FMath::Max(1.0f, Pen.Measure(Row.Label, Size)));

		Pen.Pen(Row.Label, 1458.0f, At - Rise(Fit), Fit, Style.Ink);
		Pen.Pen(Row.Value, 1805.0f, At - Rise(Size), Size, Style.Ink, EInterfaceAlign::Right);
		Pen.Line(FVector2D(1448.0f, At + Step * 0.4f), FVector2D(1812.0f, At + Step * 0.4f - 3.0f), 1.5f, Style.InkFaint);

		Remember(Pen, 1440.0f, At - Step * 0.5f, 385.0f, Step, Index);
	}
}

void FCycleScreens::DrawMap(FInterfacePen& Pen, const UCycleMenu& Menu)
{
	const UInterfaceStyle& Style = Pen.Style;

	Pen.Backdrop(TEXT("Map"));

	constexpr float NameSize = 74.0f;
	constexpr float TagSize = 52.0f;
	constexpr float HeadSize = 82.0f;
	constexpr float TapeWide = 236.0f;
	constexpr float TapeTall = 76.0f;

	const TArray<FCycleRow>& Rows = Menu.GetRows();
	const TArray<FCycleSpot>& Spots = Menu.GetSpots();

	// A strip of tape with a name on it, about its middle.
	const auto Tape = [&](const FText& Name, const FVector2D& At, float Angle, bool bYellow, bool bAlarm, float Alpha)
	{
		const float Wide = FMath::Max(TapeWide, Pen.Measure(Name, 62.0f) + 56.0f);

		Pen.Over();
		Pen.Picture(TEXT("Tape"), At.X - Wide * 0.5f + 5.0f, At.Y - TapeTall * 0.5f + 8.0f, Wide, TapeTall, Style.Shadow.CopyWithNewOpacity(Style.Shadow.A * Alpha), Angle);
		Pen.Over();
		Pen.Picture(TEXT("Tape"), At.X - Wide * 0.5f, At.Y - TapeTall * 0.5f, Wide, TapeTall, FLinearColor(1.0f, 1.0f, 1.0f, Alpha), Angle);
		Pen.Over();

		if (bYellow)
		{
			const float Text = Pen.Measure(Name, 62.0f);

			Pen.Highlight(At.X - Text * 0.5f - 10.0f, At.Y - 24.0f, Text + 20.0f, 46.0f, Style.HighlightSelected);
			Pen.Over();
		}

		Pen.Pen(Name, At.X, At.Y - Rise(62.0f), 62.0f, (bAlarm ? Style.Blood : Style.Ink).CopyWithNewOpacity(Alpha), EInterfaceAlign::Centre, Angle);
	};

	const FCycleSurvivor* Held = Menu.FindSurvivor(Menu.GetHeld());

	for (int32 Index = 0; Index < Spots.Num(); ++Index)
	{
		const FCycleSpot& Spot = Spots[Index];

		const bool bHere = Index == Menu.GetCursor();
		const float X = Spot.At.X;
		const float Y = Spot.At.Y;

		if (bHere)
		{
			Pen.Highlight(X - 12.0f, Y - 30.0f, Pen.Measure(Spot.Name, NameSize) + 24.0f, 58.0f, Style.HighlightSelected);
			Pen.Over();
		}

		// Been there: faded, with a cross over it, and nothing else to know.
		if (Spot.bVisited)
		{
			const float Wide = Pen.Measure(Spot.Name, NameSize);

			Pen.Pen(Spot.Name, X, Y - Rise(NameSize), NameSize, Style.MapInk.CopyWithNewOpacity(0.65f));
			Pen.Over();
			Pen.Stroke(FVector2D(X - 14.0f, Y - 26.0f), FVector2D(X + Wide + 14.0f, Y + 26.0f), 7.0f, Style.Blood);
			Pen.Stroke(FVector2D(X - 10.0f, Y + 28.0f), FVector2D(X + Wide + 10.0f, Y - 24.0f), 7.0f, Style.Blood);
			continue;
		}

		Pen.Pen(Spot.Name, X, Y - Rise(NameSize), NameSize, Style.MapInk);

		float Tag = X;

		for (const FName Item : Spot.Likely)
		{
			const FText Name = Menu.GetItemName(Item);
			const float Wide = Pen.Measure(Name, TagSize);
			const FLinearColor* Colour = Style.Highlighters.Find(Item);

			Pen.Highlight(Tag - 4.0f, Y + 43.0f, Wide + 14.0f, 38.0f, Colour ? *Colour : Style.HighlightSelected);
			Pen.Over();
			Pen.Pen(Name, Tag + 3.0f, Y + 62.0f - Rise(TagSize), TagSize, Style.MapInk);

			Tag += Wide + 28.0f;
		}

		// Whoever lies there: their name, struck out. One over the other, for none to
		// leave the map.
		const float Lost = X + Pen.Measure(Spot.Name, NameSize) + 34.0f;
		float Row = Y - 12.0f * FMath::Max(0, Spot.Lost.Num() - 1);

		for (const FText& Name : Spot.Lost)
		{
			const float Wide = Pen.Measure(Name, TagSize);

			Pen.Pen(Name, Lost, Row + 4.0f - Rise(TagSize), TagSize, Style.Blood);
			Pen.Over();
			Pen.Stroke(FVector2D(Lost - 6.0f, Row + 6.0f), FVector2D(Lost + Wide + 6.0f, Row - 2.0f), 5.0f, Style.Blood);

			Row += 34.0f;
		}

		for (int32 Head = 0; Head < Spot.Heads; ++Head)
		{
			Pen.Picture(TEXT("Head"), X + 2.0f + Head * 65.0f, Y + 84.0f, HeadSize, HeadSize, Style.Blood);
		}

		const FVector2D Where(X + 20.0f + Spot.Heads * 65.0f + TapeWide * 0.5f, Y + 132.0f);

		if (const FCycleSurvivor* There = Menu.FindSurvivor(Rows[Index].Survivor))
		{
			Tape(FText::AsCultureInvariant(There->Name), Where, 2.0f, Rows[Index].bMine, Rows[Index].bAlarm, 1.0f);
		}
		else if (bHere && Held)
		{
			// About to be stuck there.
			Tape(FText::AsCultureInvariant(Held->Name), Where, -3.0f, false, Held->bInfected, 0.5f);
		}

		Remember(Pen, X - 20.0f, Y - 45.0f, FMath::Max(Tag - X, 65.0f * Spot.Heads + TapeWide + 20.0f) + 40.0f, 220.0f, Index);
	}

	for (int32 Index = Spots.Num(); Index < Rows.Num(); ++Index)
	{
		const FVector2D At = UCycleMenu::GetTape(Index - Spots.Num());
		const float Angle = Index % 2 ? 2.0f : -2.0f;

		Tape(Rows[Index].Label, At, Angle, Rows[Index].Survivor == Menu.GetHeld(), Rows[Index].bAlarm, 1.0f);

		if (Index == Menu.GetCursor())
		{
			Pen.Over();
			Frame(Pen, At.X - TapeWide * 0.5f - 12.0f, At.Y - TapeTall * 0.5f - 8.0f, TapeWide + 24.0f, TapeTall + 16.0f);
		}

		Remember(Pen, At.X - TapeWide * 0.5f, At.Y - 55.0f, TapeWide, 110.0f, Index);
	}
}

void FCycleScreens::DrawTalk(FInterfacePen& Pen, const UCycleMenu& Menu)
{
	const UInterfaceStyle& Style = Pen.Style;

	const float Top = 690.0f;

	Pen.Picture(TEXT("Cardboard"), 128.0f, Top - 5.0f, 1662.0f, 305.0f);
	Pen.Over();

	// Half over the edge, and over the world: it needs its shadow.
	Pen.Pen(Menu.GetTitle(), 194.0f, 684.0f - Rise(100.0f) + 4.0f, 100.0f, Style.Shadow, EInterfaceAlign::Left, -4.0f);
	Pen.Over();
	Pen.Text(Menu.GetTitle(), 190.0f, 684.0f - Rise(100.0f), 100.0f, Style.Chalk, EInterfaceAlign::Left, EInterfaceFont::Hand, -4.0f);

	Pen.Paragraph(Menu.GetSaid(), 198.0f, 772.0f, 730.0f, 39.0f, Style.Said);

	const TArray<FCycleRow>& Rows = Menu.GetRows();

	const float Step = FMath::Min(75.0f, 236.0f / FMath::Max(1, Rows.Num()));
	const float Size = FMath::Min(39.0f, Step * 0.62f);

	// In the middle of the strip when they are few.
	const float First = Top + 152.0f - Step * (Rows.Num() - 1) * 0.5f;

	for (int32 Index = 0; Index < Rows.Num(); ++Index)
	{
		const FCycleRow& Row = Rows[Index];

		const float At = First + Step * Index;

		Pen.Text(Row.Label, 1050.0f, At - Rise(Size), Size, Index == Menu.GetCursor() ? Style.Selected : Style.SaidFaint, EInterfaceAlign::Left, EInterfaceFont::Print);

		Remember(Pen, 1030.0f, At - Step * 0.5f, 720.0f, Step, Index);
	}
}

void FCycleScreens::DrawControls(FInterfacePen& Pen, const UCycleMenu& Menu)
{
	const UInterfaceStyle& Style = Pen.Style;

	float Y = 390.0f;

	for (const FCycleControl& Each : Menu.Controls)
	{
		Pen.Text(Pen.bGamepad ? Each.Gamepad : Each.Keyboard, 1280.0f, Y, 30.0f, Style.Said, EInterfaceAlign::Right, EInterfaceFont::Print);
		Pen.Text(Each.Does, 1320.0f, Y, 30.0f, Style.SaidFaint, EInterfaceAlign::Left, EInterfaceFont::Print);

		Y += 46.0f;
	}
}

void FCycleScreens::DrawHints(FInterfacePen& Pen, const UCycleMenu& Menu)
{
	float X = Menu.GetScreen() == ECycleScreen::Talk ? 138.0f : 78.0f;

	for (const FCycleHint& Hint : Menu.GetHints())
	{
		const FText Keyboard = Hint.Button == ECycleButton::Use ? NSLOCTEXT("Cycle", "KeyEnter", "Enter") : Hint.Button == ECycleButton::Back ? NSLOCTEXT("Cycle", "KeyEsc", "Esc")
			: Hint.Button == ECycleButton::First ? INVTEXT("Q") : INVTEXT("F");
		const FText Gamepad = Hint.Button == ECycleButton::Use ? INVTEXT("A") : Hint.Button == ECycleButton::Back ? INVTEXT("B")
			: Hint.Button == ECycleButton::First ? INVTEXT("X") : INVTEXT("Y");

		const float Next = Pen.Key({ Keyboard, Gamepad, Hint.Does }, X, 1020.0f, 27.0f);

		Remember(Pen, X, 1012.0f, Next - X - 24.0f, 56.0f, INDEX_NONE);
		Areas.Last().Button = Hint.Button;

		X = Next;
	}
}
