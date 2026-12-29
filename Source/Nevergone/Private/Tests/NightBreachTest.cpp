// Copyright Xyzto Works

#include "Tests/NightTestStage.h"

#include "Night/NightConfig.h"

#if WITH_DEV_AUTOMATION_TESTS

constexpr EAutomationTestFlags NightBreachFlags = EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

namespace
{
	constexpr float Everything = 100000.0f;

	// Nobody shoots and nobody has a second chance: only who goes where matters.
	void Quiet(const FNightStage& Stage)
	{
		Stage.Mode().SetAlliesActive(false);

		for (UNightSurvivorComponent* Person : Stage.Mode().GetSurvivors())
		{
			Person->SetSafeguard(false);
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightBreachTargetsTest, "Nevergone.Night.Breach.ChangesTheTargets", NightBreachFlags)

bool FNightBreachTargetsTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	TSharedRef<TWeakObjectPtr<ANightZombie>> Outside = MakeShared<TWeakObjectPtr<ANightZombie>>();
	TSharedRef<TWeakObjectPtr<ANightZombie>> Inside = MakeShared<TWeakObjectPtr<ANightZombie>>();
	TSharedRef<TWeakObjectPtr<ANightZombie>> Brute = MakeShared<TWeakObjectPtr<ANightZombie>>();

	Stage->Do([Stage, Outside, Brute]()
	{
		Quiet(*Stage);

		Stage->Zombie = Stage->Mode().SpawnZombie(ENightZombieType::Common, Stage->Before(Stage->Post(1), 4.0f));
		*Outside = Stage->Mode().SpawnZombie(ENightZombieType::Common, Stage->Before(Stage->Post(0), 26.0f));
		*Brute = Stage->Mode().SpawnZombie(ENightZombieType::Brute, Stage->Before(Stage->Post(1), 6.0f, 2.0f));
	});

	Stage->Until(TEXT("one hits the boards of the dock"), 8.0, [Stage]() { return Stage->Zombie->GetState() == ENightZombieState::Attacking; });

	Stage->Do([this, Stage, Outside]()
	{
		TestTrue(TEXT("Nobody is in reach: the one outside goes for the perimeter"), !(*Outside)->GetTargetPerson() && (*Outside)->GetTargetBarrier()
			&& (*Outside)->GetTargetBarrier()->Kind == ENightBarrierKind::Perimeter);

		// The annex, on the other side of the house, and a stretch of the south.
		Stage->Post(4).Barrier->TakeHit(Everything, nullptr);
		(*Outside)->GetTargetBarrier()->TakeHit(Everything, nullptr);
	});

	Stage->Until(TEXT("both go for somebody"), 2.0, [Stage, Outside]() { return Stage->Zombie->GetTargetPerson() && (*Outside)->GetTargetPerson(); });

	Stage->Do([this, Stage, Brute]()
	{
		const UNightSurvivorComponent* Prey = Stage->Zombie->GetTargetPerson();

		TestFalse(TEXT("The boards it was at still stand, and it left them"), Stage->Zombie->GetTargetBarrier() != nullptr);
		TestTrue(TEXT("After somebody whose own post stands"), Prey->Post && Prey->Post->IsStanding());
		TestTrue(TEXT("The Brute stays with the boards"), !(*Brute)->GetTargetPerson() && (*Brute)->GetTargetBarrier() && (*Brute)->GetTargetBarrier()->IsStanding());
	});

	// One in, and then the breach is closed.
	Stage->Do([Stage, Inside]() { *Inside = Stage->Mode().SpawnZombie(ENightZombieType::Common, Stage->Post(4).GetStandPoint()); });
	Stage->Until(TEXT("the one inside is after somebody"), 2.0, [Inside]() { return (*Inside)->GetTargetPerson() != nullptr; });
	Stage->Do([this, Stage]() { TestTrue(TEXT("Raised"), Stage->Post(4).Barrier->Repair()); });

	Stage->Until(TEXT("those outside go back to the barriers"), 1.0, [Stage, Outside]()
	{
		return !Stage->Zombie->GetTargetPerson() && Stage->Zombie->GetTargetBarrier() && !(*Outside)->GetTargetPerson() && (*Outside)->GetTargetBarrier();
	});

	Stage->Do([this, Inside]() { TestNotNull(TEXT("The one inside goes on after people"), (*Inside)->GetTargetPerson()); });

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightBreachBehindTest, "Nevergone.Night.Breach.TakenFromBehind", NightBreachFlags)

bool FNightBreachBehindTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Do([Stage]()
	{
		Quiet(*Stage);

		Stage->Post(4).Barrier->TakeHit(Everything, nullptr);
		Stage->Zombie = Stage->Mode().SpawnZombie(ENightZombieType::Common, Stage->Before(Stage->Post(4), 8.0f));
	});

