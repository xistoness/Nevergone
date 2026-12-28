// Copyright Xyzto Works

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Tests/SmokeSaveSlot.h"

#include "ActorComponents/ExcursionCommandComponent.h"
#include "ActorComponents/ExcursionCoverComponent.h"
#include "Characters/CharacterBase.h"
#include "Characters/ExcursionSurvivorNPC.h"
#include "Characters/ExplorationEnemyCharacter.h"
#include "EngineTools/NavReach.h"
#include "Types/FollowerOrderTypes.h"
#include "Audio/AudioSubsystem.h"

#include "Components/CapsuleComponent.h"
#include "EngineUtils.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "NavigationSystem.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneFollowerCoverPickTest, "Nevergone.Excursion.FollowerCover.Pick",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FNevergoneFollowerCoverPickTest::RunTest(const FString&)
{
	using namespace FollowerOrderRules;

	const auto Spot = [](TOptional<float> Path, float ToLeader, float Facing = 1.0f)
	{
		FHidingSpot Result;
		Result.PathLength = Path;
		Result.DistanceToLeader = ToLeader;
		Result.LeaderFacing = Facing;
		return Result;
	};

	const auto Pick = [](TArray<FHidingSpot> Spots) { return PickHidingSpot(Spots, 900.0f, 90.0f, 600.0f); };

	TestEqual(TEXT("None"), Pick({}), static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("The nearest"), Pick({ Spot(400.0f, 200.0f), Spot(150.0f, 200.0f) }), 1);
	TestEqual(TEXT("No way there"), Pick({ Spot({}, 200.0f) }), static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("Too far to walk"), Pick({ Spot(901.0f, 200.0f) }), static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("The player's own place"), Pick({ Spot(50.0f, 60.0f), Spot(500.0f, 300.0f) }), 1);
	TestEqual(TEXT("The side the player hides on wins over a little nearer"),
		Pick({ Spot(200.0f, 200.0f, -1.0f), Spot(300.0f, 200.0f, 1.0f) }), 1);

	TestEqual(TEXT("Too far from the player"), Pick({ Spot(50.0f, 601.0f), Spot(500.0f, 300.0f) }), 1);

	FHidingSpot Taken = Spot(50.0f, 200.0f);
	Taken.bRuledOut = true;
	TestEqual(TEXT("Somebody is there"), Pick({ Taken, Spot(500.0f, 300.0f) }), 1);

	FAimHits Hits;
	Hits.bPointReachable = true;
	Hits.bCoverReachable = true;
	TestTrue(TEXT("Aiming at a cover: the cover"), PickTarget(Hits) == EFollowerCommandTarget::Cover);
	Hits.bOperable = true;
	Hits.bOperableReachable = true;
	TestTrue(TEXT("Something to use wins over the cover it makes"), PickTarget(Hits) == EFollowerCommandTarget::Operable);

	return true;
}

namespace NevergoneFollowerCover
{
	// The real level, the real follower: hides with the player, comes out with
	// the player, and takes orders to a cover.
	class FCheckCommand : public IAutomationLatentCommand
	{
	public:

