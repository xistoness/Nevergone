// Copyright Xyzto Works

#include "Tests/NightTestStage.h"

#include "Components/StaticMeshComponent.h"
#include "NavigationOctree.h"
#include "Night/NightEffects.h"

#if WITH_DEV_AUTOMATION_TESTS

constexpr EAutomationTestFlags NightBruteFlags = EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

namespace
{
	constexpr float WholeBarricade = 100000.0f;

	// Nobody shoots, and everybody stands in the middle of the house.
	void Gather(const FNightStage& Stage)
	{
		Stage.Mode().SetAlliesActive(false);

		for (int32 Index = 0; Index < 3; ++Index)
		{
			Stage.Person(Index).SetSafeguard(false);
			Stage.Person(Index).GetBody()->SetActorLocation(FVector(-250.0f, -150.0f + Index * 150.0f, 92.0f));
		}
	}

	bool IsInside(const FNightStage& Stage, const ANightZombie& Zombie)
	{
		return Stage.Mode().GetShelter()->GetZone(Zombie.GetFeet()) == ENightZone::Interior;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightBruteWayTest, "Nevergone.Night.Brute.ChoosesByTheWay", NightBruteFlags)

bool FNightBruteWayTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Do([Stage]()
	{
		Gather(*Stage);

		// In the corner between the annex and the house: the annex's boards are
		// nearer through its wall, the dock's nearer on foot.
		Stage->Zombie = Stage->Mode().SpawnZombie(ENightZombieType::Brute, FVector(770.0f, -300.0f, 0.0f));
	});
	Stage->Until(TEXT("it chooses"), 2.0, [Stage]() { return Stage->Zombie->GetTargetBarrier() != nullptr; });
	Stage->Do([this, Stage]()
	{
		const FVector Feet = Stage->Zombie->GetFeet();

		TestTrue(TEXT("The annex is nearer in a straight line"), Stage->Post(4).Barrier->DistanceTo(Feet) < Stage->Post(1).Barrier->DistanceTo(Feet));
		TestTrue(TEXT("It takes the dock"), Stage->Zombie->GetTargetBarrier() == Stage->Post(1).Barrier);
	});

	return true;
}

// Every other post is nearer than its own at some point of the way.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightBruteKeepsTest, "Nevergone.Night.Brute.KeepsItsPostRoundTheHouse", NightBruteFlags)

bool FNightBruteKeepsTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Do([Stage]()
	{
		Gather(*Stage);

		for (const int32 Index : { 0, 1, 2, 4 })
		{
			Stage->Post(Index).Barrier->TakeHit(WholeBarricade, nullptr);
		}

		// The only one left is on the far side.
		Stage->Zombie = Stage->Mode().SpawnZombie(ENightZombieType::Brute, FVector(-300.0f, -1400.0f, 0.0f));
	});
	Stage->Until(TEXT("it takes the window"), 2.0, [Stage]() { return Stage->Zombie->GetTargetBarrier() == Stage->Post(3).Barrier; });
	Stage->Do([this, Stage]()
	{
		for (const int32 Index : { 0, 1, 2, 4 })
		{
			TestTrue(TEXT("Raised"), Stage->Post(Index).Barrier->Repair());
		}
	});
	Stage->Speed(3.0f);
	Stage->Until(TEXT("it hits the window, and never looked at another"), 40.0, [this, Stage]()
	{
		if (Stage->Zombie->GetTargetBarrier() != Stage->Post(3).Barrier)
		{
			AddError(TEXT("It changed posts"));
			return true;
		}

		return Stage->Zombie->GetState() == ENightZombieState::Attacking;
	});

	return true;
}

// By each of the five gaps, from the end of the boards.
IMPLEMENT_COMPLEX_AUTOMATION_TEST(FNightBruteInTest, "Nevergone.Night.Brute.GoesInWhenItsPostFalls", NightBruteFlags)

void FNightBruteInTest::GetTests(TArray<FString>& OutNames, TArray<FString>& OutCommands) const
{
	for (int32 Index = 0; Index < 5; ++Index)
	{
		OutNames.Add(FString::Printf(TEXT("Post%d"), Index + 1));
		OutCommands.Add(FString::FromInt(Index));
	}
}