	Stage->Until(TEXT("somebody at whole boards is grabbed from behind"), 25.0, [Stage]() { return Stage->Zombie->GetState() == ENightZombieState::Grabbing; });

	Stage->Do([this, Stage]()
	{
		const UNightSurvivorComponent* Prey = Stage->Zombie->GetTargetPerson();

		TestTrue(TEXT("Their post stands"), Prey && Prey->Post && Prey->Post->IsStanding());
	});

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightBreachBoardsTest, "Nevergone.Night.Breach.NoHandsThroughBoards", NightBreachFlags)

bool FNightBreachBoardsTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Do([this, Stage]()
	{
		Quiet(*Stage);

		Stage->Zombie = Stage->Mode().SpawnZombie(ENightZombieType::Common, Stage->Before(*Stage->Person(1).Post, 3.2f));
		Stage->Post(4).Barrier->TakeHit(Everything, nullptr);

		TestFalse(TEXT("Boards between the two are enough"), Stage->Mode().IsExposed(Stage->Person(1), *Stage->Zombie));

		Stage->Person(1).Post->Barrier->TakeHit(Everything, nullptr);

		TestTrue(TEXT("Until they fall"), Stage->Mode().IsExposed(Stage->Person(1), *Stage->Zombie));
	});

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightBreachLeaperTest, "Nevergone.Night.Breach.LeaperIsAsItWas", NightBreachFlags)

bool FNightBreachLeaperTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Do([this, Stage]()
	{
		Quiet(*Stage);

		Stage->Post(4).Barrier->TakeHit(Everything, nullptr);
		Stage->Zombie = Stage->Mode().SpawnZombie(ENightZombieType::Leaper, Stage->Before(Stage->Post(4), 5.0f));

		TestFalse(TEXT("With one post down, who is at another is not for it"), Stage->Mode().IsExposed(Stage->Person(1), *Stage->Zombie));

		Stage->Person(1).GetBody()->SetActorLocation(Stage->Post(4).GetStandPoint() + FVector(0.0f, 0.0f, 92.0f));

		TestTrue(TEXT("Who is at the fallen one is"), Stage->Mode().IsExposed(Stage->Person(1), *Stage->Zombie));
	});

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightBreachAlliesTest, "Nevergone.Night.Breach.AlliesTurnToIt", NightBreachFlags)

bool FNightBreachAlliesTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	TSharedRef<TWeakObjectPtr<ANightZombie>> Outside = MakeShared<TWeakObjectPtr<ANightZombie>>();

	Stage->Until(TEXT("the gunner is at the gun"), 10.0, [Stage]() { return Stage->Person(2).GetMounted() != nullptr; });

	Stage->Do([Stage, Outside]()
	{
		// At the gunner's own boards, and in sight.
		*Outside = Stage->Mode().SpawnZombie(ENightZombieType::Common, Stage->Before(Stage->Post(2), 7.0f));
		Stage->Zombie = Stage->Mode().SpawnZombie(ENightZombieType::Common, FVector(0.0f, 0.0f, 0.0f));
	});

	Stage->Until(TEXT("the gunner leaves the gun for the one inside"), 3.0, [Stage]() { return !Stage->Person(2).GetMounted() || !Stage->Zombie.IsValid() || !Stage->Zombie->IsAlive(); });
	Stage->Until(TEXT("the one inside is shot"), 15.0, [Stage]() { return !Stage->Zombie.IsValid() || !Stage->Zombie->IsAlive(); });
	Stage->Until(TEXT("and the gunner goes back"), 20.0, [Stage]() { return Stage->Person(2).GetMounted() != nullptr; });

	// Somebody on patrol goes where they come in.
	Stage->Do([Stage]()
	{
		Stage->Person(1).Post = nullptr;
		Stage->Person(1).SetPatrol(true);
	});
	Stage->Wait(1.0);
	Stage->Do([Stage]() { Stage->Post(3).Barrier->TakeHit(Everything, nullptr); });
	Stage->Until(TEXT("the patrol is at the breach"), 15.0, [Stage]() { return Stage->Post(3).Contains(Stage->Person(1).GetFeet()); });

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightInsistPostTest, "Nevergone.Night.Insist.KeepsItsPost", NightBreachFlags)

