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

	// What the order asks for, from the door and the side when it is given.
	TestTrue(TEXT("Open, latch side: latch"), ResolveFollowerOrder(EDoorState::Open, true) == EFollowerAction::LatchDoor);
	TestTrue(TEXT("Open, no latch on its side: hold"), ResolveFollowerOrder(EDoorState::Open, false) == EFollowerAction::HoldDoor);
	TestTrue(TEXT("Closed, latch side: latch"), ResolveFollowerOrder(EDoorState::Closed, true) == EFollowerAction::LatchDoor);
	TestTrue(TEXT("Closed, no latch on its side: hold"), ResolveFollowerOrder(EDoorState::Closed, false) == EFollowerAction::HoldDoor);
	TestTrue(TEXT("Held, no latch on its side: stays held"), ResolveFollowerOrder(EDoorState::Held, false) == EFollowerAction::HoldDoor);
	TestTrue(TEXT("Held, latch side: only waits"), ResolveFollowerOrder(EDoorState::Held, true) == EFollowerAction::None);
	TestTrue(TEXT("Latched, latch side: unlatch"), ResolveFollowerOrder(EDoorState::Latched, true) == EFollowerAction::UnlatchDoor);
	TestTrue(TEXT("Latched, other side: only waits"), ResolveFollowerOrder(EDoorState::Latched, false) == EFollowerAction::None);
	TestTrue(TEXT("Locked: nothing, never the key"), ResolveFollowerOrder(EDoorState::Locked, true) == EFollowerAction::None);
	TestTrue(TEXT("Broken: nothing"), ResolveFollowerOrder(EDoorState::Broken, true) == EFollowerAction::None);

	// Somebody got there first.
	TestTrue(TEXT("Told to hold, found held"), IsFollowerActionDone(EDoorState::Held, EFollowerAction::HoldDoor));
	TestFalse(TEXT("Told to hold, found closed"), IsFollowerActionDone(EDoorState::Closed, EFollowerAction::HoldDoor));
	TestFalse(TEXT("Told to hold, still open"), IsFollowerActionDone(EDoorState::Open, EFollowerAction::HoldDoor));
	TestFalse(TEXT("Told to hold, found latched: not held"), IsFollowerActionDone(EDoorState::Latched, EFollowerAction::HoldDoor));
	TestTrue(TEXT("Told to latch, found latched"), IsFollowerActionDone(EDoorState::Latched, EFollowerAction::LatchDoor));
	TestFalse(TEXT("Told to latch, only closed"), IsFollowerActionDone(EDoorState::Closed, EFollowerAction::LatchDoor));
	TestTrue(TEXT("Told to unlatch, found closed"), IsFollowerActionDone(EDoorState::Closed, EFollowerAction::UnlatchDoor));
	TestTrue(TEXT("Told to unlatch, found open"), IsFollowerActionDone(EDoorState::Open, EFollowerAction::UnlatchDoor));
	TestFalse(TEXT("Told to unlatch, still latched"), IsFollowerActionDone(EDoorState::Latched, EFollowerAction::UnlatchDoor));

	// Arrival: what is left of the order.
	auto Check = [this](const TCHAR* What, EDoorState State, EFollowerAction Action, bool bLatchSide, EDoorInteraction Expected)
	{
		TestTrue(What, ResolveFollowerArrival(State, Action, bLatchSide) == Expected);
	};

	Check(TEXT("Hold an open door: close it, then hold"), EDoorState::Open, EFollowerAction::HoldDoor, false, EDoorInteraction::CloseAndHold);
	Check(TEXT("Hold a closed door"), EDoorState::Closed, EFollowerAction::HoldDoor, false, EDoorInteraction::Hold);
	Check(TEXT("Hold, already held: nothing"), EDoorState::Held, EFollowerAction::HoldDoor, false, EDoorInteraction::None);
	Check(TEXT("Hold from the latch side: only closes"), EDoorState::Open, EFollowerAction::HoldDoor, true, EDoorInteraction::Close);
	Check(TEXT("Hold a closed door from the latch side: nothing"), EDoorState::Closed, EFollowerAction::HoldDoor, true, EDoorInteraction::None);
	Check(TEXT("Hold a latched door: nothing"), EDoorState::Latched, EFollowerAction::HoldDoor, false, EDoorInteraction::None);
	Check(TEXT("Latch an open door"), EDoorState::Open, EFollowerAction::LatchDoor, true, EDoorInteraction::CloseAndLatch);
	Check(TEXT("Latch a closed door"), EDoorState::Closed, EFollowerAction::LatchDoor, true, EDoorInteraction::Latch);
	Check(TEXT("Latch, already latched: the latch stays"), EDoorState::Latched, EFollowerAction::LatchDoor, true, EDoorInteraction::None);
	Check(TEXT("Latch from the other side: closes"), EDoorState::Open, EFollowerAction::LatchDoor, false, EDoorInteraction::Close);
	Check(TEXT("Latch a closed door from the other side: nothing"), EDoorState::Closed, EFollowerAction::LatchDoor, false, EDoorInteraction::None);
	Check(TEXT("Unlatch"), EDoorState::Latched, EFollowerAction::UnlatchDoor, true, EDoorInteraction::Unlatch);
	Check(TEXT("Unlatch, already open: stays open"), EDoorState::Open, EFollowerAction::UnlatchDoor, true, EDoorInteraction::None);
	Check(TEXT("Unlatch from the other side: nothing"), EDoorState::Latched, EFollowerAction::UnlatchDoor, false, EDoorInteraction::None);
	Check(TEXT("Nothing asked: nothing"), EDoorState::Open, EFollowerAction::None, true, EDoorInteraction::None);

	TestTrue(TEXT("Open door takes orders"), CanFollowerOperate(EDoorState::Open));
	TestTrue(TEXT("Closed door takes orders"), CanFollowerOperate(EDoorState::Closed));
	TestTrue(TEXT("Latched door takes orders"), CanFollowerOperate(EDoorState::Latched));
	TestTrue(TEXT("Held door takes orders: it can be held again"), CanFollowerOperate(EDoorState::Held));
	TestFalse(TEXT("Key door is a wall"), CanFollowerOperate(EDoorState::Locked));
	TestFalse(TEXT("Broken door is gone"), CanFollowerOperate(EDoorState::Broken));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneFollowerOrderSwitchTest, "Nevergone.Excursion.FollowerOrder.Switch",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneFollowerOrderSwitchTest::RunTest(const FString& Parameters)
{
	using namespace FollowerOrderRules;

	TestTrue(TEXT("Off device: switch on"), PlanSwitch(false) == EFollowerAction::SwitchOn);
	TestTrue(TEXT("On device: switch off"), PlanSwitch(true) == EFollowerAction::SwitchOff);

	TestTrue(TEXT("Told to switch on, found on"), IsSwitchActionDone(true, EFollowerAction::SwitchOn));
	TestFalse(TEXT("Told to switch on, still off"), IsSwitchActionDone(false, EFollowerAction::SwitchOn));
	TestTrue(TEXT("Told to switch off, found off"), IsSwitchActionDone(false, EFollowerAction::SwitchOff));
	TestFalse(TEXT("Told to switch off, still on"), IsSwitchActionDone(true, EFollowerAction::SwitchOff));
	TestTrue(TEXT("Nothing asked: nothing to switch"), IsSwitchActionDone(false, EFollowerAction::None));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneFollowerOrderAfterTest, "Nevergone.Excursion.FollowerOrder.After",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneFollowerOrderAfterTest::RunTest(const FString& Parameters)
{
	using namespace FollowerOrderRules;

	// A door on the way back: the order's or another, latched or not, and the
	// side the way comes to it from.
	auto Way = [](bool bOrderDoor, bool bLatched, bool bLatchSide)
	{
		FDoorOnWay Door;
		Door.bOrderDoor = bOrderDoor;
		Door.bLatched = bLatched;
		Door.bOnLatchSide = bLatchSide;

		return Door;
	};

	// Something to do there: done, it follows again.
	for (const EFollowerAction Action : { EFollowerAction::SwitchOn, EFollowerAction::SwitchOff,
		EFollowerAction::LatchDoor, EFollowerAction::UnlatchDoor })
	{
		TestTrue(TEXT("An action order ends in following"), ShouldFollowAfterOrder(Action, {}));
		TestFalse(TEXT("Unless following would undo it"), ShouldFollowAfterOrder(Action, { Way(true, true, true) }));
	}

	// Holding a door is an order to wait, with no door on the way or with one.
	TestFalse(TEXT("Holding a door: waits there"), ShouldFollowAfterOrder(EFollowerAction::HoldDoor, {}));
	TestFalse(TEXT("Holding a door, with doors on the way: waits there"),
		ShouldFollowAfterOrder(EFollowerAction::HoldDoor, { Way(false, false, false) }));

	// A point, or a door with nothing to do to it: an order to wait there.
	TestFalse(TEXT("Nothing but being there: waits"), ShouldFollowAfterOrder(EFollowerAction::None, {}));

	// Any door latched on its side, not only the order's.
	TestTrue(TEXT("Another door latched on its side: the latch keeps it"),
		ResolveStayReason(EFollowerAction::SwitchOn, Way(false, true, true)) == EStayReason::Latch);
	TestFalse(TEXT("Locked in by an earlier order, sent to a device: waits"),
		ShouldFollowAfterOrder(EFollowerAction::SwitchOn, { Way(false, true, true) }));

	// The order's door left shut on purpose (latched, held), from either side.
	TestTrue(TEXT("Order door closed, latch side"),
		ResolveStayReason(EFollowerAction::LatchDoor, Way(true, false, true)) == EStayReason::OrderDoor);
	TestTrue(TEXT("Order door closed, other side"),
		ResolveStayReason(EFollowerAction::LatchDoor, Way(true, false, false)) == EStayReason::OrderDoor);
	TestTrue(TEXT("Order door latched from the far side"),
		ResolveStayReason(EFollowerAction::LatchDoor, Way(true, true, false)) == EStayReason::OrderDoor);
	TestTrue(TEXT("Order door held"),
		ResolveStayReason(EFollowerAction::HoldDoor, Way(true, false, false)) == EStayReason::OrderDoor);
	TestFalse(TEXT("Told to latch with the player beyond: waits"),
		ShouldFollowAfterOrder(EFollowerAction::LatchDoor, { Way(true, false, false) }));

	// Taking the latch off is no reason to stay: it follows, opens that door
	// and goes through.
	TestTrue(TEXT("Latch off, the player beyond: the order door is no reason"),
		ResolveStayReason(EFollowerAction::UnlatchDoor, Way(true, false, true)) == EStayReason::None);
	TestTrue(TEXT("Latch off, the player beyond: it follows"),
		ShouldFollowAfterOrder(EFollowerAction::UnlatchDoor, { Way(true, false, true) }));
	TestTrue(TEXT("Latch off, the player beyond, from the far side: it follows"),
		ShouldFollowAfterOrder(EFollowerAction::UnlatchDoor, { Way(true, false, false) }));

	// But any other latch on its side still keeps it, and so does the order's
	// own when it was not taken off.
	TestFalse(TEXT("Latch off, then another door latched on its side: waits"),
		ShouldFollowAfterOrder(EFollowerAction::UnlatchDoor, { Way(true, false, true), Way(false, true, true) }));
	TestFalse(TEXT("Latch not taken off: still latched on its side, waits"),
		ShouldFollowAfterOrder(EFollowerAction::UnlatchDoor, { Way(true, true, true) }));

	// The doors of a partial path (no whole way to the player) are judged the
	// same: the door the order closed is reason enough, the others are not.
	TestFalse(TEXT("Partial path through the order's latched door: waits"),
		ShouldFollowAfterOrder(EFollowerAction::LatchDoor, { Way(false, false, false), Way(true, false, false) }));
	TestTrue(TEXT("Partial path through doors it can open: it goes as far as it can"),
		ShouldFollowAfterOrder(EFollowerAction::SwitchOn, { Way(false, false, false), Way(false, true, false) }));

	// Other doors it can open, or can only wait at: it goes.
	TestTrue(TEXT("Another door just closed: it opens it on the way"),
		ShouldFollowAfterOrder(EFollowerAction::SwitchOn, { Way(false, false, true) }));
	TestTrue(TEXT("Another door latched from the far side: it goes and waits at it"),
		ShouldFollowAfterOrder(EFollowerAction::SwitchOn, { Way(false, true, false) }));

	// One door with a reason is enough, wherever it is on the way.
	TestFalse(TEXT("A harmless door, then a latched one"),
		ShouldFollowAfterOrder(EFollowerAction::SwitchOff, { Way(false, false, false), Way(false, true, true) }));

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