		virtual bool Update() override
		{
			FAutomationTestBase* Test = FAutomationTestFramework::Get().GetCurrentTest();

			World = AutomationCommon::GetAnyGameWorld();

			APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;

			Player = Controller ? Cast<ACharacterBase>(Controller->GetPawn()) : nullptr;

			if (!Test || !Player)
			{
				if (Test) { Test->AddError(TEXT("No player survivor")); }
				return true;
			}

			const double Waited = World->GetTimeSeconds() - StepStart;

			UExcursionCoverComponent* PlayerCover = Player->GetCoverComponent();

			UExcursionCoverComponent* Cover = Follower.IsValid() ? Follower->GetCoverComponent() : nullptr;

			switch (Step)
			{
			case 0:
				return Setup(*Test);

			case 1:
				if (Waited < 0.5) { return false; }

				if (!Test->TestTrue(TEXT("The player takes cover"), PlayerCover->IsInCover() || PlayerCover->TryEnterCover(Spots[0].Toward, 150.0f)))
				{
					return true;
				}
				return Next();

			case 2:
				if (!Cover->IsInCover() && Waited < 10.0) { return false; }

				Test->TestTrue(TEXT("The follower hides too"), Cover->IsInCover());
				Test->TestTrue(TEXT("Not where the player is"), FVector::Dist2D(Follower->GetActorLocation(), Player->GetActorLocation()) > 60.0);
				Test->AddInfo(FString::Printf(TEXT("Hid %.0f cm from the player after %.1f s"),
					FVector::Dist2D(Follower->GetActorLocation(), Player->GetActorLocation()), Waited));

				PlayerCover->ExitCover(ECoverExitReason::Stick);

				if (UAudioSubsystem* Audio = World->GetGameInstance()->GetSubsystem<UAudioSubsystem>())
				{
					Test->TestFalse(TEXT("The follower's cover does not touch the mix"), Audio->IsCoverMixActive());
				}
				return Next();

			case 3:
				if (Cover->IsInCover() && Waited < 3.0) { return false; }

				Test->TestFalse(TEXT("Comes out with the player"), Cover->IsInCover());
				Test->TestTrue(TEXT("And follows"), Follower->GetSurvivorState() == EExcursionSurvivorState::Following);

				Order(Spots[1]);
				return Next();

			case 4:
				if (Follower->GetSurvivorState() == EExcursionSurvivorState::Ordered && Waited < 12.0) { return false; }

				Test->TestTrue(TEXT("Told to take cover: in that cover"), Cover->IsInCover() &&
					FVector::Dist2D(Follower->GetActorLocation(), Spots[1].Stand) < 120.0);
				Test->TestTrue(TEXT("And waits there"), Follower->GetSurvivorState() == EExcursionSurvivorState::Waiting);

				// A new order while hidden, to where the player no longer is.
				Put(*Player, Start);
				Order(Spots[0]);
				return Next();

			case 5:
				if (Waited < 0.3) { return false; }

				if (Follower->GetSurvivorState() == EExcursionSurvivorState::Ordered && Waited < 12.0) { return false; }

				Test->TestTrue(TEXT("The new order's cover"), Cover->IsInCover() &&
					FVector::Dist2D(Follower->GetActorLocation(), Spots[0].Stand) < 120.0);

				Follower->FollowAgain();
				Test->TestFalse(TEXT("Called: out of cover"), Cover->IsInCover());
				return Next();

			case 6:
				// The command as a player gives it: the button held, the camera
				// on the cover, the button released.
				if (Waited < 1.5)
				{
					const FVector Wall = Spots[1].Stand + Spots[1].Toward * 40.0 + FVector(0.0, 0.0, 60.0);

					if (!bAimed)
					{
						bAimed = true;
						Put(*Player, Start);

						// Behind the player, a little to the side.
						const FVector Away = (Start - Spots[1].Stand).GetSafeNormal2D();
						Put(*Follower, Start + Away * 120.0 + FVector(-Away.Y, Away.X, 0.0) * 30.0);
						Player->FindComponentByClass<UExcursionCommandComponent>()->BeginAim();
					}

					Controller->SetControlRotation((Wall - Controller->PlayerCameraManager->GetCameraLocation()).Rotation());
					return false;
				}

				Player->FindComponentByClass<UExcursionCommandComponent>()->ReleaseAim();
				Test->TestTrue(TEXT("The command gives an order"), Follower->GetSurvivorState() == EExcursionSurvivorState::Ordered);
				return Next();

			case 7:
				if (Follower->GetSurvivorState() == EExcursionSurvivorState::Ordered && Waited < 12.0) { return false; }

				Test->TestTrue(TEXT("Aimed at a cover: in cover"), Cover->IsInCover());
				Test->AddInfo(FString::Printf(TEXT("Took cover %.0f cm from the one aimed at"),
					FVector::Dist2D(Follower->GetActorLocation(), Spots[1].Stand)));

				if (!FindFarPlace(*Test)) { return true; }

				// Far from a player in cover: it comes, and does not go in and out
				// of the covers where it was.
				Follower->FollowAgain();
				Put(*Follower, Far);
				Put(*Player, Spots[0].Stand);
				return Next();

			case 8:
				if (Waited < 0.5) { return false; }

				Test->TestTrue(TEXT("The player takes cover again"), PlayerCover->IsInCover() || PlayerCover->TryEnterCover(Spots[0].Toward, 150.0f));
				return Next();

			case 9:
				if (Cover->IsInCover() != bWasInCover)
				{
					bWasInCover = !bWasInCover;
					Entries += bWasInCover ? 1 : 0;
				}

				if (Waited < 12.0) { return false; }

				Test->TestTrue(TEXT("From afar, it comes closer"), FVector::Dist2D(Follower->GetActorLocation(), Player->GetActorLocation()) < 820.0);
				Test->TestTrue(TEXT("Hides once, not over and over"), Entries <= 2);
				Test->AddInfo(FString::Printf(TEXT("From %.0f cm away: %.0f cm in the end, %d entries"), FVector::Dist2D(Far, Player->GetActorLocation()),
					FVector::Dist2D(Follower->GetActorLocation(), Player->GetActorLocation()), Entries));
				return true;

			default:
				return true;
			}
		}

