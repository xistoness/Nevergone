// Copyright Xyzto Works

#include "Misc/AutomationTest.h"
#include "Characters/PlayerControllers/ExplorationEnemyController.h"
#include "Types/ItemWearRules.h"
#include "Types/StrikeRules.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	FStrikeSituation Ready()
	{
		FStrikeSituation Situation;
		Situation.bHasItem = true;
		Situation.Stamina = 25.0f;
		Situation.StaminaCost = 25.0f;
		return Situation;
	}

	FStrikeCandidate Enemy(float Distance, float FrontDot = 1.0f, bool bLineFree = true, bool bCanBeStruck = true)
	{
		FStrikeCandidate Candidate;
		Candidate.Distance = Distance;
		Candidate.FrontDot = FrontDot;
		Candidate.bLineFree = bLineFree;
		Candidate.bCanBeStruck = bCanBeStruck;
		return Candidate;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStrikeRefusalTest, "Nevergone.Strike.Refusal",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FStrikeRefusalTest::RunTest(const FString&)
{
	const auto Refusal = [](TFunctionRef<void(FStrikeSituation&)> Change)
	{
		FStrikeSituation Situation = Ready();
		Change(Situation);
		return StrikeRules::GetRefusal(Situation);
	};

	TestTrue(TEXT("Item and just enough stamina"), Refusal([](FStrikeSituation&) {}) == EStrikeRefusal::None);
	TestTrue(TEXT("Too little stamina"), Refusal([](FStrikeSituation& S) { S.Stamina = 24.9f; }) == EStrikeRefusal::NoStamina);
	TestTrue(TEXT("No item"), Refusal([](FStrikeSituation& S) { S.bHasItem = false; }) == EStrikeRefusal::NoItem);
	TestTrue(TEXT("In cover"), Refusal([](FStrikeSituation& S) { S.bInCover = true; }) == EStrikeRefusal::InCover);
	TestTrue(TEXT("Aiming"), Refusal([](FStrikeSituation& S) { S.bAiming = true; }) == EStrikeRefusal::Aiming);
	TestTrue(TEXT("Ring open"), Refusal([](FStrikeSituation& S) { S.bRingOpen = true; }) == EStrikeRefusal::RingOpen);
	TestTrue(TEXT("In the air"), Refusal([](FStrikeSituation& S) { S.bInAir = true; }) == EStrikeRefusal::InAir);
	TestTrue(TEXT("In a capture"), Refusal([](FStrikeSituation& S) { S.bInCapture = true; }) == EStrikeRefusal::InCapture);
	TestTrue(TEXT("Screen open"), Refusal([](FStrikeSituation& S) { S.bInputSuspended = true; }) == EStrikeRefusal::InputSuspended);
	TestTrue(TEXT("Still swinging"), Refusal([](FStrikeSituation& S) { S.bRecovering = true; }) == EStrikeRefusal::Recovering);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStrikeTargetTest, "Nevergone.Strike.Target",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FStrikeTargetTest::RunTest(const FString&)
{
	const auto Pick = [](TArray<FStrikeCandidate> Candidates) { return StrikeRules::PickTarget(Candidates, 150.0f, 0.4f); };

	TestEqual(TEXT("Nobody"), Pick({}), INDEX_NONE);
	TestEqual(TEXT("The nearest"), Pick({ Enemy(140.0f), Enemy(90.0f), Enemy(120.0f) }), 1);
	TestEqual(TEXT("Out of reach"), Pick({ Enemy(151.0f) }), INDEX_NONE);
	TestEqual(TEXT("Behind"), Pick({ Enemy(80.0f, -1.0f), Enemy(140.0f) }), 1);
	TestEqual(TEXT("Behind a wall"), Pick({ Enemy(80.0f, 1.0f, false), Enemy(140.0f) }), 1);
	TestEqual(TEXT("Already down"), Pick({ Enemy(80.0f, 1.0f, true, false), Enemy(140.0f) }), 1);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FItemWearTest, "Nevergone.Strike.Wear",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FItemWearTest::RunTest(const FString&)
{
	int32 Left = 0;

	TArray<int32> Stack;
	TestFalse(TEXT("First strike holds"), ItemWearRules::Strike(Stack, 3, Left));
	TestEqual(TEXT("Two left"), Left, 2);
	TestFalse(TEXT("Second strike holds"), ItemWearRules::Strike(Stack, 3, Left));
	TestTrue(TEXT("Third strike breaks it"), ItemWearRules::Strike(Stack, 3, Left));
	TestTrue(TEXT("The next unit of the stack is new"), Stack.IsEmpty());

	Stack = { 2, 1 };
	TestTrue(TEXT("The most worn unit is the one used"), ItemWearRules::Strike(Stack, 3, Left));
	TestTrue(TEXT("The other keeps its wear"), Stack == TArray<int32>({ 1 }));

	// Into a container and back.
	TArray<int32> Inventory = { 2 };
	TArray<int32> Container = { 1 };
	ItemWearRules::Give(Container, ItemWearRules::Take(Inventory, 1));
	TestTrue(TEXT("Wear left with the item"), Inventory.IsEmpty());
	TestTrue(TEXT("Highest first"), Container == TArray<int32>({ 2, 1 }));
	ItemWearRules::Give(Inventory, ItemWearRules::Take(Container, 5));
	TestTrue(TEXT("All of it came back"), Inventory == TArray<int32>({ 2, 1 }) && Container.IsEmpty());

	ItemWearRules::Give(Inventory, { 0, 0 });
	TestEqual(TEXT("New units are not listed"), Inventory.Num(), 2);

	for (const EExplorationEnemyState State : { EExplorationEnemyState::Catch, EExplorationEnemyState::KnockedDown, EExplorationEnemyState::Dead })
	{
		TestFalse(TEXT("A capture, a body on the ground and a dead one are not interrupted"), AExplorationEnemyController::CanStateBeStaggered(State));
	}

	for (const EExplorationEnemyState State : { EExplorationEnemyState::Patrol, EExplorationEnemyState::Chase, EExplorationEnemyState::Baited, EExplorationEnemyState::Staggered })
	{
		TestTrue(TEXT("Anybody else is"), AExplorationEnemyController::CanStateBeStaggered(State));
	}

	TestTrue(TEXT("Closer to breaking"), ItemWearRules::GetWornFraction({ 2 }, 3) > ItemWearRules::GetWornFraction({ 2 }, 5));

	return true;
}

#endif
