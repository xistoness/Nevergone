// Copyright Xyzto Works

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Tests/LevelTestCommands.h"

#include "ActorComponents/ExcursionCommandComponent.h"
#include "ActorComponents/ExcursionCoverComponent.h"
#include "ActorComponents/ExcursionPistolComponent.h"
#include "ActorComponents/ExcursionThrowComponent.h"
#include "ActorComponents/ExplorationModeComponent.h"
#include "ActorComponents/ExplorationPerceptionComponent.h"
#include "Building/BuildingConfig.h"
#include "Building/BuildingHordeSubsystem.h"
#include "Building/BuildingLeft.h"
#include "Building/BuildingPlanner.h"
#include "Building/BuildingSubsystem.h"
#include "Characters/CharacterBase.h"
#include "Characters/ExcursionSurvivorNPC.h"
#include "Characters/ExplorationEnemyCharacter.h"
#include "World/DialogueSubsystem.h"
#include "World/ExcursionEncounterSubsystem.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "Perception/AIPerceptionSystem.h"
#include "Perception/AISense_Hearing.h"
#include "Perception/AISense_Sight.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace NevergoneBuildingHorde
{
	ACharacterBase* GetSurvivor(const UWorld* World)
	{
		const APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;

		return Player ? Cast<ACharacterBase>(Player->GetPawn()) : nullptr;
	}

	void Put(ACharacter& Body, const FVector& Floor)
	{
		Body.TeleportTo(Floor + FVector(0.0, 0.0, Body.GetSimpleCollisionHalfHeight() + 4.0), Body.GetActorRotation());
	}

	void Blind(UWorld& World)
	{
		for (TActorIterator<AExplorationEnemyCharacter> It(&World); It; ++It)
		{
			if (UExplorationPerceptionComponent* Senses = It->GetController() ? It->GetController()->FindComponentByClass<UExplorationPerceptionComponent>() : nullptr)
			{
				Senses->SetSenseEnabled(UAISense_Sight::StaticClass(), false);
				Senses->SetSenseEnabled(UAISense_Hearing::StaticClass(), false);
				Senses->SetComponentTickEnabled(false);
			}
		}
	}

	bool Reaches(UWorld* World, const FVector& From, const FVector& To)
	{
		const UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(World, From, To);

		return Path && Path->IsValid() && !Path->IsPartial();
	}

	double FromExits(const FBuildingPlan& Plan, const FVector& At)
	{
		double Nearest = MAX_dbl;

		for (const FBuildingDoor& Each : Plan.Doors)
		{
			Nearest = Each.bExit ? FMath::Min(Nearest, FVector::Dist2D(FVector(Each.At), At)) : Nearest;
		}

		return Nearest;
	}

	// Four shots and who they bring, then the fifth, in a building of that version,
	// with the player going from room to room meanwhile.
	class FHordeCommand : public IAutomationLatentCommand
	{
	public:

		explicit FHordeCommand(FName InVersion) : Version(InVersion) {}

		virtual bool Update() override
		{
			FAutomationTestBase* Test = FAutomationTestFramework::Get().GetCurrentTest();
			UWorld* World = AutomationCommon::GetAnyGameWorld();
			UBuildingSubsystem* Building = UBuildingSubsystem::Get(World);
			UBuildingHordeSubsystem* Horde = UBuildingHordeSubsystem::Get(World);
			ACharacterBase* Body = GetSurvivor(World);

			if (!Test || !Building || !Horde || !Body || !World->HasBegunPlay())
			{
				return !Test;
			}

			if (Step == 0)
			{
				Building->Clear();
				Body->SetActorEnableCollision(false);
				Body->TeleportTo(FVector(0.0, 0.0, 3000.0), FRotator::ZeroRotator);
				++Step;
				return false;
			}

			const FBuildingHorde& Numbers = UBuildingConfig::Get()->Horde;

			if (Step == 1)
			{
				const FBuildingPlan Drawn = BuildingPlanner::Plan(*UBuildingConfig::Get(), { Version, 3, 4, 6 });

				if (!Test->TestTrue(TEXT("It stands"), Building->Build(Drawn)))
				{
					return true;
				}

				Building->PutPeople();
				Body->SetActorEnableCollision(true);

				// Getting up gives their senses back: nobody is to be seen.
				if (UAIPerceptionSystem* Senses = UAIPerceptionSystem::GetCurrent(World))
				{
					Senses->UnregisterSource(*Body);
				}

				for (const FBuildingContainer& Each : Building->GetPlan().Containers)
				{
					Stands.Add(FVector(Each.Stand));
				}

				Put(*Body, FVector(Building->GetPlan().FindMain()->Stand));
				Shot = Body->GetActorLocation();

				Horde->OnBorn.AddRaw(this, &FHordeCommand::HandleBorn, World, Test);

				for (int32 Each = 1; Each <= 4; ++Each)
				{
					Horde->NoteShot(Shot);

					Test->TestEqual(TEXT("Every shot counts"), Horde->GetShots(), Each);
				}

				Test->TestFalse(TEXT("Not the horde yet"), Horde->IsHorde());

				for (const FBuildingZombie& Each : Building->GetPlan().Zombies)
				{
					Own.Add(Each.Name);
				}

				Began = World->GetTimeSeconds();
				++Step;
				return false;
			}

			Blind(*World);

			if (!Test->TestFalse(TEXT("Nobody caught the player"), World->GetSubsystem<UExcursionEncounterSubsystem>()->HasPlayerDied()))
			{
				Horde->OnBorn.RemoveAll(this);
				return true;
			}

			const double Now = World->GetTimeSeconds() - Began;

			// From room to room, as whoever runs.
			if (Now > Moved + 1.5 && Step < 5)
			{
				Moved = Now;
				Put(*Body, Stands[Stop++ % Stands.Num()]);
			}

			// Nobody is stopped by the player on the way.
			for (const TWeakObjectPtr<AExplorationEnemyCharacter>& Each : Horde->GetOutsiders())
			{
				if (!Each.IsValid())
				{
					continue;
				}

				const EExplorationEnemyState State = Each->GetBehaviorState();

				Test->TestFalse(TEXT("Nobody from outside hunts somebody they have not found"), State == EExplorationEnemyState::Chase || State == EExplorationEnemyState::Catch);

				// Right after getting up.
				if (State != EExplorationEnemyState::Lying && Each->GetController() && !Looked.Contains(Each->GetFName()))
				{
					Looked.Add(Each->GetFName());

					const UExplorationPerceptionComponent* Senses = Each->GetController()->FindComponentByClass<UExplorationPerceptionComponent>();

					Test->TestTrue(TEXT("It goes to see"), State == EExplorationEnemyState::Investigate);
					Test->TestTrue(TEXT("What was shot, where it was"), Senses && Senses->HasLastKnownLocation() && Senses->GetLastKnownLocation().Equals(Shot, 1.0));
				}
			}

			Most = FMath::Max(Most, Horde->CountAlive());

			switch (Step)
			{
			case 2:
				if (Horde->CountBorn() > 0 && First == 0.0)
				{
					First = Now;
					Test->TestTrue(FString::Printf(TEXT("The first, %.1f s after the shot"), Now), Now >= Numbers.FirstLeast - 0.1);
				}

				if (Horde->CountBorn() < 10 && Now < 60.0)
				{
					return false;
				}

				Test->TestEqual(TEXT("One, two, three and four of them"), Horde->CountBorn(), 10);
				Test->AddInfo(FString::Printf(TEXT("%s: the ten in %.1f s, by %d ways, the first at %.1f"), *Version.ToString(), Now, Entered.Num(), First));
				Waited = Now;
				break;

			case 3:
				// And no more.
				if (Now < Waited + 4.0)
				{
					return false;
				}

				Test->TestEqual(TEXT("And no more"), Horde->CountBorn(), 10);
				Test->TestTrue(TEXT("By more than one way"), Entered.Num() > 1);

				Shot = Body->GetActorLocation();
				Horde->NoteShot(Shot);

				Test->TestTrue(TEXT("The fifth brings them all"), Horde->IsHorde());
				Waited = Now;
				break;

			case 4:
				if (Horde->CountAlive() < Numbers.MostAlive && Now < Waited + 60.0)
				{
					return false;
				}

				Test->TestEqual(TEXT("They come up to as many as there may be"), Horde->CountAlive(), Numbers.MostAlive);

				// Two less, and two others come.
				Born = Horde->CountBorn();

				for (int32 Left = 2, Index = 0; Left > 0 && Index < Horde->GetOutsiders().Num(); ++Index)
				{
					if (AExplorationEnemyCharacter* One = Horde->GetOutsiders()[Index].Get(); One && One->GetBehaviorState() != EExplorationEnemyState::Dead)
					{
						One->TakeShot(1000.0f, false);
						--Left;
					}
				}

				Test->TestEqual(TEXT("Shot dead"), Horde->CountAlive(), Numbers.MostAlive - 2);
				Waited = Now;
				break;

			case 5:
				if (Horde->CountBorn() < Born + 2 && Now < Waited + 30.0)
				{
					return false;
				}

				Test->TestEqual(TEXT("It never ends"), Horde->CountBorn(), Born + 2);
				Waited = Now;
				break;

			default:
				if (Now < Waited + 4.0)
				{
					return false;
				}

				Test->TestEqual(TEXT("With as many as there may be, no more"), Most, Numbers.MostAlive);

				// From everywhere to every way out.
				for (const FVector& Each : Stands)
				{
					Test->TestTrue(TEXT("There is a way out"), Reaches(World, Each, FVector(Building->GetPlan().Start)));
				}

				{
					// Whoever dies there now leaves only what is of the place.
					FBuildingPlan Plan;
					FBuildingLeft::Read(*World, Plan);

					Test->TestEqual(TEXT("The place keeps its own"), Plan.Zombies.Num(), Own.Num());

					for (const FBuildingZombie& Each : Plan.Zombies)
					{
						Test->TestTrue(TEXT("And nobody else"), Own.Contains(Each.Name));
					}

					// And the windows as they are now.
					for (const FVector3f& At : Broken)
					{
						Test->TestFalse(TEXT("No window they came by is whole"), Plan.Pieces.ContainsByPredicate([&At](const FBuildingPiece& Each)
						{
							return Each.At.Equals(At, 1.0f) && (Each.Piece.ToString().EndsWith(TEXT("_Glass")) || Each.Piece.ToString().EndsWith(TEXT("_Planks")));
						}));
					}
				}

				Horde->OnBorn.RemoveAll(this);
				return true;
			}

			++Step;
			return false;
		}

	private:

		void HandleBorn(AExplorationEnemyCharacter& One, const FBuildingEntry& Way, UWorld* World, FAutomationTestBase* Test)
		{
			const FBuildingPlan& Plan = UBuildingSubsystem::Get(World)->GetPlan();
			const FVector Here = GetSurvivor(World)->GetActorLocation();

			Test->TestTrue(FString::Printf(TEXT("%s not in the room of the player"), *One.GetName()), Plan.FindRoom(FVector2f(Here.X, Here.Y)) != Way.Room);
			Test->TestTrue(FString::Printf(TEXT("%s far from the ways out"), *One.GetName()), FromExits(Plan, Way.At) >= UBuildingConfig::Get()->Horde.FromExit - 65.0);

			Entered.Add(Way.At);

			if (!Way.Kind.IsNone())
			{
				Broken.Add(Way.Piece);
			}
		}

		FName Version;

		int32 Step = 0;
		double Began = 0.0;
		double Moved = 0.0;
		double Waited = 0.0;
		double First = 0.0;
		int32 Stop = 0;
		int32 Most = 0;
		int32 Born = 0;

		FVector Shot = FVector::ZeroVector;
		TArray<FVector> Stands;
		TSet<FVector> Entered;
		TArray<FVector3f> Broken;
		TSet<FName> Own;
		TSet<FName> Looked;
	};

	// The pistol in somebody's hand, in the yard.
	class FPistolCommand : public IAutomationLatentCommand
	{
	public:

		virtual bool Update() override
		{
			FAutomationTestBase* Test = FAutomationTestFramework::Get().GetCurrentTest();
			UWorld* World = AutomationCommon::GetAnyGameWorld();
			ACharacterBase* Body = GetSurvivor(World);

			if (!Test || !Body || !World->HasBegunPlay())
			{
				return !Test;
			}

			UExcursionPistolComponent* Pistol = Body->FindComponentByClass<UExcursionPistolComponent>();
			UExplorationModeComponent* Mode = Body->FindComponentByClass<UExplorationModeComponent>();
			UBuildingHordeSubsystem* Horde = UBuildingHordeSubsystem::Get(World);

			const double Now = World->GetTimeSeconds() - Began;

			switch (Step)
			{
			case 0:
			{
				if (!Test->TestNotNull(TEXT("Everybody goes out with it"), Pistol) || !Test->TestTrue(TEXT("There is room"), FindLane(*World, *Body)))
				{
					return true;
				}

				for (TActorIterator<AExplorationEnemyCharacter> It(World); It; ++It)
				{
					It->Destroy();
				}

				// Who lives in the yard comes to talk, and the world stops for it.
				World->GetGameInstance()->GetSubsystem<UDialogueSubsystem>()->EndDialogue();

				for (TActorIterator<AExcursionSurvivorNPC> It(World); It; ++It)
				{
					It->Destroy();
				}

				if (UAIPerceptionSystem* Senses = UAIPerceptionSystem::GetCurrent(World))
				{
					Senses->UnregisterSource(*Body);
				}

				Test->TestFalse(TEXT("Put away"), Pistol->IsDrawn());
				Mode->Input_FirePressed();
				Mode->Input_AimPressed();
				Test->TestFalse(TEXT("And then nothing aims it"), Pistol->IsAimHeld());
				Mode->Input_FireReleased();

				Mode->Input_DrawPressed();
				Test->TestTrue(TEXT("Drawn"), Pistol->IsDrawn());

				Mode->Input_AimPressed();
				Test->TestTrue(TEXT("Aimed"), Pistol->IsAiming());

				Mode->Input_ThrowPressed();
				Mode->Input_CommandPressed();
				Mode->Input_ToolRingPressed();
				Test->TestFalse(TEXT("No throw with it"), Body->FindComponentByClass<UExcursionThrowComponent>()->IsAiming());
				Test->TestFalse(TEXT("No ring with it"), Body->FindComponentByClass<UExcursionThrowComponent>()->IsRingOpen());
				Test->TestFalse(TEXT("No order with it"), Body->FindComponentByClass<UExcursionCommandComponent>()->IsAiming());
				Mode->Input_ThrowReleased();
				Mode->Input_CommandReleased();
				Mode->Input_ToolRingReleased();
				Mode->Input_AimReleased();

				const UBuildingConfig* Config = UBuildingConfig::Get();

				FActorSpawnParameters Spawn;
				Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

				Follower = World->SpawnActor<AExcursionSurvivorNPC>(Config->Survivor.LoadSynchronous(), Body->GetActorLocation() + Way * 200.0, FRotator::ZeroRotator, Spawn);
				Follower->Recruit();
				Follower->GetCharacterMovement()->DisableMovement();

				if (UAIPerceptionSystem* Senses = UAIPerceptionSystem::GetCurrent(World))
				{
					Senses->UnregisterSource(*Follower);
				}

				Enemy = World->SpawnActor<AExplorationEnemyCharacter>(Config->Guards[0].LoadSynchronous(), Body->GetActorLocation() + Way * 400.0, Way.Rotation(), Spawn);
				Enemy->GetCharacterMovement()->DisableMovement();
				break;
			}

			case 1:
				Blind(*World);

				if (Now < 0.5)
				{
					return false;
				}

				Loaded = Pistol->GetLoaded();
				Health = Enemy->GetHealth();

				// Through the follower, who is right in the line.
				Test->TestTrue(TEXT("It fires"), Pistol->FireAt(Enemy->GetActorLocation()));
				Test->TestEqual(TEXT("One less in it"), Pistol->GetLoaded(), Loaded - 1);
				Test->TestEqual(TEXT("And it counts"), Horde->GetShots(), 1);
				Test->TestTrue(TEXT("It hits who is behind them"), Enemy->GetHealth() < Health);
				Test->TestTrue(TEXT("And does nothing to them"), Follower->IsRecruited());
				Test->TestTrue(TEXT("Who was hit goes to see"), Enemy->GetBehaviorState() == EExplorationEnemyState::Investigate);

				Test->TestFalse(TEXT("Not twice at once"), Pistol->FireAt(Enemy->GetActorLocation()));
				break;

			case 2:
				Blind(*World);

				if (Now < 1.0)
				{
					return false;
				}

				// At nobody.
				Test->TestTrue(TEXT("It misses"), Pistol->FireAt(Body->GetActorLocation() - Way * 300.0 + FVector(0.0, 0.0, 500.0)));
				Test->TestEqual(TEXT("And it counts all the same"), Horde->GetShots(), 2);
				break;

			case 3:
				Blind(*World);

				Pistol->FireAt(Enemy->GetActorLocation());

				if (Enemy->GetBehaviorState() != EExplorationEnemyState::Dead && Now < 20.0)
				{
					return false;
				}

				Test->TestTrue(TEXT("Shot dead"), Enemy->GetBehaviorState() == EExplorationEnemyState::Dead);
				Test->TestTrue(TEXT("With more than the one that hit first"), Horde->GetShots() > 2);
				Test->TestTrue(TEXT("The follower is as they were"), Follower->IsRecruited());

				Test->TestTrue(TEXT("Who has just fired turns with the view"), Body->GetCharacterMovement()->bUseControllerDesiredRotation);

				Mode->SetInputSuspended(true);
				Mode->Input_DrawPressed();
				Test->TestTrue(TEXT("With a screen open nothing of it changes"), Pistol->IsDrawn());
				Mode->SetInputSuspended(false);

				Mode->Input_DrawPressed();
				Test->TestFalse(TEXT("Put away again"), Pistol->IsDrawn());
				Test->TestFalse(TEXT("And the body is as before"), Body->GetCharacterMovement()->bUseControllerDesiredRotation);
				Test->TestFalse(TEXT("And it does not fire"), Pistol->FireAt(Body->GetActorLocation() + Way * 300.0));

				// Behind a low wall on a floor of its own.
				Block(*World, Stage - FVector(0.0, 0.0, 50.0), FVector(1500.0, 1500.0, 100.0));
				Block(*World, Stage + FVector(10.0, 0.0, 55.0), FVector(20.0, 600.0, 110.0));
				Body->SetActorLocationAndRotation(Stage + FVector(-Body->GetSimpleCollisionRadius() - 5.0, 0.0, Body->GetSimpleCollisionHalfHeight() + 2.0), FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
				Body->GetController()->SetControlRotation(FRotator::ZeroRotator);
				break;

			case 4:
			{
				UExcursionCoverComponent* Cover = Body->GetCoverComponent();

				if (Now < 0.6)
				{
					return false;
				}

				if (!Test->TestTrue(TEXT("In cover"), Cover->IsInCover() || Cover->TryEnterCover(FVector::ForwardVector)))
				{
					return true;
				}

				Mode->Input_DrawPressed();
				Test->TestTrue(TEXT("It can be drawn there"), Pistol->IsDrawn());
				Test->TestFalse(TEXT("Hidden, nobody fires"), Pistol->CanFire());

				Shots = Horde->GetShots();
				Pistol->FireAt(Stage + FVector(600.0, 0.0, 150.0));
				Test->TestEqual(TEXT("Nor does it count"), Horde->GetShots(), Shots);
				break;
			}

			case 5:
				if (Now < 0.5)
				{
					return false;
				}

				Mode->Input_AimPressed();
				Test->TestTrue(TEXT("Aiming peeks"), Body->GetCoverComponent()->IsPeeking());
				break;

			default:
			{
				UExcursionCoverComponent* Cover = Body->GetCoverComponent();

				if (Now < 1.0 && !Pistol->CanFire())
				{
					return false;
				}

				const FVector Ahead = Stage + FVector(800.0, 0.0, 150.0);

				Test->TestTrue(TEXT("Peeking hides most of the body"), Cover->GetSightExposure(Ahead) < 1.0f);
				Test->TestTrue(TEXT("Peeking, it fires"), Pistol->FireAt(Ahead));
				Test->TestEqual(TEXT("And counts"), Horde->GetShots(), Shots + 1);
				Test->TestEqual(TEXT("And whoever fired is seen whole"), Cover->GetSightExposure(Ahead), 1.0f);

				Mode->Input_ThrowReleased();
				Test->TestTrue(TEXT("The throw's button leaves this peek alone"), Body->GetCoverComponent()->CanThrowFromPeek());

				Mode->Input_AimReleased();
				Test->TestFalse(TEXT("The peek is not held any more"), Pistol->CanFire());
				return true;
			}
			}

			Began = World->GetTimeSeconds();
			++Step;
			return false;
		}

	private:

		void Block(UWorld& World, const FVector& Center, const FVector& Size)
		{
			AStaticMeshActor* Box = World.SpawnActor<AStaticMeshActor>(Center, FRotator::ZeroRotator);

			Box->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
			Box->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
			Box->SetActorScale3D(Size / 100.0);
			Box->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
		}

		// Five metres with nothing in them.
		bool FindLane(UWorld& World, ACharacter& Body)
		{
			FCollisionQueryParams Params(SCENE_QUERY_STAT(PistolTest), false, &Body);

			for (TActorIterator<APawn> It(&World); It; ++It)
			{
				Params.AddIgnoredActor(*It);
			}

			for (int32 Turn = 0; Turn < 360; Turn += 15)
			{
				Way = FRotator(0.0, Turn, 0.0).Vector();

				if (!World.SweepTestByChannel(Body.GetActorLocation(), Body.GetActorLocation() + Way * 500.0, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(40.0f), Params))
				{
					return true;
				}
			}

			return false;
		}

		FVector Way = FVector::ForwardVector;
		AExcursionSurvivorNPC* Follower = nullptr;
		AExplorationEnemyCharacter* Enemy = nullptr;
		int32 Loaded = 0;
		int32 Shots = 0;
		const FVector Stage = FVector(0.0, 0.0, 6000.0);
		float Health = 0.0f;
		int32 Step = 0;
		double Began = 0.0;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneBuildingHordeRulesTest, "Nevergone.Building.Horde.Rules", EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FNevergoneBuildingHordeRulesTest::RunTest(const FString&)
{
	const UBuildingConfig* Config = UBuildingConfig::Get();

	const int32 Brought[] = { 0, 1, 2, 3, 4, INDEX_NONE, INDEX_NONE, INDEX_NONE };

	for (int32 Shots = 0; Shots < UE_ARRAY_COUNT(Brought); ++Shots)
	{
		TestEqual(FString::Printf(TEXT("Shot %d"), Shots), BuildingHorde::CountBrought(Config->Horde, Shots), Brought[Shots]);
	}

	for (const TPair<FName, FBuildingVersion>& Each : Config->Versions)
	{
		int32 Least = MAX_int32, Rooms = MAX_int32, Windows = MAX_int32;
		const int32 Seeds = 40;
		double Sum = 0.0;

		for (int32 Seed = 1; Seed <= Seeds; ++Seed)
		{
			const FBuildingPlan Plan = BuildingPlanner::Plan(*Config, { Each.Key, Seed, 4, 6 });
			const TArray<FBuildingEntry> Ways = BuildingHorde::FindEntries(Plan, Config->Horde.FromExit);

			TSet<int32> Into;

			for (const FBuildingEntry& Way : Ways)
			{
				Into.Add(Way.Room);
				TestTrue(TEXT("Into a room there is"), Plan.Rooms.IsValidIndex(Way.Room) && !Plan.Rooms[Way.Room].bShut && !Plan.Rooms[Way.Room].bRefuge);
			}

			Least = FMath::Min(Least, Ways.Num());
			Rooms = FMath::Min(Rooms, Into.Num());
			Windows = FMath::Min(Windows, Ways.FilterByPredicate([](const FBuildingEntry& Way) { return !Way.Kind.IsNone(); }).Num());
			Sum += Ways.Num();
		}

		AddInfo(FString::Printf(TEXT("%s: %.1f ways in, %d at the least (%d windows), into %d rooms at the least"), *Each.Key.ToString(), Sum / Seeds, Least, Windows, Rooms));
		// The player may be in one of them.
		TestTrue(FString::Printf(TEXT("%s has a way in from more than one room"), *Each.Key.ToString()), Rooms > 1);
	}

	return true;
}

#define NEVERGONE_HORDE_TEST(Name, Map, Command) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneBuilding##Name##Test, "Nevergone.Building." #Name, EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter) \
	bool FNevergoneBuilding##Name##Test::RunTest(const FString&) \
	{ \
		if (!NevergoneLevelTest::Open(*this, Map)) { return false; } \
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f)); \
		ADD_LATENT_AUTOMATION_COMMAND(NevergoneBuildingHorde::Command); \
		ADD_LATENT_AUTOMATION_COMMAND(NevergoneLevelTest::FLeaveLevelCommand()); \
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f)); \
		return true; \
	}

NEVERGONE_HORDE_TEST(ShotsOfThePistol, NevergoneLevelTest::Yard, FPistolCommand())
NEVERGONE_HORDE_TEST(HordeInRing, NevergoneLevelTest::Excursion, FHordeCommand(TEXT("Ring")))
NEVERGONE_HORDE_TEST(HordeInCorridor, NevergoneLevelTest::Excursion, FHordeCommand(TEXT("Corridor")))
NEVERGONE_HORDE_TEST(HordeInHall, NevergoneLevelTest::Excursion, FHordeCommand(TEXT("Hall")))
NEVERGONE_HORDE_TEST(HordeInShed, NevergoneLevelTest::Excursion, FHordeCommand(TEXT("Shed")))
NEVERGONE_HORDE_TEST(HordeInWorkshop, NevergoneLevelTest::Excursion, FHordeCommand(TEXT("Workshop")))
NEVERGONE_HORDE_TEST(HordeInHomes, NevergoneLevelTest::Excursion, FHordeCommand(TEXT("Homes")))

#undef NEVERGONE_HORDE_TEST

#endif