	private:

		bool Next()
		{
			++Step;
			StepStart = World->GetTimeSeconds();
			return false;
		}

		void Order(const FCoverSpot& Spot)
		{
			FFollowerOrder Wanted;
			Wanted.Location = Spot.Stand;
			Wanted.CoverDirection = Spot.Toward;
			Follower->GiveOrder(Wanted);
		}

		static void Put(ACharacter& Body, const FVector& Floor)
		{
			Body.SetActorLocation(Floor + FVector(0.0, 0.0, Body.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3.0),
				false, nullptr, ETeleportType::ResetPhysics);
		}

		// Somewhere with a way to the player, well past where hiding together ends.
		bool FindFarPlace(FAutomationTestBase& Test)
		{
			const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);

			for (int32 Try = 0; Nav && Try < 400; ++Try)
			{
				FNavLocation Place;

				if (Nav->GetRandomReachablePointInRadius(Start, 2500.0f, Place) && FVector::Dist2D(Place.Location, Spots[0].Stand) > 1100.0
					&& FMath::Abs(Place.Location.Z - Start.Z) < 30.0)
				{
					Far = Place.Location;
					return true;
				}
			}

			Test.AddError(TEXT("No place far from the start"));
			return false;
		}

		bool Setup(FAutomationTestBase& Test)
		{
			for (TActorIterator<AExplorationEnemyCharacter> It(World); It; ++It)
			{
				It->Destroy();
			}

			for (TActorIterator<AExcursionSurvivorNPC> It(World); It && !Follower.IsValid(); ++It)
			{
				Follower = *It;
			}

			if (!Follower.IsValid())
			{
				Test.AddError(TEXT("No survivor in the level"));
				return true;
			}

			// Covers around the player's start, far enough from each other.
			TArray<FCoverSpot> Found;
			Player->GetCoverComponent()->FindSpotsAround(Player->GetActorLocation(), 900.0f, Found);

			for (const FCoverSpot& Spot : Found)
			{
				FVector OnNav;

				if (!NevergoneNav::ProjectToNavMesh(Player, Spot.Stand, FVector(40.0, 40.0, 100.0), OnNav) ||
					!NevergoneNav::GetPathLength(Player, OnNav).IsSet())
				{
					continue;
				}

				if (Spots.IsEmpty() || (Spots.Num() == 1 && FVector::Dist2D(Spots[0].Stand, Spot.Stand) > 200.0))
				{
					Spots.Add(Spot);
				}
			}

			if (!Test.TestEqual(TEXT("Two covers near the start"), Spots.Num(), 2))
			{
				return true;
			}

			Start = Player->GetNavAgentLocation();
			Put(*Follower, Start);
			Put(*Player, Spots[0].Stand);
			Follower->Recruit();
			return Next();
		}

		UWorld* World = nullptr;
		ACharacterBase* Player = nullptr;
		TWeakObjectPtr<AExcursionSurvivorNPC> Follower;
		TArray<FCoverSpot> Spots;
		FVector Start = FVector::ZeroVector;
		FVector Far = FVector::ZeroVector;
		bool bAimed = false;
		bool bWasInCover = false;
		int32 Entries = 0;
		int32 Step = 0;
		double StepStart = 0.0;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneFollowerCoverLevelTest, "Nevergone.Excursion.FollowerCover.Level",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneFollowerCoverLevelTest::RunTest(const FString&)
{
	if (!AutomationOpenMap(TEXT("/Game/Blueprints/Level/LevelPrototype/Level_01/Level_01")))
	{
		AddError(TEXT("Could not open Level_01"));
		return false;
	}

	// AMyGameMode logs this as an Error whenever a level ends, and this test ends one.
	AddExpectedErrorPlain(TEXT("GameMode EndPlay called"), EAutomationExpectedErrorFlags::Contains, 0);

	ADD_LATENT_AUTOMATION_COMMAND(NevergoneSmokeSave::FUseTestSlotCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.0f));
	ADD_LATENT_AUTOMATION_COMMAND(NevergoneFollowerCover::FCheckCommand());

	// The level ends inside this test, not in the next one to open a map.
	ADD_LATENT_AUTOMATION_COMMAND(NevergoneSmokeSave::FLeaveLevelCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(NevergoneSmokeSave::FCleanTestSlotCommand());

	return true;
}

#endif
