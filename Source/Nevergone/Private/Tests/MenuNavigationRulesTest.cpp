// Copyright Xyzto Works

#include "Misc/AutomationTest.h"
#include "Types/MenuNavigationRules.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneMenuNavigationQuantityTest, "Nevergone.UI.MenuNavigation.Quantity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneMenuNavigationQuantityTest::RunTest(const FString& Parameters)
{
	// A stack of 5: steps of one.
	TestEqual(TEXT("Right adds one"), MenuNavigationRules::StepQuantity(3, 1, 1, 5), 4);
	TestEqual(TEXT("Left takes one"), MenuNavigationRules::StepQuantity(3, -1, 1, 5), 2);

	// The ends stop.
	TestEqual(TEXT("Past the maximum stays at it"), MenuNavigationRules::StepQuantity(5, 1, 1, 5), 5);
	TestEqual(TEXT("Below the minimum stays at it"), MenuNavigationRules::StepQuantity(1, -1, 1, 5), 1);

	// Up and Down jump to the ends.
	TestEqual(TEXT("Up goes to the maximum"), MenuNavigationRules::StepQuantity(2, MAX_int32, 1, 5), 5);
	TestEqual(TEXT("Down goes to the minimum"), MenuNavigationRules::StepQuantity(4, MIN_int32, 1, 5), 1);

	// A value already outside the range is brought back in.
	TestEqual(TEXT("Out of range comes back"), MenuNavigationRules::StepQuantity(9, 0, 1, 5), 5);

	// A broken range falls to the minimum.
	TestEqual(TEXT("Max below min"), MenuNavigationRules::StepQuantity(3, 1, 2, 1), 2);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneMenuNavigationHighlightTest, "Nevergone.UI.MenuNavigation.Highlight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneMenuNavigationHighlightTest::RunTest(const FString& Parameters)
{
	// Three options: Equip, Use, Drop.
	TestEqual(TEXT("Down moves to the next"), MenuNavigationRules::MoveHighlight(0, 1, 3), 1);
	TestEqual(TEXT("Up moves to the previous"), MenuNavigationRules::MoveHighlight(2, -1, 3), 1);

	// The ends stop, like the grids.
	TestEqual(TEXT("Up on the first stays"), MenuNavigationRules::MoveHighlight(0, -1, 3), 0);
	TestEqual(TEXT("Down on the last stays"), MenuNavigationRules::MoveHighlight(2, 1, 3), 2);

	// A single option never moves.
	TestEqual(TEXT("One option"), MenuNavigationRules::MoveHighlight(0, 1, 1), 0);

	// No highlight yet starts on the first option.
	TestEqual(TEXT("From none"), MenuNavigationRules::MoveHighlight(INDEX_NONE, 1, 3), 0);
	TestEqual(TEXT("From past the end"), MenuNavigationRules::MoveHighlight(7, -1, 3), 0);

	// Without options there is nothing to highlight.
	TestEqual(TEXT("No options"), MenuNavigationRules::MoveHighlight(0, 1, 0), (int32)INDEX_NONE);

	return true;
}

#endif
