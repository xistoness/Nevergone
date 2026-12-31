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
#include "Data/ExplorationEnemyDefinition.h"
#include "Data/ItemDefinition.h"
#include "Data/LootTable.h"
#include "Data/NoiseDefinition.h"
#include "Characters/ExplorationEnemyCharacter.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

#include <atomic>

#if WITH_DEV_AUTOMATION_TESTS

namespace NevergoneBuildingPlan
{
	// The first ones are looked at closely too.
	constexpr int32 Close = 200;

	// Fewer with -PlanSeeds=, for a quick look while tuning: under Close, what is counted is told and not judged.
	int32 GetSeeds()
	{
		int32 Seeds = 1000;
		FParse::Value(FCommandLine::Get(), TEXT("PlanSeeds="), Seeds);
		return FMath::Max(Seeds, 12);
	}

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

		const int32 Seeds = GetSeeds();

		TArray<int32> Tries;
		TArray<FString> Wrong, Reasons;
		TArray<double> Took;
		TArray<int32> Zombies;
		Tries.SetNumZeroed(Seeds);
		Wrong.SetNum(Seeds);
		Reasons.SetNum(Seeds);
		Took.SetNumZeroed(Seeds);
		Zombies.SetNumZeroed(Seeds);

		TArray<FBuildingPlan> First;
		First.SetNum(FMath::Min(Close, Seeds));

		// As the game makes them: one, and nothing else going on.
		double Alone = 0.0, AloneMost = 0.0;

		for (int32 Index = 0; Index < 12; ++Index)
		{
			const double Before = FPlatformTime::Seconds();
			BuildingPlanner::Plan(*Config, MakeOrder(Version, Index + 1));
			const double Each = FPlatformTime::Seconds() - Before;

			Alone += Each / 12.0;
			AloneMost = FMath::Max(AloneMost, Each);
		}

