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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneCoverCameraShiftTest, "Nevergone.Excursion.Cover.CameraShift",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneCoverCameraShiftTest::RunTest(const FString& Parameters)
{
	// The wall is to the north (X+): the survivor's right is -Y, and the camera
	// looking at the wall has +Y to its right.
	const FVector Normal(-1.0, 0.0, 0.0);

	const auto RightAt = [](double Yaw) { return FRotationMatrix(FRotator(0.0, Yaw, 0.0)).GetUnitAxis(EAxis::Y); };

	TestTrue(TEXT("Looking at the wall: all of it"),
		CoverRules::CameraShift(Normal, RightAt(0.0), 50.0f, 30.0f).Equals(FVector(0.0, -50.0, 30.0), 0.01));
	TestTrue(TEXT("The other side"),
		CoverRules::CameraShift(Normal, RightAt(0.0), -50.0f, 30.0f).Equals(FVector(0.0, 50.0, 30.0), 0.01));
	TestTrue(TEXT("Looking away from the wall: the same side of the cover"),
		CoverRules::CameraShift(Normal, RightAt(180.0), 50.0f, 30.0f).Equals(FVector(0.0, -50.0, 30.0), 0.01));
	TestTrue(TEXT("Looking along the wall: only up"),
		CoverRules::CameraShift(Normal, RightAt(90.0), 50.0f, 30.0f).Equals(FVector(0.0, 0.0, 30.0), 0.01));

	// Never into the wall nor off it, whatever the camera looks at.
	for (double Yaw = 0.0; Yaw < 360.0; Yaw += 15.0)
	{
		TestEqual(FString::Printf(TEXT("Parallel to the wall at yaw %.0f"), Yaw),
			FVector::DotProduct(CoverRules::CameraShift(Normal, RightAt(Yaw), 50.0f, 30.0f), Normal), 0.0, 0.01);
	}

	// The clearance shrinks to what fits.
	TestEqual(TEXT("By how deep it went"), CoverRules::FitClearance(40.0f, 16.0f, 7.0f, 12.0f), 24.0f);
	TestEqual(TEXT("No depth to go by: a step"), CoverRules::FitClearance(40.0f, 0.0f, 7.0f, 12.0f), 33.0f);
	TestEqual(TEXT("Never below the least"), CoverRules::FitClearance(40.0f, 60.0f, 7.0f, 12.0f), 12.0f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneCoverLookTest, "Nevergone.Excursion.Cover.Look",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneCoverLookTest::RunTest(const FString& Parameters)
{
	// The view turns to the cover: a share of the way, capped, the short way.
	TestEqual(TEXT("A share of what is left"),
		CoverRules::LookStep(FRotator::ZeroRotator, FRotator(0.0, 20.0, 0.0), 0.1f, 5.0f, 360.0f).Yaw, 10.0, 0.01);
	TestEqual(TEXT("Never faster than the maximum"),
		CoverRules::LookStep(FRotator::ZeroRotator, FRotator(0.0, 170.0, 0.0), 0.1f, 5.0f, 360.0f).Yaw, 36.0, 0.01);
	TestEqual(TEXT("The short way around"),
		CoverRules::LookStep(FRotator(0.0, 170.0, 0.0), FRotator(0.0, -170.0, 0.0), 0.1f, 5.0f, 360.0f).Yaw, 10.0, 0.01);
	TestEqual(TEXT("Never past it"),
		CoverRules::LookStep(FRotator::ZeroRotator, FRotator(-10.0, 0.0, 0.0), 1.0f, 5.0f, 360.0f).Pitch, -10.0, 0.01);
	TestTrue(TEXT("There already"),
		CoverRules::LookStep(FRotator(-10.0, 90.0, 0.0), FRotator(-10.0, 90.0, 0.0), 0.1f, 5.0f, 360.0f).IsNearlyZero());

	// A held stick is the same one until it points elsewhere.
	TestTrue(TEXT("Weaker, same way"), CoverRules::IsSameStick(FVector2D(0.0, -1.0), FVector2D(0.0, -0.5), 30.0f));
	TestTrue(TEXT("Wobbling"), CoverRules::IsSameStick(FVector2D(0.0, -1.0), FVector2D(0.3, -1.0), 30.0f));
	TestFalse(TEXT("A second key"), CoverRules::IsSameStick(FVector2D(0.0, -1.0), FVector2D(1.0, -1.0), 30.0f));
	TestFalse(TEXT("Let go"), CoverRules::IsSameStick(FVector2D(0.0, -1.0), FVector2D::ZeroVector, 30.0f));

	// The slide slows down near an edge and stops with the body inside.
	TestEqual(TEXT("Far from the edge"), CoverRules::SlideShare(200.0f, 40.0f, 0.15f), 1.0f);
	TestEqual(TEXT("No edge"), CoverRules::SlideShare(CoverRules::NoEdge, 40.0f, 0.15f), 1.0f);
	TestEqual(TEXT("Close to it"), CoverRules::SlideShare(20.0f, 40.0f, 0.15f), 0.5f);
	TestEqual(TEXT("Never crawling"), CoverRules::SlideShare(1.0f, 40.0f, 0.15f), 0.15f);
	TestEqual(TEXT("No room left"), CoverRules::SlideShare(0.0f, 40.0f, 0.15f), 0.0f);

	// The top of the furniture: neither a thing on it nor a dent in it.
	TestEqual(TEXT("A thing on it"), CoverRules::Median({ 115.0f, 75.0f, 75.0f, 75.0f, 75.0f }).Get(0.0f), 75.0f);
	TestEqual(TEXT("A dent"), CoverRules::Median({ 87.0f, 77.0f, 87.0f }).Get(0.0f), 87.0f);
	TestEqual(TEXT("The lower of two"), CoverRules::Median({ 90.0f, 70.0f }).Get(0.0f), 70.0f);
	TestFalse(TEXT("Nothing measured"), CoverRules::Median({}).IsSet());

	// Low cover hides the camera with the survivor.
	TestEqual(TEXT("Down to under the top"), CoverRules::HiddenCameraUp(30.0f, 100.0f, 110.0f, 30.0f, 35.0f), -20.0f);
	TestEqual(TEXT("Never above what was wanted"), CoverRules::HiddenCameraUp(30.0f, 100.0f, 200.0f, 30.0f, 35.0f), 30.0f);
	TestEqual(TEXT("Never into the floor"), CoverRules::HiddenCameraUp(30.0f, 100.0f, 55.0f, 30.0f, 35.0f), -65.0f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneCoverPeekPlaceTest, "Nevergone.Excursion.Cover.PeekPlace",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneCoverPeekPlaceTest::RunTest(const FString& Parameters)
{
	using namespace CoverRules;

	const TOptional<float> NoSlit;

	// High cover: only at an edge, out of its side.
	TestTrue(TEXT("Middle of a wall: nothing"), ResolvePeek(ECoverHeight::High, NoEdge, NoEdge, 35.0f, NoSlit).Type == ECoverPeekType::None);
	TestTrue(TEXT("An edge too far: nothing"), ResolvePeek(ECoverHeight::High, 60.0f, NoEdge, 35.0f, NoSlit).Type == ECoverPeekType::None);

	const FCoverPeekSpot Right = ResolvePeek(ECoverHeight::High, 10.0f, NoEdge, 35.0f, NoSlit);
	TestTrue(TEXT("Right edge"), Right.Type == ECoverPeekType::Edge);
	TestEqual(TEXT("Out to the right"), Right.Side, 1.0f);

	const FCoverPeekSpot Left = ResolvePeek(ECoverHeight::High, 30.0f, -5.0f, 35.0f, NoSlit);
	TestTrue(TEXT("Past the left edge still peeks"), Left.Type == ECoverPeekType::Edge);
	TestEqual(TEXT("The nearer edge wins"), Left.Side, -1.0f);

	// A piece as narrow as the body: the way it was sent.
	TestEqual(TEXT("Narrow, sent left"), ResolvePeek(ECoverHeight::High, 20.0f, 22.0f, 35.0f, NoSlit, -1.0f).Side, -1.0f);
	TestEqual(TEXT("Narrow, sent right"), ResolvePeek(ECoverHeight::High, 22.0f, 20.0f, 35.0f, NoSlit, 1.0f).Side, 1.0f);
	TestEqual(TEXT("One edge in reach: that one"), ResolvePeek(ECoverHeight::High, 20.0f, 50.0f, 35.0f, NoSlit, -1.0f).Side, 1.0f);

	// Low cover: over the top, anywhere.
	TestTrue(TEXT("Low, middle"), ResolvePeek(ECoverHeight::Low, NoEdge, NoEdge, 35.0f, NoSlit).Type == ECoverPeekType::Over);
	TestTrue(TEXT("Low, at an edge"), ResolvePeek(ECoverHeight::Low, 5.0f, NoEdge, 35.0f, NoSlit).Type == ECoverPeekType::Over);
	TestEqual(TEXT("Over the top has no side"), ResolvePeek(ECoverHeight::Low, 5.0f, NoEdge, 35.0f, NoSlit).Side, 0.0f);

	// A slit.
	const FCoverPeekSpot Slit = ResolvePeek(ECoverHeight::High, NoEdge, NoEdge, 35.0f, TOptional<float>(-50.0f));
	TestTrue(TEXT("Slit in a wall"), Slit.Type == ECoverPeekType::Slit);
	TestEqual(TEXT("Towards the slit"), Slit.Side, -1.0f);
	TestTrue(TEXT("Low cover prefers the slit"), ResolvePeek(ECoverHeight::Low, NoEdge, NoEdge, 35.0f, TOptional<float>(10.0f)).Type == ECoverPeekType::Slit);
	TestTrue(TEXT("At the edge, a farther slit loses"), ResolvePeek(ECoverHeight::High, 10.0f, NoEdge, 35.0f, TOptional<float>(-70.0f)).Type == ECoverPeekType::Edge);
	TestTrue(TEXT("At the edge, a nearer slit wins"), ResolvePeek(ECoverHeight::High, 30.0f, NoEdge, 35.0f, TOptional<float>(5.0f)).Type == ECoverPeekType::Slit);

	TestTrue(TEXT("Out of cover: nothing"), ResolvePeek(ECoverHeight::None, 0.0f, 0.0f, 35.0f, TOptional<float>(0.0f)).Type == ECoverPeekType::None);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneCoverPeekPhaseTest, "Nevergone.Excursion.Cover.PeekPhase",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneCoverPeekPhaseTest::RunTest(const FString& Parameters)
{
	using namespace CoverRules;

	const TOptional<float> Held;

	TestTrue(TEXT("Just pressed"), PeekPhase(0.1f, Held, 0.2f, 0.4f) == ECoverPeekPhase::Pressed);
	TestTrue(TEXT("Kept past the tap"), PeekPhase(0.2f, Held, 0.2f, 0.4f) == ECoverPeekPhase::Held);
	TestTrue(TEXT("Lasts while held"), PeekPhase(9.0f, Held, 0.2f, 0.4f) == ECoverPeekPhase::Held);

	// A tap runs its whole duration.
	TestTrue(TEXT("Tapped"), PeekPhase(0.1f, TOptional<float>(0.1f), 0.2f, 0.4f) == ECoverPeekPhase::Quick);
	TestTrue(TEXT("Still quick after the tap time"), PeekPhase(0.3f, TOptional<float>(0.1f), 0.2f, 0.4f) == ECoverPeekPhase::Quick);
	TestTrue(TEXT("The quick peek ends"), PeekPhase(0.4f, TOptional<float>(0.1f), 0.2f, 0.4f) == ECoverPeekPhase::Done);

	// A held one ends with the release, even inside the quick duration.
	TestTrue(TEXT("Held and released"), PeekPhase(0.25f, TOptional<float>(0.25f), 0.2f, 0.4f) == ECoverPeekPhase::Done);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneCoverPeekExposureTest, "Nevergone.Excursion.Cover.PeekExposure",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneCoverPeekExposureTest::RunTest(const FString& Parameters)
{
	using namespace CoverRules;

	TestEqual(TEXT("Quick: the least"), PeekExposure(ECoverPeekType::Edge, 0.0f, 0.5f, 3.0f), 0.5f);
	TestEqual(TEXT("Held: halfway"), PeekExposure(ECoverPeekType::Over, 1.5f, 0.5f, 3.0f), 0.75f);
	TestEqual(TEXT("Held long: whole"), PeekExposure(ECoverPeekType::Edge, 30.0f, 0.5f, 3.0f), 1.0f);
	TestEqual(TEXT("No growth time: whole once held"), PeekExposure(ECoverPeekType::Edge, 0.1f, 0.5f, 0.0f), 1.0f);
	TestEqual(TEXT("A slit slows nobody"), PeekExposure(ECoverPeekType::Slit, 0.0f, 0.5f, 3.0f), 1.0f);
	TestEqual(TEXT("No peek slows nobody"), PeekExposure(ECoverPeekType::None, 0.0f, 0.5f, 3.0f), 1.0f);

	// The wall is to +X, the survivor at -X of it.
	const FVector Surface(100.0, 0.0, 0.0);
	const FVector Normal(-1.0, 0.0, 0.0);

	TestTrue(TEXT("Behind the wall: across"), IsAcrossCover(FVector(400.0, 300.0, 90.0), Surface, Normal));
	TestFalse(TEXT("Same side: not across"), IsAcrossCover(FVector(-200.0, 300.0, 90.0), Surface, Normal));

	// The point where a hidden body is seen stays inside the cover.
	TestEqual(TEXT("Middle of the wall: no shift"), HiddenShift(NoEdge, NoEdge, 30.0f), 0.0f);
	TestEqual(TEXT("At the right edge: to the left"), HiddenShift(0.0f, NoEdge, 30.0f), -30.0f);
	TestEqual(TEXT("Past the left edge: to the right"), HiddenShift(NoEdge, -10.0f, 30.0f), 40.0f);
	TestEqual(TEXT("Narrow piece: its middle"), HiddenShift(0.0f, 40.0f, 30.0f), -20.0f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneCoverCameraSideTest, "Nevergone.Excursion.Cover.CameraSide",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneCoverCameraSideTest::RunTest(const FString& Parameters)
{
	using namespace CoverRules;

	TestEqual(TEXT("Long wall: centred"), CameraSide(NoEdge, NoEdge, 150.0f, 0.0f, 20.0f), 0.0f);
	TestEqual(TEXT("Edges too far: centred"), CameraSide(160.0f, 200.0f, 150.0f, 0.0f, 20.0f), 0.0f);
	TestEqual(TEXT("Right edge near: left shoulder"), CameraSide(100.0f, NoEdge, 150.0f, 0.0f, 20.0f), -1.0f);
	TestEqual(TEXT("Left edge near: right shoulder"), CameraSide(NoEdge, 100.0f, 150.0f, 0.0f, 20.0f), 1.0f);
	TestEqual(TEXT("The nearer edge decides"), CameraSide(60.0f, 90.0f, 150.0f, 0.0f, 20.0f), -1.0f);

	// The side taken is kept through small changes.
	TestEqual(TEXT("Just past the distance: kept"), CameraSide(160.0f, NoEdge, 150.0f, -1.0f, 20.0f), -1.0f);
	TestEqual(TEXT("Well past the distance: centred"), CameraSide(171.0f, NoEdge, 150.0f, -1.0f, 20.0f), 0.0f);
	TestEqual(TEXT("The other edge a little nearer: kept"), CameraSide(80.0f, 70.0f, 150.0f, -1.0f, 20.0f), -1.0f);
	TestEqual(TEXT("The other edge much nearer: swaps"), CameraSide(100.0f, 50.0f, 150.0f, -1.0f, 20.0f), 1.0f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneCoverSlitTest, "Nevergone.Excursion.Cover.Slit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneCoverSlitTest::RunTest(const FString& Parameters)
{
	using namespace CoverRules;

	const FVector Tangent(0.0, 1.0, 0.0);

	float Offset = 0.0f;

	TestEqual(TEXT("None"), PickSlit(FVector::ZeroVector, Tangent, {}, {}, 80.0f, 120.0f, Offset), static_cast<int32>(INDEX_NONE));

	// Along the cover, at 50 cm across: the nearest within reach.
	const TArray<FVector> Points = { FVector(50.0, 70.0, 100.0), FVector(50.0, -40.0, 0.0), FVector(50.0, 300.0, 0.0) };
	const TArray<float> HalfWidths = { 5.0f, 5.0f, 5.0f };

	TestEqual(TEXT("The nearest"), PickSlit(FVector::ZeroVector, Tangent, Points, HalfWidths, 80.0f, 120.0f, Offset), 1);
	TestEqual(TEXT("To the left"), Offset, -40.0f);
	TestEqual(TEXT("Out of reach"), PickSlit(FVector(0.0, 180.0, 0.0), Tangent, Points, HalfWidths, 80.0f, 120.0f, Offset), static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("The width counts"), PickSlit(FVector(0.0, 154.0, 0.0), Tangent, Points, HalfWidths, 80.0f, 120.0f, Offset), 0);
	TestEqual(TEXT("On another face of the actor"), PickSlit(FVector(-200.0, 0.0, 0.0), Tangent, Points, HalfWidths, 80.0f, 120.0f, Offset), static_cast<int32>(INDEX_NONE));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneCoverPressedTest, "Nevergone.Excursion.Cover.Pressed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneCoverPressedTest::RunTest(const FString& Parameters)
{
	// A wall stops the body: what counts is the speed left into it.
	TestTrue(TEXT("Stopped by a wall"), CoverRules::IsPressedAgainst(0.0f, 30.0f));
	TestFalse(TEXT("Walking up to a wall"), CoverRules::IsPressedAgainst(300.0f, 30.0f));

	TestTrue(TEXT("At the limit"), CoverRules::IsPressedAgainst(30.0f, 30.0f));
	TestTrue(TEXT("Backing off it"), CoverRules::IsPressedAgainst(-50.0f, 30.0f));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneCoverArrivalTest, "Nevergone.Excursion.Cover.Arrival",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneCoverArrivalTest::RunTest(const FString& Parameters)
{
	using namespace CoverRules;

	TestTrue(TEXT("Walking into a wall: silent"), ResolveEntry(300.0f, 400.0f, false) == ECoverEntry::Silent);
	TestTrue(TEXT("Running into a wall: noisy"), ResolveEntry(550.0f, 400.0f, false) == ECoverEntry::Noisy);
	TestTrue(TEXT("At the limit: noisy"), ResolveEntry(400.0f, 400.0f, false) == ECoverEntry::Noisy);

	TestTrue(TEXT("Walking into a knockable cover: enters it"), ResolveEntry(300.0f, 400.0f, true) == ECoverEntry::Silent);
	TestTrue(TEXT("Running into a knockable cover: it falls"), ResolveEntry(550.0f, 400.0f, true) == ECoverEntry::Knocks);
	TestTrue(TEXT("At the limit: it falls, like its own bump"), ResolveEntry(400.0f, 400.0f, true) == ECoverEntry::Knocks);

	// Ran up to the wall, which stopped the body; the push came after.
	FCoverArrivalLog Log;

	TestEqual(TEXT("Never moved"), Log.GetPeak(0.0, 0.25), 0.0f);

	Log.Add(300.0f, 1.0);
	Log.Add(550.0f, 1.1);
	Log.Add(0.0f, 1.2);
	Log.Add(0.0f, 1.3);

	TestEqual(TEXT("Stopped a moment ago: the arrival counts"), Log.GetPeak(1.3, 0.25), 550.0f);
	TestEqual(TEXT("Stopped for longer: it does not"), Log.GetPeak(1.4, 0.25), 0.0f);

	Log.Add(120.0f, 3.0);

	TestEqual(TEXT("Old speeds are forgotten"), Log.GetPeak(3.0, 10.0), 120.0f);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
