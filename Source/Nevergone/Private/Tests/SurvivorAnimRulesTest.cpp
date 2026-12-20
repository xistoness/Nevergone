// Copyright Xyzto Works

#include "Misc/AutomationTest.h"
#include "Types/SurvivorAnimRules.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneSurvivorDirectionTest, "Nevergone.Excursion.SurvivorAnim.Direction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneSurvivorDirectionTest::RunTest(const FString& Parameters)
{
	// Facing X+ (yaw 0): Y+ is the body's right.
	TestEqual(TEXT("Forward"), SurvivorAnimRules::MovementDirection(FVector(300.0, 0.0, 0.0), 0.0f), 0.0f);
	TestEqual(TEXT("Right"), SurvivorAnimRules::MovementDirection(FVector(0.0, 300.0, 0.0), 0.0f), 90.0f);
	TestEqual(TEXT("Left"), SurvivorAnimRules::MovementDirection(FVector(0.0, -300.0, 0.0), 0.0f), -90.0f);
	TestEqual(TEXT("Back"), FMath::Abs(SurvivorAnimRules::MovementDirection(FVector(-300.0, 0.0, 0.0), 0.0f)), 180.0f);

	// The body's own yaw is the reference: facing Y+ (yaw 90), moving Y+ is forward.
	TestEqual(TEXT("Forward when turned"), SurvivorAnimRules::MovementDirection(FVector(0.0, 300.0, 0.0), 90.0f), 0.0f);
	TestEqual(TEXT("Right when turned"), SurvivorAnimRules::MovementDirection(FVector(-300.0, 0.0, 0.0), 90.0f), 90.0f);

	// The result wraps into -180..180.
	TestEqual(TEXT("Wraps"), SurvivorAnimRules::MovementDirection(FVector(300.0, 0.0, 0.0), 270.0f), 90.0f);

	// At rest, drifting, or falling straight down has no direction.
	TestEqual(TEXT("At rest"), SurvivorAnimRules::MovementDirection(FVector::ZeroVector, 45.0f), 0.0f);
	TestEqual(TEXT("Drift below the minimum"), SurvivorAnimRules::MovementDirection(FVector(0.5, 0.0, 0.0), 45.0f, 1.0f), 0.0f);
	TestEqual(TEXT("Falling"), SurvivorAnimRules::MovementDirection(FVector(0.0, 0.0, -900.0), 45.0f), 0.0f);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
