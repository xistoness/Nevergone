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

	// Pushing to Y+, away from a wall that faces X+.
	const FVector Direction(0.0, 1.0, 0.0);

	const FVector Facing(1.0, 0.0, 0.0);

	// Every point faces like the cover left, unless a test says otherwise.
	const auto Same = [&Facing](int32 Count)
	{
		TArray<FVector> Normals;

		for (int32 Index = 0; Index < Count; ++Index)
		{
			Normals.Add(Facing);
		}

		return Normals;
	};

	const auto Pick = [&](const TArray<FVector>& Points, const TArray<FVector>& Normals, const FVector& Toward,
		float MaxDistance)
	{
		return CoverRules::PickAdjacent(Origin, Toward, Points, Normals, Facing, MaxDistance, 0.5f, 0.7f);
	};

	TArray<FVector> Points;
	Points.Add(FVector(0.0, 300.0, 0.0));    // 0: ahead but too far
	Points.Add(FVector(0.0, -100.0, 0.0));   // 1: behind
	Points.Add(FVector(10.0, 150.0, 50.0));  // 2: ahead, within reach (Z is ignored)
	Points.Add(FVector(0.0, 90.0, 0.0));     // 3: ahead and nearer

	TestEqual(TEXT("The nearest one ahead"), Pick(Points, Same(4), Direction, 200.0f), 3);

	// Without the nearer one the next is picked.
	Points.RemoveAt(3);

	TestEqual(TEXT("The next one"), Pick(Points, Same(3), Direction, 200.0f), 2);

	// Out of reach, or behind, picks nothing.
	TestEqual(TEXT("Out of reach"), Pick(Points, Same(3), Direction, 100.0f), (int32)INDEX_NONE);
	TestEqual(TEXT("Behind"), Pick(TArray<FVector>{ FVector(0.0, 150.0, 0.0) }, Same(1), FVector(0.0, -1.0, 0.0), 200.0f),
		(int32)INDEX_NONE);

	// A point to the side is outside the cone.
	TestEqual(TEXT("To the side"), Pick(TArray<FVector>{ FVector(150.0, 10.0, 0.0) }, Same(1), Direction, 200.0f),
		(int32)INDEX_NONE);

	// Nothing to pick from, no direction, or normals that do not match the points.
	TestEqual(TEXT("No points"), Pick(TArray<FVector>(), TArray<FVector>(), Direction, 200.0f), (int32)INDEX_NONE);
	TestEqual(TEXT("No direction"), Pick(Points, Same(3), FVector::ZeroVector, 200.0f), (int32)INDEX_NONE);
	TestEqual(TEXT("Normals missing"), Pick(Points, Same(1), Direction, 200.0f), (int32)INDEX_NONE);

	// A doorway: the wall turning a corner is nearer, the wall that goes on
	// past the gap is farther and faces the same way. The one that goes on wins.
	TArray<FVector> Corner;
	Corner.Add(FVector(40.0, 80.0, 0.0));    // 0: the room's wall, at a right angle (faces Y-)
	Corner.Add(FVector(34.0, 170.0, 0.0));   // 1: the wall past the gap (faces X+)

	TArray<FVector> CornerNormals;
	CornerNormals.Add(FVector(0.0, -1.0, 0.0));
	CornerNormals.Add(Facing);

	TestEqual(TEXT("The wall that goes on beats the corner"), Pick(Corner, CornerNormals, Direction, 250.0f), 1);

	// With only the corner around, the corner is still a cover to go to.
	TestEqual(TEXT("The corner when nothing goes on"),
		Pick(TArray<FVector>{ Corner[0] }, TArray<FVector>{ CornerNormals[0] }, Direction, 250.0f), 0);

	// Between two that face alike the nearer wins, and between two that do not, too.
	TestEqual(TEXT("The nearer of those that go on"),
		Pick(TArray<FVector>{ FVector(34.0, 200.0, 0.0), FVector(34.0, 150.0, 0.0) }, Same(2), Direction, 250.0f), 1);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneCoverSpeedTest, "Nevergone.Excursion.Cover.Speed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneCoverSpeedTest::RunTest(const FString& Parameters)
{
	// A wall that faces X+: into it is X-.
	const FVector Normal(1.0, 0.0, 0.0);

	TestEqual(TEXT("Straight into it"), CoverRules::SpeedIntoSurface(FVector(-300.0, 0.0, 0.0), Normal), 300.0f);
	TestEqual(TEXT("Sliding along it"), CoverRules::SpeedIntoSurface(FVector(0.0, 300.0, 0.0), Normal), 0.0f);
	TestEqual(TEXT("Backing off it"), CoverRules::SpeedIntoSurface(FVector(200.0, 0.0, 0.0), Normal), 0.0f);
	TestEqual(TEXT("At rest"), CoverRules::SpeedIntoSurface(FVector::ZeroVector, Normal), 0.0f);
	TestEqual(TEXT("A scrape: only the part into it"), CoverRules::SpeedIntoSurface(FVector(-20.0, 250.0, 0.0), Normal), 20.0f);
	TestEqual(TEXT("Falling is not into it"), CoverRules::SpeedIntoSurface(FVector(0.0, 0.0, -900.0), Normal), 0.0f);
	TestEqual(TEXT("A flat normal"), CoverRules::SpeedIntoSurface(FVector(-300.0, 0.0, 0.0), FVector(0.0, 0.0, 1.0)), 0.0f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneCoverCandidateTest, "Nevergone.Excursion.Cover.Candidate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneCoverCandidateTest::RunTest(const FString& Parameters)
{
	// A wall or a fixed piece of furniture that blocks pawns.
	TestTrue(TEXT("Solid, not a physics body"), CoverRules::IsCoverCandidate(true, false, false));

	// A trigger or a device box that only overlaps is never cover, marked or not.
	TestFalse(TEXT("Overlap only"), CoverRules::IsCoverCandidate(false, false, false));
	TestFalse(TEXT("Overlap only, marked as cover"), CoverRules::IsCoverCandidate(false, false, true));
	TestFalse(TEXT("Overlap only physics body, marked"), CoverRules::IsCoverCandidate(false, true, true));

	// A knockable prop needs the marker on top of blocking.
	TestFalse(TEXT("Physics body without the marker"), CoverRules::IsCoverCandidate(true, true, false));
	TestTrue(TEXT("Physics body with the marker"), CoverRules::IsCoverCandidate(true, true, true));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneCoverProfileTest, "Nevergone.Excursion.Cover.Profile",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneCoverProfileTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("A named profile, untouched"), CoverRules::ShouldRestoreByProfile(true, true, true, true));

	// Custom before: there is no name to go back to.
	TestFalse(TEXT("Was Custom"), CoverRules::ShouldRestoreByProfile(false, true, true, true));

	// Something else changed the component meanwhile: leave it be.
	TestFalse(TEXT("Another profile was set"), CoverRules::ShouldRestoreByProfile(true, false, true, true));
	TestFalse(TEXT("Collision was switched"), CoverRules::ShouldRestoreByProfile(true, true, false, true));
	TestFalse(TEXT("Object type changed"), CoverRules::ShouldRestoreByProfile(true, true, true, false));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneCoverSurfaceMovedTest, "Nevergone.Excursion.Cover.SurfaceMoved",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneCoverSurfaceMovedTest::RunTest(const FString& Parameters)
{
	const FTransform Anchor(FRotator(0.0, 30.0, 0.0), FVector(100.0, 200.0, 50.0));

	TestFalse(TEXT("Still"), CoverRules::HasSurfaceMoved(Anchor, Anchor, 15.0f, 10.0f));

	// A nudge within the tolerance is still the same cover.
	FTransform Nudged = Anchor;
	Nudged.AddToTranslation(FVector(10.0, 0.0, 0.0));
	TestFalse(TEXT("Nudged within tolerance"), CoverRules::HasSurfaceMoved(Anchor, Nudged, 15.0f, 10.0f));

	// Pushed farther, in any direction, is gone.
	FTransform Pushed = Anchor;
	Pushed.AddToTranslation(FVector(0.0, 0.0, 40.0));
	TestTrue(TEXT("Pushed away"), CoverRules::HasSurfaceMoved(Anchor, Pushed, 15.0f, 10.0f));

	// Turned: a little is fine, a lot is not.
	const FTransform TurnedLittle(FRotator(0.0, 35.0, 0.0), Anchor.GetLocation());
	const FTransform TurnedMuch(FRotator(0.0, 90.0, 0.0), Anchor.GetLocation());
	TestFalse(TEXT("Turned a little"), CoverRules::HasSurfaceMoved(Anchor, TurnedLittle, 15.0f, 10.0f));
	TestTrue(TEXT("Turned a lot"), CoverRules::HasSurfaceMoved(Anchor, TurnedMuch, 15.0f, 10.0f));

	// The scale is not a movement.
	FTransform Scaled = Anchor;
	Scaled.SetScale3D(FVector(2.0));
	TestFalse(TEXT("Scaled"), CoverRules::HasSurfaceMoved(Anchor, Scaled, 15.0f, 10.0f));

	TestEqual(TEXT("Exit reason name"), FString(CoverRules::ExitReasonName(ECoverExitReason::SurfaceMoved)),
		FString(TEXT("surface moved")));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneCoverSlideAxisTest, "Nevergone.Excursion.Cover.SlideVelocity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneCoverSlideAxisTest::RunTest(const FString& Parameters)
{
	// The survivor faces -X (the wall is to +X): its right is Y-, the tangent.
	const FVector Normal(-1.0, 0.0, 0.0);

	TestEqual(TEXT("Full speed to the right"), CoverRules::SlideAxisFromVelocity(FVector(0.0, -300.0, 0.0), Normal, 300.0f), 1.0f);
	TestEqual(TEXT("Full speed to the left"), CoverRules::SlideAxisFromVelocity(FVector(0.0, 300.0, 0.0), Normal, 300.0f), -1.0f);
	TestEqual(TEXT("Half speed"), CoverRules::SlideAxisFromVelocity(FVector(0.0, -150.0, 0.0), Normal, 300.0f), 0.5f);
	TestEqual(TEXT("Still"), CoverRules::SlideAxisFromVelocity(FVector::ZeroVector, Normal, 300.0f), 0.0f);
	TestEqual(TEXT("Into the wall is not a slide"), CoverRules::SlideAxisFromVelocity(FVector(300.0, 0.0, 0.0), Normal, 300.0f), 0.0f);
	TestEqual(TEXT("Faster than the maximum is capped"), CoverRules::SlideAxisFromVelocity(FVector(0.0, -900.0, 0.0), Normal, 300.0f), 1.0f);
	TestEqual(TEXT("No maximum speed"), CoverRules::SlideAxisFromVelocity(FVector(0.0, -300.0, 0.0), Normal, 0.0f), 0.0f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneCoverShoulderTest, "Nevergone.Excursion.Cover.Shoulder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneCoverShoulderTest::RunTest(const FString& Parameters)
{
	// Less room is taken at once, more room is gained at the speed given.
	TestEqual(TEXT("A wall closes in: at once"), CoverRules::NextShoulderFraction(1.0f, 0.2f, 0.016f, 4.0f), 0.2f);
	TestEqual(TEXT("Room opens: gradually"), CoverRules::NextShoulderFraction(0.2f, 1.0f, 0.1f, 4.0f), 0.6f);
	TestEqual(TEXT("Never past the free share"), CoverRules::NextShoulderFraction(0.9f, 1.0f, 1.0f, 4.0f), 1.0f);
	TestEqual(TEXT("Never past a smaller free share"), CoverRules::NextShoulderFraction(0.2f, 0.3f, 1.0f, 4.0f), 0.3f);
	TestEqual(TEXT("A negative step never moves it"), CoverRules::NextShoulderFraction(0.5f, 1.0f, -1.0f, 4.0f), 0.5f);
	TestEqual(TEXT("Out of range is clamped"), CoverRules::NextShoulderFraction(0.5f, 3.0f, 10.0f, 4.0f), 1.0f);
	TestEqual(TEXT("Negative free share is clamped"), CoverRules::NextShoulderFraction(0.5f, -1.0f, 0.1f, 4.0f), 0.0f);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
