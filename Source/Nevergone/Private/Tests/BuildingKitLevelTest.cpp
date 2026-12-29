// Copyright Xyzto Works

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"

#include "Tests/SmokeSaveSlot.h"

#include "ActorComponents/ExcursionCoverComponent.h"
#include "Characters/CharacterBase.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TargetPoint.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace NevergoneBuildingKit
{
	static const TCHAR* MapPath = TEXT("/Game/Cycle/BuildingKit/Maps/L_BuildingTest");

	// Where Scripts/building/plan.py puts them.
	const FVector FrontDoor(0.0, 750.0, 0.0);

	const FVector StairsMiddle(380.0, 680.0, 160.0);

	const FVector BeforeStairs(110.0, 680.0, 0.0);

	const FVector CorridorEnd(1150.0, 750.0, 0.0);

	const FVector BeforeCollapse(740.0, 750.0, 0.0);

	// The middle of the heap: nobody may get there.
	constexpr double CollapseMiddle = 1010.0;

	// What lets a body hide standing still from a capture, and what lets it crouch.
	constexpr double CaptureHeight = 96.0;

	constexpr double LowestCover = 55.0;

	constexpr double NarrowestCover = 80.0;

	class FFrameRateCommand : public IAutomationLatentCommand
	{
	public:

		explicit FFrameRateCommand(float InRate) : Rate(InRate) {}

		virtual bool Update() override
		{
			GEngine->SetMaxFPS(Rate);

			return true;
		}

	private:

		float Rate = 0.0f;
	};

	// Leaves the building while this test still listens: its end is an Error, and
	// it would be counted against whatever runs next.
	class FLeaveCommand : public IAutomationLatentCommand
	{
	public:

		virtual bool Update() override
		{
			GEngine->Exec(AutomationCommon::GetAnyGameWorld(), TEXT("Open /Game/Blueprints/Level/MainMenu/Level_MainMenu"));

			return true;
		}
	};

	// A visitor that walks by the navmesh with the real survivor: to every room,
	// up and down the stairs, and into the collapse, which must hold.
	class FVisitCommand : public IAutomationLatentCommand
	{
	public:

		virtual bool Update() override
		{
			Test = FAutomationTestFramework::Get().GetCurrentTest();
			World = AutomationCommon::GetAnyGameWorld();

			APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;

			Survivor = Controller ? Cast<ACharacterBase>(Controller->GetPawn()) : nullptr;

			if (!Test)
			{
				return true;
			}

			if (Began == 0.0)
			{
				Began = FPlatformTime::Seconds();
			}

			Navigation = World ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(World) : nullptr;

			if (!Survivor || !Navigation || World->GetTimeSeconds() < 1.0 || Navigation->GetNumRemainingBuildTasks() > 0)
			{
				if (FPlatformTime::Seconds() - Began < 40.0)
				{
					return false;
				}

				Test->AddError(TEXT("No survivor or no navmesh in the test building"));

				return true;
			}

			switch (Step)
			{
			case 0:
				Prepare();

				++Step;

				return false;

			case 1:
				return Climb();

			case 2:
				return Visit();

			case 3:
				return PushCollapse();

			default:
				TryCover();

				return true;
			}
		}

	private:

		FVector Feet() const
		{
			return Survivor->GetActorLocation() - FVector(0.0, 0.0, Survivor->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		}

		bool OnNavmesh(const FVector& Point) const
		{
			FNavLocation Found;

			return Navigation->ProjectPointToNavigation(Point, Found, FVector(30.0, 30.0, 60.0));
		}

		void Prepare()
		{
			for (TActorIterator<ATargetPoint> It(World); It; ++It)
			{
				if (It->ActorHasTag(TEXT("Room")))
				{
					Rooms.Add(*It);
				}
			}

			Test->TestEqual(TEXT("Furnished rooms to visit"), Rooms.Num(), 12);
			Test->TestTrue(TEXT("The navmesh goes through the front door"), OnNavmesh(FrontDoor));
			Test->TestTrue(TEXT("The navmesh goes up the stairs"), OnNavmesh(StairsMiddle));
			Test->TestFalse(TEXT("The navmesh does not go through the collapse"), OnNavmesh(CorridorEnd));
		}

		// Straight up the stairs with the body alone, whatever the navmesh says.
		bool Climb()
		{
			if (StepBegan == 0.0)
			{
				StepBegan = World->GetTimeSeconds();

				Survivor->TeleportTo(BeforeStairs + FVector(0.0, 0.0, 100.0), FRotator::ZeroRotator);

				return false;
			}

			if (World->GetTimeSeconds() - StepBegan < 4.0 && Feet().Z < 310.0)
			{
				Survivor->AddMovementInput(FVector::ForwardVector);

				return false;
			}

			Test->AddInfo(FString::Printf(TEXT("Climbed to %s: %s, floor up to %.0f deg, steps of %.0f, capsule %.0f x %.0f"),
				*Feet().ToCompactString(), *GetNameSafe(Survivor), Survivor->GetCharacterMovement()->GetWalkableFloorAngle(), Survivor->GetCharacterMovement()->MaxStepHeight,
				Survivor->GetCapsuleComponent()->GetScaledCapsuleRadius(), Survivor->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
			Test->TestTrue(TEXT("The body goes up the stairs"), Feet().Z > 300.0);

			Survivor->TeleportTo(FVector(-300.0, 750.0, 100.0), FRotator::ZeroRotator);

			++Step;

			return false;
		}

		// To the nearest room not seen yet, by its path, until there are none.
		bool Visit()
		{
			if (Route.IsEmpty())
			{
				if (Rooms.IsEmpty())
				{
					Test->AddInfo(FString::Printf(TEXT("Every room visited in %.0f s; stairs taken %d times"), World->GetTimeSeconds(), Climbs));
					Test->TestTrue(TEXT("Went up the stairs and came down"), Climbs >= 2);

					StepBegan = World->GetTimeSeconds();

					Survivor->TeleportTo(BeforeCollapse + FVector(0.0, 0.0, 100.0), FRotator::ZeroRotator);

					++Step;

					return false;
				}

				Choose();

				return false;
			}

			const FVector To = Route[0] - Feet();

			const bool bUpstairs = Feet().Z > 250.0;

			if (bUpstairs != bWasUpstairs)
			{
				bWasUpstairs = bUpstairs;

				++Climbs;
			}

			if (To.Size2D() < 20.0)
			{
				Route.RemoveAt(0);

				return false;
			}

			if (World->GetTimeSeconds() > Deadline)
			{
				Test->AddError(FString::Printf(TEXT("Stuck at %s on the way to %s"), *Feet().ToCompactString(), *Going));

				Route.Reset();

				return false;
			}

			Survivor->AddMovementInput(To.GetSafeNormal2D());

			return false;
		}

		// The nearest room by its path. Those with no way are errors and forgotten.
		void Choose()
		{
			double Shortest = MAX_dbl;

			ATargetPoint* Nearest = nullptr;

			TArray<ATargetPoint*> Left;

			for (ATargetPoint* Room : Rooms)
			{
				const UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(World, Feet(),
					Room->GetActorLocation() - FVector(0.0, 0.0, 100.0));

				if (!Path || !Path->IsValid() || Path->IsPartial())
				{
					Test->AddError(FString::Printf(TEXT("No way from %s to %s"), *Feet().ToCompactString(), *Room->Tags.Last().ToString()));

					continue;
				}

				Left.Add(Room);

				if (Path->GetPathLength() < Shortest)
				{
					Shortest = Path->GetPathLength();
					Nearest = Room;
					Route = Path->PathPoints;
				}
			}

			Rooms = Left;

			if (!Nearest)
			{
				return;
			}

			Rooms.Remove(Nearest);

			Going = Nearest->Tags.Last().ToString();
			Deadline = World->GetTimeSeconds() + 5.0 + 2.0 * Shortest / Survivor->GetCharacterMovement()->GetMaxSpeed();
		}

		bool PushCollapse()
		{
			if (World->GetTimeSeconds() - StepBegan < 3.0)
			{
				Survivor->AddMovementInput(FVector::ForwardVector);

				return false;
			}

			Test->AddInfo(FString::Printf(TEXT("Pushed into the collapse, stopped at %s"), *Feet().ToCompactString()));
			Test->TestTrue(TEXT("Got to the collapse"), Feet().X > BeforeCollapse.X + 60.0);
			Test->TestTrue(TEXT("The collapse holds"), Feet().X < CollapseMiddle && Feet().Z < 50.0);

			++Step;

			return false;
		}

		// Every piece big enough, from each of its sides a body can stand at.
		void TryCover()
		{
			const UExcursionCoverComponent* Cover = Survivor->FindComponentByClass<UExcursionCoverComponent>();

			if (!Cover)
			{
				Test->AddError(TEXT("The survivor has no cover component"));

				return;
			}

			const float Radius = Survivor->GetCapsuleComponent()->GetScaledCapsuleRadius();

			const float HalfHeight = Survivor->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();

			// Best answer of each kind of piece, however many there are.
			TMap<FString, FString> Answers;

			for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
			{
				const UStaticMeshComponent* Mesh = It->GetStaticMeshComponent();

				if (!It->ActorHasTag(TEXT("Furniture")) || !Mesh->IsCollisionEnabled() || !Mesh->GetStaticMesh())
				{
					continue;
				}

				const FBox Box = Mesh->GetStaticMesh()->GetBoundingBox();

				const FVector Size = Box.GetSize();

				const FTransform Place = It->GetActorTransform();

				const double Base = Place.TransformPosition(FVector(Box.GetCenter().X, Box.GetCenter().Y, Box.Min.Z)).Z;

				const double Floor = Base > 250.0 ? 320.0 : 0.0;

				if (Size.Z < LowestCover || FMath::Max(Size.X, Size.Y) < NarrowestCover || FMath::Abs(Base - Floor) > 30.0)
				{
					continue;
				}

				const FString Name = Mesh->GetStaticMesh()->GetName().RightChop(3);

				int32 Free = 0;

				int32 Found = 0;

				for (int32 Side = 0; Side < 4; ++Side)
				{
					const FVector Out = FRotator(0.0, 90.0 * Side, 0.0).Vector();

					// A side narrower than the least cover is no side to hide at.
					if ((Side % 2 == 0 ? Size.Y : Size.X) < NarrowestCover)
					{
						continue;
					}

					const FVector Face = Box.GetCenter() + Out * (Side % 2 == 0 ? Size.X : Size.Y) * 0.5;

					FVector Stand = Place.TransformPosition(Face) + Place.TransformVectorNoScale(Out) * (Radius + 12.0);

					Stand.Z = Floor + HalfHeight + 3.0;

					FCollisionQueryParams Params(SCENE_QUERY_STAT(BuildingKitCover), false, Survivor);

					if (World->OverlapBlockingTestByChannel(Stand, FQuat::Identity, ECC_Pawn,
						FCollisionShape::MakeCapsule(Radius, HalfHeight), Params))
					{
						continue;
					}

					++Free;

					Survivor->SetActorLocation(Stand, false, nullptr, ETeleportType::TeleportPhysics);

					FCoverSpot Spot;

					Found += Cover->FindSpotToward(Stand, -Place.TransformVectorNoScale(Out), 120.0f, Spot) ? 1 : 0;
				}

				const FString Answer = Free == 0 ? TEXT("no side free")
					: FString::Printf(TEXT("%s (%d of %d sides), %.0f high%s"), Found > 0 ? TEXT("cover") : TEXT("NO COVER"), Found, Free,
						Size.Z, Size.Z < CaptureHeight ? TEXT(", too low against a capture") : TEXT(""));

				if (!Answers.Contains(Name) || Found > 0)
				{
					Answers.Add(Name, Answer);
				}
			}

			Answers.KeySort(TLess<FString>());

			int32 Covers = 0;

			for (const TPair<FString, FString>& Answer : Answers)
			{
				Covers += Answer.Value.StartsWith(TEXT("cover")) ? 1 : 0;

				Test->AddInfo(FString::Printf(TEXT("%s: %s"), *Answer.Key, *Answer.Value));
			}

			// The ones a room is planned around.
			for (const TCHAR* Must : { TEXT("Gondola"), TEXT("ShopCounter"), TEXT("Bookcase"), TEXT("FrontDesk"), TEXT("BoxPallet"), TEXT("Forklift") })
			{
				const FString* Answer = Answers.Find(Must);

				Test->TestTrue(FString::Printf(TEXT("%s gives cover"), Must), Answer && Answer->StartsWith(TEXT("cover")));
			}

			Test->AddInfo(FString::Printf(TEXT("%d kinds of furniture give cover, of %d"), Covers, Answers.Num()));
		}

		FAutomationTestBase* Test = nullptr;

		UWorld* World = nullptr;

		ACharacterBase* Survivor = nullptr;

		UNavigationSystemV1* Navigation = nullptr;

		TArray<ATargetPoint*> Rooms;

		TArray<FVector> Route;

		FString Going;

		double Began = 0.0;

		double StepBegan = 0.0;

		double Deadline = 0.0;

		int32 Step = 0;

		int32 Climbs = 0;

		bool bWasUpstairs = false;
	};
}

// The furnished test building of the kit (Scripts/building), with the
// excursion's survivor. Its assets are out of Git, like the night's.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneBuildingKitTest, "Nevergone.Building.Visit",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneBuildingKitTest::RunTest(const FString& Parameters)
{
	if (!AutomationOpenMap(NevergoneBuildingKit::MapPath))
	{
		AddError(FString::Printf(TEXT("Could not open %s"), NevergoneBuildingKit::MapPath));

		return false;
	}

	// AMyGameMode logs this as an Error whenever a level ends, and this test ends one.
	AddExpectedErrorPlain(TEXT("GameMode EndPlay called"), EAutomationExpectedErrorFlags::Contains, 0);

	ADD_LATENT_AUTOMATION_COMMAND(NevergoneSmokeSave::FUseTestSlotCommand());

	// Without a window a frame lasts half a millisecond, and in steps so short the
	// engine's character does not get onto a slope. As in a game, then.
	ADD_LATENT_AUTOMATION_COMMAND(NevergoneBuildingKit::FFrameRateCommand(60.0f));
	ADD_LATENT_AUTOMATION_COMMAND(NevergoneBuildingKit::FVisitCommand());
	ADD_LATENT_AUTOMATION_COMMAND(NevergoneBuildingKit::FFrameRateCommand(0.0f));
	ADD_LATENT_AUTOMATION_COMMAND(NevergoneBuildingKit::FLeaveCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.0f));
	ADD_LATENT_AUTOMATION_COMMAND(NevergoneSmokeSave::FCleanTestSlotCommand());

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