		Test.AddInfo(FString::Printf(TEXT("%s: %.0f ms alone, %.0f at most"), *Version.ToString(), Alone * 1000.0, AloneMost * 1000.0));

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
				FBuildingPlan Failed;
				BuildingPlanner::TryPlan(*Config, Order, Order.Seed, Failed, Reasons[Index]);
			}

			if (First.IsValidIndex(Index))
			{
				First[Index] = Plan;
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

		// The one drawn over the most times, by itself: what a player would wait for.
		int32 Worst = 0;

		for (int32 Index = 1; Index < Seeds; ++Index)
		{
			Worst = Tries[Index] > Tries[Worst] ? Index : Worst;
		}

		const double Began = FPlatformTime::Seconds();
		BuildingPlanner::Plan(*Config, MakeOrder(Version, Worst + 1));
		const double Longest = FPlatformTime::Seconds() - Began;

		Test.AddInfo(FString::Printf(TEXT("%s: seed %d takes the most tries, %d more, and %.1f s alone"), *Version.ToString(), Worst + 1, Tries[Worst], Longest));
		Test.TestTrue(TEXT("Nobody waits long for a building"), Longest < 8.0);

		Test.TestEqual(TEXT("Every plan delivered is a good one"), Bad, 0);
		Test.TestTrue(TEXT("The reserve is for the odd seed"), Reserves <= Seeds / 50);

		// --- What only some visits have ---

		int32 Changes = 0, Lying = 0, Passages = 0, Fits = 0;

		for (const FBuildingPlan& Each : First)
		{
			FBuildingPlan Plan = Each;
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

			const int32 WayIn = Forced.FindRoom(FVector2f(Forced.Start.X, Forced.Start.Y));
			Test.TestFalse(TEXT("And not where one comes in"), Forced.Zombies.ContainsByPredicate([WayIn](const FBuildingZombie& Zombie) { return Zombie.Duty == EBuildingDuty::Lying && Zombie.Room == WayIn; }));
			Test.TestEqual(TEXT("A ceiling only falls where there is one that may"), Forced.Return == EBuildingReturn::Collapse, Forced.Collapses.Num() > 0);
		}

		Test.AddInfo(FString::Printf(TEXT("%s: of 200, %d change on the way back, %d have one lying (%d could), %d have a passage that may fall"), *Version.ToString(), Changes, Lying, Fits, Passages));

		const bool bJudged = First.Num() == Close;

		if (bJudged)
		{
			Test.TestTrue(TEXT("About a third change on the way back"), Changes > 40 && Changes < 95);
		}

		// --- The reserve is good for any place ---

		const auto IsGoodReserve = [&](int32 Seed)
		{
			std::atomic<bool> bGood = true;

			ParallelFor(11, [&](int32 Many)
			{
				FBuildingPlan Plan;
				FString Reason;

				if (bGood && !BuildingPlanner::TryPlan(*Config, { Version, Seed, Many, 6 }, Seed, Plan, Reason))
				{
					bGood = false;
				}
			});

			return bGood.load();
		};

		if (bJudged && !IsGoodReserve(Config->Versions[Version].ReserveSeed))
		{
			int32 Good = 1;

			while (Good < 1000 && !IsGoodReserve(Good)) { ++Good; }

			Test.AddError(FString::Printf(TEXT("The reserve of %s is no good; %d is"), *Version.ToString(), Good));
		}

		// --- As many zombies as somebody asks for, and none is none ---

		TArray<FBuildingPlan> Fewer;
		Fewer.SetNum(60);

		ParallelFor(Fewer.Num(), [&](int32 Index)
		{
			FBuildingOrder Order = MakeOrder(Version, 1 + Index / 3);
			Order.Zombies = Index % 3;
			Order.bExact = true;

			Fewer[Index] = BuildingPlanner::Plan(*Config, Order);
		});

		for (int32 Index = 0; Index < Fewer.Num(); ++Index)
		{
			Test.TestTrue(TEXT("A good plan with that few"), Fewer[Index].IsValid() && !Fewer[Index].bReserve);
			Test.TestEqual(TEXT("As many as were asked for"), Fewer[Index].Zombies.Num(), Index % 3);
		}

		// --- Room to move, and something to deal with zombies with ---

		TMap<FName, int32> Marks;
		int32 FewestKnocks = MAX_int32, FewestDead = MAX_int32, RoomsSeen = 0, RoomsCovered = 0, Covers = 0, Desks = 0, WithBoard = 0, ToBoard = 0, Containers = 0;

		// What a hall offers to whoever crosses it crouched, and who is to be found.
		int32 Spots = 0, SpotsCovered = 0, Refuges = 0, Locked = 0;
		double Farthest = 0.0, Floor = 0.0;

		const int32 Looked = FMath::Min(50, First.Num());

		for (int32 Seed = 1; Seed <= Looked; ++Seed)
		{
			const FBuildingPlan& Plan = First[Seed - 1];

			Refuges += Algo::CountIf(Plan.Rooms, [](const FBuildingRoom& Each) { return Each.bRefuge; });
			Locked += Algo::CountIf(Plan.Doors, [](const FBuildingDoor& Each) { return Each.bLocked; });

			TArray<FBox> LowOnes;

			const auto AddCovers = [&LowOnes](const TArray<FBox>& Blocks, const FTransform& There)
			{
				for (const FBox& Each : Blocks)
				{
					const FBox Box = Each.TransformBy(There);

					if (Box.Min.Z < 20.0 && Box.Max.Z >= 60.0)
					{
						LowOnes.Add(Box);
					}
				}
			};

			for (const FBuildingPiece& Piece : Plan.Pieces)
			{
				const FString Name = Piece.Piece.ToString();
				const FBuildingPieceInfo* Info = Piece.bGhost || (Name.StartsWith(TEXT("Wall_")) && !Name.StartsWith(TEXT("Wall_Half"))) ? nullptr : Config->Pieces.Find(Piece.Piece);

				AddCovers(Info ? Info->Blocks : TArray<FBox>(), FTransform(FRotator(Piece.Turn), FVector(Piece.At)));
			}

			for (const FBuildingKeyPlace& Place : Plan.KeyPlaces)
			{
				const TObjectPtr<UBuildingKeyRoom>* Key = Config->Versions[Version].KeyRooms.FindByPredicate([&Place](const UBuildingKeyRoom* Each) { return Each && Each->Level == Place.Level; });

				AddCovers(Key ? (*Key)->Blocks : TArray<FBox>(), FTransform(FRotator(0.0, Place.Yaw, 0.0), FVector(Place.At)));
			}

			for (const FBuildingRoom& Room : Plan.Rooms)
			{
				double Area = 0.0;

				for (const FBox2f& Each : Room.Areas) { Area += Each.GetArea(); }

				Floor += Area / 10000.0;

				if (Room.bShut || Area < 15.0 * 90000.0 || Room.Zone == TEXT("K"))
				{
					continue;
				}

				for (const FBox2f& Each : Room.Areas)
				{
					double Away = 100000.0;

					for (const FBox& Cover : LowOnes)
					{
						Away = FMath::Min(Away, FMath::Sqrt(FBox2f(FVector2f(Cover.Min.X, Cover.Min.Y), FVector2f(Cover.Max.X, Cover.Max.Y)).ComputeSquaredDistanceToPoint(Each.GetCenter())));
					}

					++Spots;
					SpotsCovered += Away < Config->CoverGap + 70.0;
					Farthest = FMath::Max(Farthest, Away);
				}
			}

			for (const FBuildingRoom& Room : Plan.Rooms)
			{
				FBox2f Area(ForceInit);

				for (const FBox2f& Each : Room.Areas) { Area += Each; }

				Test.TestTrue(FString::Printf(TEXT("Seed %d: a %s of 6 m by 6 at the least"), Seed, *Room.Kind.ToString()), Area.GetSize().GetMin() > 599.0f);
			}

			const int32 WayIn = Plan.FindRoom(FVector2f(Plan.Start.X, Plan.Start.Y));

			Test.TestFalse(TEXT("Nobody waits where the player comes in"), Plan.Zombies.ContainsByPredicate([WayIn](const FBuildingZombie& Each) { return Each.Room == WayIn; }));

			for (const FBuildingMark& Each : Plan.Marks)
			{
				++Marks.FindOrAdd(Each.Kind);
			}

			const auto Count = [&Plan](const TCHAR* Kind) { return static_cast<int32>(Algo::CountIf(Plan.Marks, [Kind](const FBuildingMark& Each) { return Each.Kind == Kind; })); };

			FewestKnocks = FMath::Min(FewestKnocks, Count(TEXT("Knock")));
			FewestDead = FMath::Min(FewestDead, Count(TEXT("Dead")));
			Containers += Plan.Containers.Num();

			// --- Half as tall as a person, with floor all round it ---

			TArray<int32> Middle;
			Middle.SetNumZeroed(Plan.Rooms.Num());

			for (const FBuildingPiece& Piece : Plan.Pieces)
			{
				const FBuildingPieceInfo* Info = Piece.bGhost ? nullptr : Config->Pieces.Find(Piece.Piece);

				FBox Box(ForceInit);

				for (const FBox& Each : Info ? Info->Blocks : TArray<FBox>())
				{
					Box += Each.TransformBy(FTransform(FRotator(Piece.Turn), FVector(Piece.At)));
				}

				// Someone at a school desk looks along its +X: not at a wall.
				if (Piece.Piece == TEXT("SchoolDesk"))
				{
					const FVector2f Here(Piece.At.X, Piece.At.Y);
					const FVector Way = FRotator(Piece.Turn).Vector();

					++Desks;
					Test.TestEqual(TEXT("A school desk has the room ahead of it"), Plan.FindRoom(Here + FVector2f(Way.X, Way.Y) * 200.0f), Plan.FindRoom(Here));

					const FBuildingPiece* Board = Plan.Pieces.FindByPredicate([&](const FBuildingPiece& Each) { return Each.Piece == TEXT("Blackboard") && Plan.FindRoom(FVector2f(Each.At.X, Each.At.Y) + FVector2f(FRotator(Each.Turn).Vector().X, FRotator(Each.Turn).Vector().Y) * 50.0f) == Plan.FindRoom(Here); });

					ToBoard += Board && FVector::DotProduct(Way, FRotator(Board->Turn).Vector()) < -0.9;
					WithBoard += Board != nullptr;
				}

				// UExcursionCoverComponent: what hides a crouched body, and not a standing one.
				if (!Box.IsValid || Box.Min.Z > 20.0 || Box.Max.Z < 55.0 || Box.Max.Z > 150.0 || FMath::Max(Box.GetSize().X, Box.GetSize().Y) < 60.0)
				{
					continue;
				}

				const int32 Room = Plan.FindRoom(FVector2f(Box.GetCenter().X, Box.GetCenter().Y));

				bool bFree = Room != INDEX_NONE;

				for (const FVector2f& Side : { FVector2f(1.0f, 0.0f), FVector2f(-1.0f, 0.0f), FVector2f(0.0f, 1.0f), FVector2f(0.0f, -1.0f) })
				{
					bFree = bFree && Plan.FindRoom(FVector2f(Box.GetCenter().X, Box.GetCenter().Y) + Side * FVector2f(Box.GetExtent().X + 100.0f, Box.GetExtent().Y + 100.0f)) == Room;
				}

				Middle[bFree ? Room : 0] += bFree;
			}

			for (int32 Room = 0; Room < Plan.Rooms.Num(); ++Room)
			{
				if (!Plan.Rooms[Room].bShut && !Plan.Rooms[Room].bSky)
				{
					++RoomsSeen;
					RoomsCovered += Middle[Room] > 0;
					Covers += Middle[Room];
				}
			}
		}

		Test.AddInfo(FString::Printf(TEXT("%s: %.0f m2 of floor; %.0f%% of the floor of its halls is within %.0f cm of cover, the farthest %.0f; %d of %d have a refuge, %d of them locked"),
			*Version.ToString(), Floor / Looked, 100.0 * SpotsCovered / FMath::Max(Spots, 1), Config->CoverGap + 70.0, Farthest, Refuges, Looked, Locked));

		if (bJudged)
		{
			Test.TestTrue(TEXT("Something to hide behind all the way across a hall"), SpotsCovered * 100 >= Spots * 88);
			Test.TestTrue(TEXT("Some shut themselves in, and some only hide"), Refuges >= 15 && Refuges <= 45 && Locked >= 5 && Locked <= Refuges);
		}

		FString Counted;

		for (const TPair<FName, int32>& Each : Marks)
		{
			Counted += FString::Printf(TEXT("%s%.1f %s"), Counted.IsEmpty() ? TEXT("") : TEXT(", "), Each.Value / static_cast<double>(Looked), *Each.Key.ToString());
		}

		Test.AddInfo(FString::Printf(TEXT("%s, in each: %s, %.1f containers (at least %d Knock and %d Dead); %.0f%% of %.1f rooms have cover in the middle, %.1f pieces each; %.1f school desks, %d of %d to the board"),
			*Version.ToString(), *Counted, Containers / static_cast<double>(Looked), FewestKnocks, FewestDead, 100.0 * RoomsCovered / FMath::Max(RoomsSeen, 1), RoomsSeen / static_cast<double>(Looked), static_cast<double>(Covers) / FMath::Max(RoomsSeen, 1), Desks / static_cast<double>(Looked), ToBoard, WithBoard));
		Test.TestTrue(TEXT("Things to throw or to leave"), Marks.FindRef(TEXT("Item")) >= Looked * 14);
		Test.TestEqual(TEXT("Two devices that call them away"), Marks.FindRef(TEXT("Device")), Looked * 2);
		Test.TestTrue(TEXT("Things to knock over on the way"), Marks.FindRef(TEXT("Knock")) >= Looked * Config->KnockOdds.Fewest * 3 / 4 && FewestKnocks >= 3);
		Test.TestTrue(TEXT("The dead are many"), FewestDead >= 3);
		Test.TestTrue(TEXT("Cover to cross most rooms behind"), RoomsCovered * 10 >= RoomsSeen * 7);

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

// The zombies of the buildings: sure of nobody at once, and no nose for survivors.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneBuildingZombiesTest, "Nevergone.Building.World.Zombies",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneBuildingZombiesTest::RunTest(const FString& Parameters)
{
	const UBuildingConfig* Config = UBuildingConfig::Get();

	if (!TestTrue(TEXT("There are zombies"), Config && !Config->Guards.IsEmpty() && !Config->Walkers.IsEmpty()))
	{
		return false;
	}

	TArray<TSoftClassPtr<AExplorationEnemyCharacter>> All = Config->Guards;
	All.Append(Config->Walkers);

	for (const TSoftClassPtr<AExplorationEnemyCharacter>& Each : All)
	{
		const UClass* Class = Each.LoadSynchronous();
		const UExplorationEnemyDefinition* Its = Class ? Class->GetDefaultObject<AExplorationEnemyCharacter>()->GetDefinition() : nullptr;

		if (!TestNotNull(Each.GetAssetName(), Its))
		{
			continue;
		}

		TestTrue(TEXT("It smells baits"), Its->bCanSmell);
		TestEqual(TEXT("And no survivor"), Its->SmellRadius, 0.0f);

		const auto Seconds = [Its](float Distance, bool bCrouched) { return Its->TimeToConfirmSeconds / Its->GetConfirmPace(Distance, bCrouched); };

		TestTrue(TEXT("Not two seconds, and never at once"), Seconds(100.0f, false) > 1.85f && Seconds(100.0f, false) < 2.75f);
		TestTrue(TEXT("Longer far away, and not so long as to cross a room and leave"), Seconds(Its->SightRadius, false) > Its->TimeToConfirmSeconds * 1.4f && Seconds(Its->SightRadius, false) < 4.5f);
		TestEqual(TEXT("Half as long again when crouched"), Seconds(100.0f, true), Its->TimeToConfirmSeconds * 1.5f, 0.01f);
		TestTrue(TEXT("More with every step away"), Seconds(600.0f, false) > Seconds(300.0f, false) && Seconds(900.0f, false) > Seconds(600.0f, false));
	}

	return true;
}

// What the player uses against them is heard, and smelt, from another room.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneBuildingToolsTest, "Nevergone.Building.World.Tools",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneBuildingToolsTest::RunTest(const FString& Parameters)
{
	const UBuildingConfig* Config = UBuildingConfig::Get();

	if (!TestTrue(TEXT("There is what to knock over"), Config && Config->Knocks.Num() >= 5))
	{
		return false;
	}

	// Through one wall, as far as they hear.
	const UExplorationEnemyDefinition* Its = Config->Guards[0].LoadSynchronous()->GetDefaultObject<AExplorationEnemyCharacter>()->GetDefinition();
	const float Hears = Its->HearingRadius * Its->HearingOcclusionPerWall;

	for (const TPair<FName, TSoftClassPtr<AActor>>& Each : Config->Knocks)
	{
		const UClass* Class = Each.Value.LoadSynchronous();
		const FObjectProperty* Property = Class ? FindFProperty<FObjectProperty>(Class, TEXT("ImpactNoise")) : nullptr;
		const UNoiseDefinition* Noise = Property ? Cast<UNoiseDefinition>(Property->GetObjectPropertyValue_InContainer(Class->GetDefaultObject())) : nullptr;

		if (TestNotNull(Each.Key.ToString() + TEXT(" is heard"), Noise))
		{
			TestTrue(Each.Key.ToString() + TEXT(" from the next room"), Noise->Loudness * Hears > 1200.0f);
		}
	}

	const FBuildingLoose* Bait = Config->Loose.Find(TEXT("Bait"));
	const UItemDefinition* Item = Bait ? Bait->Item.LoadSynchronous() : nullptr;

	if (TestNotNull(TEXT("There is bait"), Item))
	{
		TestTrue(TEXT("Smelt from across a room"), Item->ScentRadius >= 1200.0f);
	}

	return true;
}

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
