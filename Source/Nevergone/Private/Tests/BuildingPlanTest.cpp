// Copyright Xyzto Works

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"

#include "Actors/ContainerActor.h"
#include "Algo/Count.h"
#include "Async/ParallelFor.h"
#include "Building/BuildingConfig.h"
#include "Building/BuildingPlanner.h"
#include "Components/StaticMeshComponent.h"
#include "Cycle/CycleConfig.h"
#include "Data/ContainerDefinition.h"
#include "Data/LootTable.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace NevergoneBuildingPlan
{
	static constexpr int32 Seeds = 1000;

	FBuildingOrder MakeOrder(FName Version, int32 Seed)
	{
		// The places of the city ask for 2 to 9.
		return { Version, Seed, 2 + Seed % 8, 6 };
	}

	// A thousand seeds of a version: every plan delivered is a good one.
	void TryVersion(FAutomationTestBase& Test, FName Version)
	{
		const UBuildingConfig* Config = UBuildingConfig::Get();

		if (!Test.TestTrue(TEXT("The version exists"), Config && Config->Versions.Contains(Version)))
		{
			return;
		}

		TArray<int32> Tries;
		TArray<FString> Wrong, Reasons;
		TArray<double> Took;
		TArray<int32> Zombies;
		Tries.SetNumZeroed(Seeds);
		Wrong.SetNum(Seeds);
		Reasons.SetNum(Seeds);
		Took.SetNumZeroed(Seeds);
		Zombies.SetNumZeroed(Seeds);

		ParallelFor(Seeds, [&](int32 Index)
		{
			const FBuildingOrder Order = MakeOrder(Version, Index + 1);
			const double Before = FPlatformTime::Seconds();

			const FBuildingPlan Plan = BuildingPlanner::Plan(*Config, Order);

			Took[Index] = FPlatformTime::Seconds() - Before;
			Wrong[Index] = Plan.IsValid() ? FString::Join(BuildingPlanner::Check(*Config, Plan), TEXT("; ")) : TEXT("no plan");
			Zombies[Index] = Plan.Zombies.Num();

			// How it got there: for the log only.
			Tries[Index] = Plan.bReserve ? Config->Tries : 0;

			for (int32 Try = 0; !Plan.bReserve && Try < Config->Tries && BuildingPlanner::GetTrySeed(Order.Seed, Try) != Plan.DrawnSeed; ++Try)
			{
				++Tries[Index];
			}

			if (Tries[Index] > 0)
			{
				FBuildingPlan First;
				BuildingPlanner::TryPlan(*Config, Order, Order.Seed, First, Reasons[Index]);
			}
		});

		int32 Reserves = 0, Bad = 0, Sum = 0;
		double Slowest = 0.0, Whole = 0.0;
		TMap<FString, int32> Counts;

		for (int32 Index = 0; Index < Seeds; ++Index)
		{
			Reserves += Tries[Index] >= Config->Tries;
			Sum += Tries[Index];
			Slowest = FMath::Max(Slowest, Took[Index]);
			Whole += Took[Index];

			if (!Wrong[Index].IsEmpty() && ++Bad <= 5)
			{
				Test.AddError(FString::Printf(TEXT("%s, seed %d: %s"), *Version.ToString(), Index + 1, *Wrong[Index]));
			}

			if (!Reasons[Index].IsEmpty())
			{
				FString Kind = Reasons[Index].Left(Reasons[Index].Find(TEXT(";")) == INDEX_NONE ? 200 : Reasons[Index].Find(TEXT(";")));

				for (TCHAR& Each : Kind) { Each = FChar::IsDigit(Each) ? TEXT('#') : Each; }

				++Counts.FindOrAdd(Kind);
			}
		}

		Counts.ValueSort(TGreater<int32>());

		FString Why;

		for (const TPair<FString, int32>& Each : Counts)
		{
			Why += FString::Printf(TEXT("\n    %4d  %s"), Each.Value, *Each.Key);
		}

		Test.AddInfo(FString::Printf(TEXT("%s: %d seeds, %d to the reserve, %.1f tries more on average, %.0f ms each (%.0f at most), %d not good; why the first try failed:%s"),
			*Version.ToString(), Seeds, Reserves, static_cast<double>(Sum) / Seeds, Whole / Seeds * 1000.0, Slowest * 1000.0, Bad, *Why));

		Test.TestEqual(TEXT("Every plan delivered is a good one"), Bad, 0);
		Test.TestTrue(TEXT("The reserve is for the odd seed"), Reserves <= Seeds / 50);

		// --- What only some visits have ---

		int32 Changes = 0, Lying = 0, Passages = 0, Fits = 0;

		for (int32 Seed = 1; Seed <= 200; ++Seed)
		{
			FBuildingPlan Plan = BuildingPlanner::Plan(*Config, MakeOrder(Version, Seed));
			FBuildingPlan Forced = Plan;

			BuildingPlanner::Surprise(*Config, Plan);

			const auto Lies = [](const FBuildingPlan& Each) { return Algo::CountIf(Each.Zombies, [](const FBuildingZombie& Zombie) { return Zombie.Duty == EBuildingDuty::Lying; }); };

			Changes += Plan.Return != EBuildingReturn::Nothing;
			Lying += Lies(Plan);
			Passages += Plan.Collapses.Num() > 0;

			const FBuildingPlan Once = Plan;
			BuildingPlanner::Surprise(*Config, Plan);
			Test.TestTrue(TEXT("Only one surprise for each plan"), Plan == Once);

			FBuildingSurpriseOrder Order;
			Order.Return = EBuildingReturn::Collapse;
			Order.Lying = true;
			BuildingPlanner::Surprise(*Config, Forced, Order);

			Fits += Lies(Forced);
			Test.TestTrue(TEXT("One lies at the most"), Lies(Forced) <= 1);
			Test.TestEqual(TEXT("A ceiling only falls where there is one that may"), Forced.Return == EBuildingReturn::Collapse, Forced.Collapses.Num() > 0);
		}

		Test.AddInfo(FString::Printf(TEXT("%s: of 200, %d change on the way back, %d have one lying (%d could), %d have a passage that may fall"), *Version.ToString(), Changes, Lying, Fits, Passages));
		Test.TestTrue(TEXT("About a third change on the way back"), Changes > 40 && Changes < 95);

		// --- The reserve is good for any place ---

		const auto IsGoodReserve = [&](int32 Seed)
		{
			for (int32 Zombies = 0; Zombies <= 10; ++Zombies)
			{
				FBuildingPlan Plan;
				FString Reason;

				if (!BuildingPlanner::TryPlan(*Config, { Version, Seed, Zombies, 6 }, Seed, Plan, Reason))
				{
					return false;
				}
			}

			return true;
		};

		if (!IsGoodReserve(Config->Versions[Version].ReserveSeed))
		{
			int32 Good = 1;

			while (Good < Seeds && !IsGoodReserve(Good)) { ++Good; }

			Test.AddError(FString::Printf(TEXT("The reserve of %s is no good; %d is"), *Version.ToString(), Good));
		}

		// --- The same seed, the same plan; and back from a save as it was ---

		const FBuildingPlan One = BuildingPlanner::Plan(*Config, MakeOrder(Version, 77));
		const FBuildingPlan Same = BuildingPlanner::Plan(*Config, MakeOrder(Version, 77));
		const FBuildingPlan Another = BuildingPlanner::Plan(*Config, MakeOrder(Version, 78));

		Test.TestTrue(TEXT("The same seed gives the same plan"), One == Same);
		Test.TestFalse(TEXT("Another one gives another"), One.Pieces == Another.Pieces);

		const TArray<uint8> Packed = One.Pack();

		Test.TestTrue(TEXT("A saved plan comes back identical, without the planner"), FBuildingPlan::Unpack(Packed) == One);
		Test.AddInfo(FString::Printf(TEXT("%s: %d pieces, %d KB saved"), *Version.ToString(), One.Pieces.Num(), Packed.Num() / 1024));
	}
}

