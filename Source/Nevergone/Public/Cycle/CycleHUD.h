// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Night/NightHUD.h"
#include "CycleHUD.generated.h"

class UCycleMenu;

// ---------------------------------------------------------------------------
// ACycleHUD
//
// The shelter by day: what is in reach, the campaign's line at the top, and
// the screens UCycleMenu writes. It remembers where it drew each row, for the
// mouse.
// ---------------------------------------------------------------------------
UCLASS()
class NEVERGONE_API ACycleHUD : public ANightHUD
{
	GENERATED_BODY()

public:

	virtual void DrawHUD() override;

	// What is under a point of the screen, in pixels. Column is INDEX_NONE off
	// the board's columns. False when no row is there.
	bool FindRow(const FVector2D& Point, int32& OutRow, int32& OutColumn) const;

private:

	struct FArea
	{
		FBox2D Box;
		int32 Row;
		int32 Column;
	};

	void DrawWalk();
	void DrawMenu(const UCycleMenu& Menu);
	void DrawBoard(const UCycleMenu& Menu, float X, float Y, float Width);

	// Text broken into lines that fit Width. Returns the height it took.
	float Paragraph(const FText& What, float X, float Y, float Width, float Size, const FLinearColor& Colour);

	void Remember(float X, float Y, float Width, float Height, int32 Row, int32 Column = INDEX_NONE);

	TArray<FArea> Areas;
};