bool FNightBruteInTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	const int32 Index = FCString::Atoi(*Parameters);

	Stage->Do([Stage, Index]()
	{
		Gather(*Stage);

		Stage->Zombie = Stage->Mode().SpawnZombie(ENightZombieType::Brute, Stage->Before(Stage->Post(Index), 4.0f, 1.6f));
	});
	Stage->Until(TEXT("it hits the boards"), 10.0, [Stage]() { return Stage->Zombie->GetState() == ENightZombieState::Attacking; });
	Stage->Do([this, Stage, Index]()
	{
		TestFalse(TEXT("After nobody yet"), Stage->Zombie->IsHunting() || Stage->Zombie->GetTargetPerson());

		// Broken by somebody else: its post all the same.
		Stage->Post(Index).Barrier->TakeHit(WholeBarricade, nullptr);
	});
	Stage->Until(TEXT("it goes for somebody"), 3.0, [Stage]() { return Stage->Zombie->IsHunting() && Stage->Zombie->GetTargetPerson(); });
	Stage->Until(TEXT("it is through the gap"), 6.0, [Stage]() { return IsInside(*Stage, *Stage->Zombie); });
	Stage->Speed(2.0f);
	Stage->Until(TEXT("it strikes at them"), 20.0, [Stage]() { return Stage->Zombie->GetState() == ENightZombieState::Winding; });
	Stage->Do([this, Stage]()
	{
		TestTrue(TEXT("The other posts stand"), Stage->Mode().GetReport().PostBarriersLost == 1);
		TestEqual(TEXT("Nobody was moved"), Stage->Mode().GetReport().Repositioned, 0);
	});

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightBruteStaysTest, "Nevergone.Night.Brute.StaysWithABreachElsewhere", NightBruteFlags)

bool FNightBruteStaysTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	TSharedRef<TWeakObjectPtr<ANightZombie>> Late = MakeShared<TWeakObjectPtr<ANightZombie>>();

	Stage->Do([Stage]()
	{
		Gather(*Stage);

		Stage->Zombie = Stage->Mode().SpawnZombie(ENightZombieType::Brute, Stage->Before(Stage->Post(1), 3.0f));
	});
	Stage->Until(TEXT("it hits the boards"), 8.0, [Stage]() { return Stage->Zombie->GetState() == ENightZombieState::Attacking; });
	Stage->Do([Stage, Late]()
	{
		Stage->Post(4).Barrier->TakeHit(WholeBarricade, nullptr);

		// Another that comes with the breach there already.
		*Late = Stage->Mode().SpawnZombie(ENightZombieType::Brute, Stage->Before(Stage->Post(3), 6.0f));
	});
	Stage->Until(FString(), 5.0, [this, Stage, Late]()
	{
		const bool bAway = Stage->Zombie->GetTargetPerson() || Stage->Zombie->GetTargetBarrier() != Stage->Post(1).Barrier || (*Late)->GetTargetPerson();

		if (bAway)
		{
			AddError(TEXT("One left the boards for the breach"));
		}

		return bAway;
	});
	Stage->Do([this, Stage, Late]()
	{
		TestTrue(TEXT("Its own post was hit meanwhile"), Stage->Post(1).Barrier->GetHealthShare() < 1.0f);
		TestTrue(TEXT("The late one is at the window"), (*Late)->GetTargetBarrier() == Stage->Post(3).Barrier);
	});

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightBruteBackTest, "Nevergone.Night.Brute.BackToAPostWhenShutOut", NightBruteFlags)

bool FNightBruteBackTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Do([Stage]()
	{
		Gather(*Stage);

		Stage->Zombie = Stage->Mode().SpawnZombie(ENightZombieType::Brute, Stage->Before(Stage->Post(0), 3.0f));
	});
	Stage->Until(TEXT("it hits the boards"), 8.0, [Stage]() { return Stage->Zombie->GetState() == ENightZombieState::Attacking; });
	Stage->Do([Stage]()
	{
		Stage->Post(0).Barrier->TakeHit(WholeBarricade, nullptr);

		// Far enough to be out still when the boards are back.
		Stage->Zombie->SetActorLocation(Stage->Before(Stage->Post(0), 7.0f) + FVector(0.0f, 0.0f, 112.0f));
	});
	Stage->Until(TEXT("it goes for somebody"), 3.0, [Stage]() { return Stage->Zombie->GetTargetPerson() != nullptr; });
	Stage->Do([this, Stage]() { TestTrue(TEXT("Raised, with it outside"), !IsInside(*Stage, *Stage->Zombie) && Stage->Post(0).Barrier->Repair()); });
	Stage->Until(TEXT("it takes a post again"), 1.0, [Stage]()
	{
		const ANightBarrier* Boards = Stage->Zombie->GetTargetBarrier();

		return !Stage->Zombie->IsHunting() && !Stage->Zombie->GetTargetPerson() && Boards && Boards->Kind == ENightBarrierKind::Post && Boards->IsStanding();
	});
	Stage->Until(TEXT("and hits it"), 15.0, [Stage]() { return Stage->Zombie->GetState() == ENightZombieState::Attacking; });

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightTreadmillTest, "Nevergone.Night.Level.WalkingNowhereIsStuck", NightBruteFlags)