bool FNightInsistPostTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	TSharedRef<TWeakObjectPtr<ANightZombie>> Second = MakeShared<TWeakObjectPtr<ANightZombie>>();

	Stage->Do([Stage, Second]()
	{
		Quiet(*Stage);

		// Out of the way of everybody: only the posts are left to choose from.
		for (UNightSurvivorComponent* Person : Stage->Mode().GetSurvivors())
		{
			Person->GetBody()->SetActorLocation(FVector(0.0f, 0.0f, 98.0f));
		}

		Stage->Mode().SetInsistShare(1.0f);

		Stage->Zombie = Stage->Mode().SpawnZombie(ENightZombieType::Common, Stage->Before(Stage->Post(1), 4.0f));
		*Second = Stage->Mode().SpawnZombie(ENightZombieType::Common, Stage->Before(Stage->Post(1), 5.0f, 1.0f));
	});

	Stage->Until(TEXT("both hit the boards of the dock"), 10.0, [Stage, Second]()
	{
		return Stage->Zombie->GetState() == ENightZombieState::Attacking && (*Second)->GetState() == ENightZombieState::Attacking;
	});

	Stage->Do([Stage]() { Stage->Post(4).Barrier->TakeHit(Everything, nullptr); });

	Stage->Until(TEXT("each has a post of its own"), 2.0, [Stage, Second]()
	{
		return Stage->Zombie->GetTargetBarrier() && (*Second)->GetTargetBarrier() && Stage->Zombie->GetTargetBarrier() != (*Second)->GetTargetBarrier();
	});

	Stage->Do([Stage]() { Stage->Barrier = Stage->Zombie->GetTargetBarrier(); });
	Stage->Wait(4.0);

	Stage->Do([this, Stage]()
	{
		TestTrue(TEXT("With the annex down it stays at its own post"), Stage->Zombie->GetTargetBarrier() == Stage->Barrier.Get() && Stage->Barrier->IsStanding());
		TestNull(TEXT("After nobody"), Stage->Zombie->GetTargetPerson());

		Stage->Barrier->TakeHit(Everything, nullptr);
	});

	Stage->Until(TEXT("its post is down, and it goes after people"), 3.0, [Stage]() { return Stage->Zombie->GetTargetPerson() != nullptr; });

	Stage->Do([this, Stage, Second]()
	{
		TestFalse(TEXT("As any other from now on"), Stage->Zombie->Insists());
		TestTrue(TEXT("The other one keeps to its post"), (*Second)->Insists() && !(*Second)->GetTargetPerson());

		for (ANightBarrier* Barrier : Stage->Mode().GetPostBarriers())
		{
			// Its own last: there is no post to go to by then.
			if (Barrier != (*Second)->GetTargetBarrier())
			{
				Barrier->TakeHit(Everything, nullptr);
			}
		}

		(*Second)->GetTargetBarrier()->TakeHit(Everything, nullptr);
	});

	Stage->Until(TEXT("with no post left it goes after people too"), 3.0, [Second]() { return (*Second)->GetTargetPerson() != nullptr; });

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightInsistNearTest, "Nevergone.Night.Insist.TurnsToWhoeverIsNear", NightBreachFlags)

bool FNightInsistNearTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Do([Stage]()
	{
		Quiet(*Stage);

		Stage->Mode().SetInsistShare(1.0f);
		Stage->Post(4).Barrier->TakeHit(Everything, nullptr);

		Stage->Zombie = Stage->Mode().SpawnZombie(ENightZombieType::Common, Stage->Before(Stage->Post(1), 4.0f));
	});

	Stage->Until(TEXT("it hits the boards of a post"), 25.0, [Stage]() { return Stage->Zombie->GetState() == ENightZombieState::Attacking; });

	Stage->Do([this, Stage]()
	{
		Stage->Barrier = Stage->Zombie->GetTargetBarrier();

		TestNull(TEXT("Whoever is behind whole boards is not near"), Stage->Zombie->GetTargetPerson());

		// Beside it, out in the yard. The one it was not after a moment ago.
		const FVector Side = Stage->Zombie->GetFeet() + Stage->Barrier->GetActorForwardVector() * 190.0f;

		Stage->Person(0).GetBody()->SetActorLocation(FVector(Side.X, Side.Y, 98.0f));
	});

	Stage->Until(TEXT("it goes for somebody beside it"), 2.0, [Stage]() { return Stage->Zombie->GetTargetPerson() == &Stage->Person(0); });

	Stage->Do([this, Stage]()
	{
		TestTrue(TEXT("Its post still stands"), Stage->Barrier->IsStanding());

		Stage->Person(0).GetBody()->SetActorLocation(FVector(0.0f, 0.0f, 98.0f));
	});

	Stage->Until(TEXT("they are gone, and it goes back to its post"), 6.0, [Stage]() { return Stage->Zombie->GetTargetBarrier() == Stage->Barrier.Get(); });

	Stage->Do([Stage]() { Stage->Zombie->SetActorLocation(FVector(0.0f, 0.0f, Stage->Zombie->GetActorLocation().Z)); });

	Stage->Until(TEXT("once in the house it stays after people"), 3.0, [Stage]() { return !Stage->Zombie->Insists() && Stage->Zombie->GetTargetPerson() && !Stage->Zombie->GetTargetBarrier(); });

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