#define NEVERGONE_PLAN_TEST(Version) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneBuildingPlan##Version##Test, "Nevergone.Building.Plan." #Version, EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter) \
	bool FNevergoneBuildingPlan##Version##Test::RunTest(const FString& Parameters) { NevergoneBuildingPlan::TryVersion(*this, TEXT(#Version)); return true; }

NEVERGONE_PLAN_TEST(Ring)
NEVERGONE_PLAN_TEST(Corridor)
NEVERGONE_PLAN_TEST(Hall)
NEVERGONE_PLAN_TEST(Shed)
NEVERGONE_PLAN_TEST(Workshop)
NEVERGONE_PLAN_TEST(Homes)

// Every look a container can have: its doors, lids and drawers open outwards,
// and shut again to where they were.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneContainerLooksTest, "Nevergone.Building.ContainerLooks",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneContainerLooksTest::RunTest(const FString& Parameters)
{
	const UBuildingConfig* Config = UBuildingConfig::Get();
	UWorld* World = AutomationCommon::GetAnyGameWorld();

	if (!TestTrue(TEXT("There are looks"), Config && World && Config->Looks.Num() > 10))
	{
		return false;
	}

	// High above whatever level this is.
	FVector Spot(0.0, 0.0, 50000.0);

	for (const TPair<FName, FContainerLook>& Each : Config->Looks)
	{
		const FString Name = Each.Key.ToString();

		Spot.Y += 500.0;

		AContainerActor* Container = World->SpawnActor<AContainerActor>(AContainerActor::StaticClass(), FTransform(Spot));
		Container->Stock(UCycleConfig::Get()->Container.LoadSynchronous(), Each.Value, 0.0, {});

		TArray<UStaticMeshComponent*> Parts;
		Container->GetComponents(Parts);

		const auto Find = [&Parts](const UStaticMesh* Mesh, int32 Skip) -> UStaticMeshComponent*
		{
			for (UStaticMeshComponent* Part : Parts)
			{
				if (Part->GetStaticMesh() == Mesh && Skip-- == 0)
				{
					return Part;
				}
			}

			return nullptr;
		};

		TArray<UStaticMeshComponent*> Mine;
		TMap<const UStaticMesh*, int32> Seen;

		for (const FContainerPart& Part : Each.Value.Parts)
		{
			Mine.Add(Find(Part.Mesh, Seen.FindOrAdd(Part.Mesh)++));
		}

		if (!TestTrue(Name + TEXT(" has its body and all its parts"), Each.Value.Body && !Mine.Contains(nullptr)))
		{
			continue;
		}

		const FBox Body = Each.Value.Body->GetBoundingBox().ShiftBy(Spot);

		TArray<FVector> Shut;
		TArray<FTransform> ShutAt;

		for (const UStaticMeshComponent* Part : Mine)
		{
			Shut.Add(Part->CalcBounds(Part->GetComponentTransform()).Origin);
			ShutAt.Add(Part->GetComponentTransform());
			TestTrue(Name + TEXT(": shut, each part is on the body"), Body.ExpandBy(12.0).IsInsideOrOn(Shut.Last()));
		}

		const auto Run = [Container]() { for (int32 Frame = 0; Frame < 40; ++Frame) { Container->Tick(1.0f / 30.0f); } };

		Container->OnContainerOpen();
		Run();

		for (int32 Index = 0; Index < Mine.Num(); ++Index)
		{
			if (Each.Value.Parts[Index].Moves())
			{
				const FVector By = Mine[Index]->CalcBounds(Mine[Index]->GetComponentTransform()).Origin - Shut[Index];

				TestTrue(FString::Printf(TEXT("%s: part %d opens to the front or up (%s)"), *Name, Index, *By.ToCompactString()),
					By.X > 5.0 || By.Z > 3.0 || (Each.Key == TEXT("Crate") && FMath::Abs(By.Y) > 20.0));
			}
		}

		Container->OnContainerClose();
		Run();

		for (int32 Index = 0; Index < Mine.Num(); ++Index)
		{
			TestTrue(Name + TEXT(": shut again as it was"), Mine[Index]->GetComponentTransform().Equals(ShutAt[Index], 0.1));
		}

		if (Each.Value.Padlock)
		{
			Container->Lock(3, 1, nullptr, nullptr, nullptr);

			TArray<UStaticMeshComponent*> Now;
			Container->GetComponents(Now);

			UStaticMeshComponent** Padlock = Now.FindByPredicate([&](const UStaticMeshComponent* Part) { return Part->GetStaticMesh() == Each.Value.Padlock; });

			TestTrue(Name + TEXT(": the padlock hangs on it"), Padlock && Body.ExpandBy(15.0).IsInside((*Padlock)->GetComponentLocation()));
		}

		Container->Destroy();
	}

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