bool FNightTreadmillTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Do([Stage]()
	{
		Gather(*Stage);

		Stage->Zombie = Stage->Mode().SpawnZombie(ENightZombieType::Common, FVector(-3200.0f, 1800.0f, 0.0f));
	});
	Stage->Speed(3.0f);

	// A metre and a half forward, and back to where it was, all the time.
	Stage->Until(TEXT("it is moved to another arrival"), 25.0, [Stage]()
	{
		const FVector From(-3200.0f, 1800.0f, Stage->Zombie->GetActorLocation().Z);

		if (Stage->Mode().GetReport().Repositioned > 0)
		{
			return true;
		}

		if (FVector::Dist2D(Stage->Zombie->GetActorLocation(), From) > 150.0f)
		{
			Stage->Zombie->SetActorLocation(From);
		}

		return false;
	});

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightLeaperEmptyTest, "Nevergone.Night.Types.LeaperJumpsAnEmptyPost", NightBruteFlags)

bool FNightLeaperEmptyTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Do([Stage]()
	{
		Gather(*Stage);

		Stage->Zombie = Stage->Mode().SpawnZombie(ENightZombieType::Leaper, Stage->Before(Stage->Post(0), 8.0f, 1.0f));
	});
	Stage->Until(TEXT("it is inside"), 12.0, [this, Stage]()
	{
		if (Stage->Zombie->GetState() == ENightZombieState::Attacking)
		{
			AddError(TEXT("It stopped at the boards"));
		}

		return IsInside(*Stage, *Stage->Zombie);
	});
	Stage->Do([this, Stage]() { TestTrue(TEXT("Over whole boards"), Stage->Post(0).Barrier->GetHealthShare() >= 1.0f); });
	Stage->Until(TEXT("and has somebody"), 8.0, [Stage]() { return Stage->Zombie->GetState() == ENightZombieState::Grabbing; });

	return true;
}

// What a shot shows was a wall to every path for the rest of the night.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightEffectsNavTest, "Nevergone.Night.Level.EffectsStayOffTheNavmesh", NightBruteFlags)

bool FNightEffectsNavTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Do([Stage]()
	{
		ANightBurst* Burst = Stage->World()->SpawnActor<ANightBurst>(FVector::ZeroVector, FRotator::ZeroRotator);

		Burst->Begin(30.0f, 0.0f);
		Burst->AddBit(Stage->Mode().GetConfig()->Mesh(TEXT("Cube")), nullptr, FTransform(FVector(-300.0f, 0.0f, 50.0f)), FVector::ZeroVector, FVector::OneVector);
	});
	Stage->Wait(0.5);
	Stage->Do([this, Stage]()
	{
		FNavigationOctreeFilter All;

		All.bIncludeGeometry = All.bIncludeOffmeshLinks = All.bIncludeAreas = All.bIncludeMetaAreas = true;

		TArray<FNavigationOctreeElement> Elements;

		FNavigationSystem::GetCurrent<UNavigationSystemV1>(Stage->World())->FindElementsInNavOctree(FBox(FVector(-8000.0f), FVector(8000.0f)), All, Elements);

		TestTrue(TEXT("The level is there"), Elements.Num() > 10);

		TestFalse(TEXT("The bit is not"), Elements.ContainsByPredicate([](const FNavigationOctreeElement& Each)
		{
			const UActorComponent* Part = Cast<UActorComponent>(Each.GetSourceElement()->GetWeakUObject().Get());

			return Part && Part->GetOwner() && Part->GetOwner()->IsA<ANightBurst>();
		}));
	});

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
