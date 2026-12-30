// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"

class FInterfacePen;
class UCycleMenu;
enum class ECycleButton : uint8;
enum class EInterfaceAlign : uint8;

// ---------------------------------------------------------------------------
// FCycleScreens
//
// Draws what UCycleMenu says, with FInterfacePen, and remembers where it drew
// each thing, for the mouse.
// ---------------------------------------------------------------------------
class NEVERGONE_API FCycleScreens
{
public:

	void Draw(FInterfacePen& Pen, const UCycleMenu& Menu);

	// What is under a point, in the pen's units. Cell is INDEX_NONE off the
	// places of a row. Button is set, and Row is not, over a hint.
	bool Find(const FVector2D& Point, int32& OutRow, int32& OutCell, TOptional<ECycleButton>& OutButton) const;

private:

	struct FArea
	{
		FBox2D Box;
		int32 Row = INDEX_NONE;
		int32 Cell = INDEX_NONE;
		TOptional<ECycleButton> Button;
	};

	void DrawList(FInterfacePen& Pen, const UCycleMenu& Menu, float X, float Y, float Step, float Size, float ValueX, int32 InSight = MAX_int32 / 2);
	void DrawBoard(FInterfacePen& Pen, const UCycleMenu& Menu);
	void DrawTallies(FInterfacePen& Pen, const UCycleMenu& Menu, bool bStrike);
	void DrawPaper(FInterfacePen& Pen, const UCycleMenu& Menu);
	void DrawBackpack(FInterfacePen& Pen, const UCycleMenu& Menu);
	void DrawMap(class FInterfacePen& Pen, const UCycleMenu& Menu);
	void DrawTalk(FInterfacePen& Pen, const UCycleMenu& Menu);
	void DrawControls(FInterfacePen& Pen, const UCycleMenu& Menu);
	void DrawHints(FInterfacePen& Pen, const UCycleMenu& Menu);

	// Chalk around something the cursor is on.
	void Frame(FInterfacePen& Pen, float X, float Y, float Width, float Height, float Thickness = 5.0f) const;

	void Remember(const FInterfacePen& Pen, float X, float Y, float Width, float Height, int32 Row, int32 Cell = INDEX_NONE);

	TArray<FArea> Areas;
};
