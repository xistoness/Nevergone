// Copyright Xyzto Works

#include "Misc/AutomationTest.h"
#include "Characters/ExcursionSurvivorNPC.h"
#include "Types/DoorTypes.h"
#include "Types/FollowerOrderTypes.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneFollowerOrderTargetTest, "Nevergone.Excursion.FollowerOrder.Target",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneFollowerOrderTargetTest::RunTest(const FString& Parameters)
{
	using namespace FollowerOrderRules;

	FAimHits Hits;

	TestTrue(TEXT("Nothing in front: no target"), PickTarget(Hits) == EFollowerCommandTarget::None);

	Hits.bPointReachable = true;

	TestTrue(TEXT("A reachable floor: the point"), PickTarget(Hits) == EFollowerCommandTarget::Point);

	Hits.bOperable = true;

	TestTrue(TEXT("Something out of reach: no target, not the floor beside it"),
		PickTarget(Hits) == EFollowerCommandTarget::None);

	Hits.bOperableReachable = true;

	TestTrue(TEXT("Something it can use: that"), PickTarget(Hits) == EFollowerCommandTarget::Operable);

	Hits.bFollower = true;

	TestTrue(TEXT("The follower wins over what is behind it"), PickTarget(Hits) == EFollowerCommandTarget::Follower);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneFollowerOrderShortestPathTest, "Nevergone.Excursion.FollowerOrder.ShortestPath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneFollowerOrderShortestPathTest::RunTest(const FString& Parameters)
{
	using namespace FollowerOrderRules;

	const TOptional<float> None;

	TestEqual(TEXT("No ways at all"), PickShortestPath({}), static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("No way exists"), PickShortestPath({ None, None }), static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("The only way that exists"), PickShortestPath({ None, TOptional<float>(900.0f) }), 1);
	TestEqual(TEXT("The shortest"), PickShortestPath({ TOptional<float>(500.0f), TOptional<float>(340.0f) }), 1);
	TestEqual(TEXT("Already there: length zero is a way"), PickShortestPath({ TOptional<float>(0.0f), TOptional<float>(160.0f) }), 0);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneFollowerOrderDoorTest, "Nevergone.Excursion.FollowerOrder.Door",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneFollowerOrderDoorTest::RunTest(const FString& Parameters)
{
	using namespace DoorRules;

	TestTrue(TEXT("Open, latch side: close and latch"), ResolveFollowerOrder(EDoorState::Open, true) == EDoorInteraction::CloseAndLatch);
	TestTrue(TEXT("Open, other side: close"), ResolveFollowerOrder(EDoorState::Open, false) == EDoorInteraction::Close);
	TestTrue(TEXT("Closed, latch side: latch"), ResolveFollowerOrder(EDoorState::Closed, true) == EDoorInteraction::Latch);
	TestTrue(TEXT("Closed, other side: only waits"), ResolveFollowerOrder(EDoorState::Closed, false) == EDoorInteraction::None);
	TestTrue(TEXT("Latched, latch side: unlatch, leaving it closed"), ResolveFollowerOrder(EDoorState::Latched, true) == EDoorInteraction::Unlatch);
	TestTrue(TEXT("Latched, other side: only waits"), ResolveFollowerOrder(EDoorState::Latched, false) == EDoorInteraction::None);
	TestTrue(TEXT("Locked: nothing, never the key"), ResolveFollowerOrder(EDoorState::Locked, true) == EDoorInteraction::None);
	TestTrue(TEXT("Broken: nothing"), ResolveFollowerOrder(EDoorState::Broken, true) == EDoorInteraction::None);

	TestTrue(TEXT("Open door takes orders"), CanFollowerOperate(EDoorState::Open));
	TestTrue(TEXT("Closed door takes orders"), CanFollowerOperate(EDoorState::Closed));
	TestTrue(TEXT("Latched door takes orders"), CanFollowerOperate(EDoorState::Latched));
	TestFalse(TEXT("Key door is a wall"), CanFollowerOperate(EDoorState::Locked));
	TestFalse(TEXT("Broken door is gone"), CanFollowerOperate(EDoorState::Broken));

	return true;
}

// A recruited state left out of IsRecruited is invisible to the enemies. Goes
// through the enum, so a state added later fails here until it is decided.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneFollowerOrderRecruitedTest, "Nevergone.Excursion.FollowerOrder.Recruited",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneFollowerOrderRecruitedTest::RunTest(const FString& Parameters)
{
	const UEnum* Enum = StaticEnum<EExcursionSurvivorState>();

	// NumEnums counts the generated _MAX entry.
	for (int32 Index = 0; Index < Enum->NumEnums() - 1; ++Index)
	{
		const EExcursionSurvivorState State = static_cast<EExcursionSurvivorState>(Enum->GetValueByIndex(Index));

		const bool bExpected = State != EExcursionSurvivorState::Unrecruited && State != EExcursionSurvivorState::Dead;

		TestEqual(FString::Printf(TEXT("%s counts as a survivor body"), *Enum->GetNameStringByIndex(Index)),
			AExcursionSurvivorNPC::IsRecruitedState(State), bExpected);
	}

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
