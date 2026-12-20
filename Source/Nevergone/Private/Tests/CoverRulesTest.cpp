// Copyright Xyzto Works

#include "Misc/AutomationTest.h"
#include "Types/CoverRules.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneCoverPushTest, "Nevergone.Excursion.Cover.Push",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneCoverPushTest::RunTest(const FString& Parameters)
{
	// The wall is to the north (X+), so the surface normal points south.
	const FVector Normal(-1.0, 0.0, 0.0);

	// The time only grows while the push goes on.
	TestEqual(TEXT("Starts at zero"), CoverRules::AccumulatePush(0.0f, true, 0.1f), 0.1f);
	TestEqual(TEXT("Keeps growing"), CoverRules::AccumulatePush(0.1f, true, 0.1f), 0.2f);
	TestEqual(TEXT("Stops and starts over"), CoverRules::AccumulatePush(0.15f, false, 0.1f), 0.0f);
	TestEqual(TEXT("A negative step never rewinds"), CoverRules::AccumulatePush(0.1f, true, -1.0f), 0.1f);

	TestFalse(TEXT("Too short"), CoverRules::HasPushedLongEnough(0.19f, 0.2f));
	TestTrue(TEXT("Long enough"), CoverRules::HasPushedLongEnough(0.2f, 0.2f));

	// Pushing into the wall, straight and at an angle.
	TestTrue(TEXT("Straight into it"), CoverRules::IsPushingIntoSurface(FVector(1.0, 0.0, 0.0), Normal, 0.5f));
	TestTrue(TEXT("Half-strength stick, same direction"),
		CoverRules::IsPushingIntoSurface(FVector(0.4, 0.0, 0.0), Normal, 0.5f));
	TestTrue(TEXT("A diagonal still pushes"), CoverRules::IsPushingIntoSurface(FVector(1.0, 0.5, 0.0), Normal, 0.5f));

	// Along the wall, away from it or at rest is not a push.
	TestFalse(TEXT("Along the wall"), CoverRules::IsPushingIntoSurface(FVector(0.0, 1.0, 0.0), Normal, 0.5f));
	TestFalse(TEXT("Too steep a diagonal"), CoverRules::IsPushingIntoSurface(FVector(0.3, 1.0, 0.0), Normal, 0.5f));
	TestFalse(TEXT("Away from it"), CoverRules::IsPushingIntoSurface(FVector(-1.0, 0.0, 0.0), Normal, 0.5f));
	TestFalse(TEXT("Stick at rest"), CoverRules::IsPushingIntoSurface(FVector::ZeroVector, Normal, 0.5f));

	// Only the horizontal part counts.
	TestTrue(TEXT("Z is ignored"), CoverRules::IsPushingIntoSurface(FVector(1.0, 0.0, 5.0), Normal, 0.5f));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneCoverExitTest, "Nevergone.Excursion.Cover.Exit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneCoverExitTest::RunTest(const FString& Parameters)
{
	const FVector Normal(-1.0, 0.0, 0.0);

	// Away from the wall leaves, whatever the stick's strength.
	TestTrue(TEXT("Straight away"), CoverRules::ShouldExitByStick(FVector(-1.0, 0.0, 0.0), Normal, 0.5f));
	TestTrue(TEXT("Away at an angle"), CoverRules::ShouldExitByStick(FVector(-1.0, 0.5, 0.0), Normal, 0.5f));
	TestTrue(TEXT("Away, half a stick"), CoverRules::ShouldExitByStick(FVector(-0.4, 0.0, 0.0), Normal, 0.5f));

	// Along the wall or into it stays.
	TestFalse(TEXT("Along the wall"), CoverRules::ShouldExitByStick(FVector(0.0, 1.0, 0.0), Normal, 0.5f));
	TestFalse(TEXT("Mostly along the wall"), CoverRules::ShouldExitByStick(FVector(-0.3, 1.0, 0.0), Normal, 0.5f));
	TestFalse(TEXT("Into the wall"), CoverRules::ShouldExitByStick(FVector(1.0, 0.0, 0.0), Normal, 0.5f));
	TestFalse(TEXT("Stick at rest"), CoverRules::ShouldExitByStick(FVector::ZeroVector, Normal, 0.5f));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneCoverSlideTest, "Nevergone.Excursion.Cover.Slide",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneCoverSlideTest::RunTest(const FString& Parameters)
{
	const FVector Normal(-1.0, 0.0, 0.0);

	// Z cross the normal: the left of the survivor's back (Y-) here.
	const FVector Tangent = CoverRules::SlideTangent(Normal);

	TestTrue(TEXT("The tangent runs along the wall"), Tangent.Equals(FVector(0.0, -1.0, 0.0), KINDA_SMALL_NUMBER));
	TestTrue(TEXT("The tangent is flat and unit"), FMath::IsNearlyEqual(Tangent.Size(), 1.0));

	TestEqual(TEXT("Along the tangent is positive"), CoverRules::SlideAxis(FVector(0.0, -1.0, 0.0), Normal), 1.0f);
	TestEqual(TEXT("Against the tangent is negative"), CoverRules::SlideAxis(FVector(0.0, 1.0, 0.0), Normal), -1.0f);
	TestEqual(TEXT("Into the wall does not slide"), CoverRules::SlideAxis(FVector(1.0, 0.0, 0.0), Normal), 0.0f);
	TestEqual(TEXT("Half a stick, half the slide"), CoverRules::SlideAxis(FVector(0.0, -0.5, 0.0), Normal), 0.5f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneCoverHeightTest, "Nevergone.Excursion.Cover.Height",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneCoverHeightTest::RunTest(const FString& Parameters)
{
	// A wall stops both probes, furniture only the low one.
	TestTrue(TEXT("Wall"), CoverRules::ClassifyHeight(true, true) == ECoverHeight::High);
	TestTrue(TEXT("Furniture"), CoverRules::ClassifyHeight(false, true) == ECoverHeight::Low);
	TestTrue(TEXT("Nothing there"), CoverRules::ClassifyHeight(false, false) == ECoverHeight::None);

	// The standing probe alone (a ledge up high) is still a wall.
	TestTrue(TEXT("High probe only"), CoverRules::ClassifyHeight(true, false) == ECoverHeight::High);

	// The marker wins over the geometry.
	TestTrue(TEXT("Automatic keeps the geometry"),
		CoverRules::ResolveHeight(ECoverHeight::Low, ECoverHeightOverride::Automatic, false) == ECoverHeight::Low);
	TestTrue(TEXT("Forced high"),
		CoverRules::ResolveHeight(ECoverHeight::Low, ECoverHeightOverride::High, false) == ECoverHeight::High);
	TestTrue(TEXT("Forced low"),
		CoverRules::ResolveHeight(ECoverHeight::High, ECoverHeightOverride::Low, false) == ECoverHeight::Low);
	TestTrue(TEXT("Forced height makes cover out of nothing"),
		CoverRules::ResolveHeight(ECoverHeight::None, ECoverHeightOverride::Low, false) == ECoverHeight::Low);
	TestTrue(TEXT("Exclusion beats everything"),
		CoverRules::ResolveHeight(ECoverHeight::High, ECoverHeightOverride::High, true) == ECoverHeight::None);

	// Names, for the logs.
	TestEqual(TEXT("Low name"), FString(CoverRules::HeightName(ECoverHeight::Low)), FString(TEXT("low")));
	TestEqual(TEXT("High name"), FString(CoverRules::HeightName(ECoverHeight::High)), FString(TEXT("high")));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneCoverEntryTest, "Nevergone.Excursion.Cover.Entry",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneCoverEntryTest::RunTest(const FString& Parameters)
{
	// A wall is a surface, a floor or a steep ramp is not.
	TestTrue(TEXT("Wall"), CoverRules::IsSurfaceUsable(FVector(-1.0, 0.0, 0.0), 0.3f));
	TestTrue(TEXT("Slightly leaning wall"), CoverRules::IsSurfaceUsable(FVector(-0.95, 0.0, 0.2), 0.3f));
	TestFalse(TEXT("Ramp"), CoverRules::IsSurfaceUsable(FVector(-0.7, 0.0, 0.7), 0.3f));
	TestFalse(TEXT("Floor"), CoverRules::IsSurfaceUsable(FVector(0.0, 0.0, 1.0), 0.3f));
	TestFalse(TEXT("Ceiling"), CoverRules::IsSurfaceUsable(FVector(0.0, 0.0, -1.0), 0.3f));

	// Everything in order enters.
	TestTrue(TEXT("Wall"), CoverRules::CanEnter(ECoverHeight::High, true, true, false));
	TestTrue(TEXT("Furniture"), CoverRules::CanEnter(ECoverHeight::Low, true, true, false));

	// Anything missing does not.
	TestFalse(TEXT("Not cover"), CoverRules::CanEnter(ECoverHeight::None, true, true, false));
	TestFalse(TEXT("Surface not usable"), CoverRules::CanEnter(ECoverHeight::High, false, true, false));
	TestFalse(TEXT("Too small"), CoverRules::CanEnter(ECoverHeight::High, true, false, false));

	// Nobody stops in a doorway, however good the wall.
	TestFalse(TEXT("Doorway"), CoverRules::CanEnter(ECoverHeight::High, true, true, true));
	TestFalse(TEXT("Doorway, low"), CoverRules::CanEnter(ECoverHeight::Low, true, true, true));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneCoverAdjacentTest, "Nevergone.Excursion.Cover.Adjacent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneCoverAdjacentTest::RunTest(const FString& Parameters)
{
	const FVector Origin(0.0, 0.0, 100.0);

	// Pushing to Y+.
	const FVector Direction(0.0, 1.0, 0.0);

	TArray<FVector> Points;
	Points.Add(FVector(0.0, 300.0, 0.0));    // 0: ahead but too far
	Points.Add(FVector(0.0, -100.0, 0.0));   // 1: behind
	Points.Add(FVector(10.0, 150.0, 50.0));  // 2: ahead, within reach (Z is ignored)
	Points.Add(FVector(0.0, 90.0, 0.0));     // 3: ahead and nearer

	TestEqual(TEXT("The nearest one ahead"), CoverRules::PickAdjacent(Origin, Direction, Points, 200.0f, 0.5f), 3);

	// Without the nearer one the next is picked.
	Points.RemoveAt(3);

	TestEqual(TEXT("The next one"), CoverRules::PickAdjacent(Origin, Direction, Points, 200.0f, 0.5f), 2);

	// Out of reach, or behind, picks nothing.
	TestEqual(TEXT("Out of reach"), CoverRules::PickAdjacent(Origin, Direction, Points, 100.0f, 0.5f), (int32)INDEX_NONE);
	TestEqual(TEXT("Behind"), CoverRules::PickAdjacent(Origin, FVector(0.0, -1.0, 0.0), TArray<FVector>{ FVector(0.0, 150.0, 0.0) }, 200.0f, 0.5f), (int32)INDEX_NONE);

	// A point to the side is outside the cone.
	TestEqual(TEXT("To the side"),
		CoverRules::PickAdjacent(Origin, Direction, TArray<FVector>{ FVector(150.0, 10.0, 0.0) }, 200.0f, 0.5f), (int32)INDEX_NONE);

	// Nothing to pick from, or no direction.
	TestEqual(TEXT("No points"), CoverRules::PickAdjacent(Origin, Direction, TArray<FVector>(), 200.0f, 0.5f), (int32)INDEX_NONE);
	TestEqual(TEXT("No direction"), CoverRules::PickAdjacent(Origin, FVector::ZeroVector, Points, 200.0f, 0.5f), (int32)INDEX_NONE);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
