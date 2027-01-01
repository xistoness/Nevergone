// Copyright Xyzto Works

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Tests/LevelTestCommands.h"

#include "Actors/ContainerActor.h"
#include "Actors/Door.h"
#include "Building/BuildingConfig.h"
#include "Building/BuildingDead.h"
#include "Building/BuildingPlanner.h"
#include "Building/BuildingSubsystem.h"
#include "Characters/ExcursionSurvivorNPC.h"
#include "Characters/ExplorationEnemyCharacter.h"
#include "ActorComponents/ExcursionCoverComponent.h"
#include "ActorComponents/ExplorationPerceptionComponent.h"
#include "ActorComponents/SaveableComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Perception/AISense_Hearing.h"
#include "Perception/AISense_Sight.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "World/DialogueSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace NevergoneBuildingWorld
{
	static const TCHAR* MapPath = TEXT("/Game/Cycle/BuildingKit/Maps/L_Building");

	// A few seeds of a version, one after the other in the same level: the world
	// agrees with each plan (Build logs an Error where it does not, and that fails
	// the test), and everything of the plan is there under its name.
	class FBuildCommand : public IAutomationLatentCommand
	{
	public:

		explicit FBuildCommand(FName InVersion) : Version(InVersion)
		{
			// More of them, by hand: -BuildingSeeds=200.
			FParse::Value(FCommandLine::Get(), TEXT("BuildingSeeds="), Last);
		}

		virtual bool Update() override
		{
			FAutomationTestBase* Test = FAutomationTestFramework::Get().GetCurrentTest();
			UWorld* World = AutomationCommon::GetAnyGameWorld();
			UBuildingSubsystem* Building = UBuildingSubsystem::Get(World);
			const UBuildingConfig* Config = UBuildingConfig::Get();

			if (!Test || !Building || !Config || !World->HasBegunPlay())
			{
				return !Test;
			}

			// A frame between two, for what was cleared to go.
			if (bClear)
			{
				Building->Clear();
				bClear = false;

				// In the game nobody is there yet when the paths are made: whoever
				// stands at the way in would be a hole in them.
				if (APlayerController* Player = World->GetFirstPlayerController(); Player && Player->GetPawn())
				{
					Player->GetPawn()->Destroy();
				}

				return Seed > Last;
			}

			const FBuildingPlan Plan = BuildingPlanner::Plan(*Config, { Version, Seed, 3 + Seed % 3, 6 });
			const FString Name = FString::Printf(TEXT("%s %d"), *Version.ToString(), Seed);

			if (Test->TestTrue(Name + TEXT(" stands"), Building->Build(Plan)))
			{
				Building->PutPeople();

				Test->TestTrue(Name + TEXT(" is the plan"), Building->GetPlan() == Plan);
				Seconds += Building->GetBuildSeconds();

				for (const FBuildingDoor& Each : Plan.Doors)
				{
					const ADoor* Door = Building->Find<ADoor>(Each.Name);

					Test->TestTrue(Name + TEXT(": ") + Each.Name.ToString(), Each.bExit ? Building->Find(Each.Name) != nullptr : Door != nullptr);

					// Bolted from the start, or not at all.
					if (Door)
					{
						Test->TestEqual(Name + TEXT(": its bolt"), Door->GetState() == EDoorState::Latched, Each.Latch != 0);
					}
				}

				for (const FBuildingContainer& Each : Plan.Containers)
				{
					Test->TestNotNull(Name + TEXT(": ") + Each.Name.ToString(), Building->Find<AContainerActor>(Each.Name));
					Test->TestTrue(Name + TEXT(": known to a save by that name"), Building->Find(Each.Name) && Building->Find(Each.Name)->FindComponentByClass<USaveableComponent>()->GetSaveIdentifier() == Each.Name);
				}

				for (const FBuildingZombie& Each : Plan.Zombies)
				{
					AExplorationEnemyCharacter* Zombie = Building->Find<AExplorationEnemyCharacter>(Each.Name);

					if (Test->TestNotNull(Name + TEXT(": ") + Each.Name.ToString(), Zombie))
					{
						Test->TestEqual(Name + TEXT(": its round"), Zombie->GetRound().Num(), Each.Round.Num());
					}
				}

				int32 Dead = 0;

				for (TActorIterator<ABuildingDead> It(World); It; ++It)
				{
					const FBox Bones = It->GetBody()->Bounds.GetBox();
					const FString Which = Name + TEXT(": ") + It->GetName();

					++Dead;

					Test->TestTrue(FString::Printf(TEXT("%s is as big as a body: %s"), *Which, *Bones.GetSize().ToCompactString()), Bones.GetSize().Size2D() > 100.0);
					Test->TestTrue(Which + TEXT(" lies on the floor"), It->GetBody()->GetBoneLocation(TEXT("mixamorig_Head")).Z - It->GetActorLocation().Z < 60.0);
					Test->TestFalse(Which + TEXT(" stops nobody"), It->GetActorEnableCollision() && It->GetBody()->IsCollisionEnabled());
				}

				Test->TestEqual(Name + TEXT(": its dead"), Dead, Plan.Marks.FilterByPredicate([](const FBuildingMark& Each) { return Each.Kind == TEXT("Dead"); }).Num());
			}

			++Seed;
			bClear = true;

			if (Seed > Last)
			{
				Test->AddInfo(FString::Printf(TEXT("%s: %.2f s to build on average, of %d"), *Version.ToString(), Seconds / Last, Last));
			}

			return false;
		}

	private:

		int32 Last = 4;

		FName Version;
		int32 Seed = 1;
		double Seconds = 0.0;

		// First of all, the one the level opened with.
		bool bClear = true;
	};

	// The walls of the kit are cover: the player takes it all along the passages.
	class FCoverCommand : public IAutomationLatentCommand
	{
	public:

		virtual bool Update() override
		{
			FAutomationTestBase* Test = FAutomationTestFramework::Get().GetCurrentTest();
			UWorld* World = AutomationCommon::GetAnyGameWorld();
			const UBuildingSubsystem* Building = UBuildingSubsystem::Get(World);

			if (!Test || !Building || !Building->IsBuilt())
			{
				return !Test;
			}

			ACharacter* Player = Cast<ACharacter>(World->GetFirstPlayerController()->GetPawn());
			UExcursionCoverComponent* Cover = Player->FindComponentByClass<UExcursionCoverComponent>();

			if (Spots.IsEmpty())
			{
				for (TActorIterator<AExplorationEnemyCharacter> It(World); It; ++It)
				{
					It->Destroy();
				}

				Cover->FindSpotsAround(Player->GetActorLocation(), 1200.0f, Spots);

				if (!Test->TestTrue(FString::Printf(TEXT("Covers from the way in: %d"), Spots.Num()), Spots.Num() >= 3))
				{
					return true;
				}
			}

			// A while on the floor at each, and then in it.
			Waited += World->GetDeltaSeconds();

			if (bThere)
			{
				if (Waited < 0.3)
				{
					return false;
				}

				Test->TestTrue(FString::Printf(TEXT("Takes cover at %s towards %s"), *Spots[Next].Stand.ToCompactString(), *Spots[Next].Toward.ToCompactString()), Cover->TryEnterCover(Spots[Next].Toward, 80.0f));
				Test->TestTrue(FString::Printf(TEXT("In cover at %s"), *Spots[Next].Stand.ToCompactString()), Cover->IsInCover());
				Cover->ExitCover(ECoverExitReason::Forced);

				bThere = false;
				return ++Next == FMath::Min(Spots.Num(), 8);
			}

			Player->TeleportTo(Spots[Next].Stand + FVector(0.0, 0.0, Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 4.0), Spots[Next].Toward.Rotation());

			Waited = 0.0;
			bThere = true;
			return false;
		}

	private:

		TArray<FCoverSpot> Spots;
		int32 Next = 0;
		bool bThere = false;
		double Waited = 0.0;
	};

	// The doors of the building the level opened with. Each, opened from one side
	// and from the other, still has a way through once its leaf is at rest. Then a
	// zombie on its round and a follower with orders cross one there and back.
	class FDoorsCommand : public IAutomationLatentCommand
	{
	public:

		virtual bool Update() override
		{
			FAutomationTestBase* Test = FAutomationTestFramework::Get().GetCurrentTest();
			UWorld* World = AutomationCommon::GetAnyGameWorld();
			const UBuildingSubsystem* Building = UBuildingSubsystem::Get(World);

			if (!Test || !Building || !Building->IsBuilt())
			{
				return !Test;
			}

			Waited += World->GetDeltaSeconds();

			ACharacter* Player = Cast<ACharacter>(World->GetFirstPlayerController()->GetPawn());

			if (Doors.IsEmpty())
			{
				for (const FBuildingDoor& Each : Building->GetPlan().Doors)
				{
					if (ADoor* Door = Each.bExit || Each.Latch ? nullptr : Building->Find<ADoor>(Each.Name))
					{
						Doors.Add(Door);
					}
				}

				if (!Test->TestTrue(TEXT("Doors to go through"), Doors.Num() >= 2))
				{
					return true;
				}

				Home = Player->GetActorLocation();

				// Nobody to be hunted, nor in the way of a leaf.
				for (TActorIterator<AExplorationEnemyCharacter> It(World); It; ++It)
				{
					if (!Zombie && !It->GetRound().IsEmpty())
					{
						Zombie = *It;
						Blind(*Zombie);
					}
					else
					{
						It->Destroy();
					}
				}

				for (TActorIterator<AExcursionSurvivorNPC> It(World); It && !Follower; ++It)
				{
					Follower = *It;
				}

				if (!Test->TestNotNull(TEXT("A zombie on its rounds"), Zombie) || !Test->TestNotNull(TEXT("A survivor"), Follower))
				{
					return true;
				}

				CheckWays(*Test, TEXT("closed"));
				OpenAll(*Player, 1.0);
				return false;
			}

			switch (Step)
			{
			case 0:
			case 1:

				if (Waited < 2.0)
				{
					return false;
				}

				CheckWays(*Test, Step == 0 ? TEXT("opened from the front") : TEXT("opened from behind"));

				for (ADoor* Door : Doors)
				{
					Test->TestTrue(Door->GetName() + TEXT(" closes"), Door->TryClose(nullptr));
				}

				Waited = 0.0;
				Step += 2;
				return false;

			case 2:

				if (Waited < 2.0)
				{
					return false;
				}

				OpenAll(*Player, -1.0);
				Step = 1;
				return false;

			case 3:

				if (Waited < 2.0)
				{
					return false;
				}

				// Not on with the round it had.
				Zombie->GetController()->StopMovement();
				Put(*Zombie, Side(*Doors[0], 1.0));
				Zombie->SetRound({ { Side(*Doors[0], -1.0), 0.2f }, { Side(*Doors[0], 1.0), 0.2f } });

				Put(*Follower, Side(*Doors[1], 1.0));
				Follower->Recruit();
				Send(-1.0);

				Waited = 0.0;
				++Step;
				return false;

			default:

				Follow(*Zombie, *Doors[0], ZombieAt, ZombieCrossed);
				Follow(*Follower, *Doors[1], FollowerAt, FollowerCrossed);

				if (ZombieCrossed + FollowerCrossed > Told)
				{
					Told = ZombieCrossed + FollowerCrossed;
					Test->AddInfo(FString::Printf(TEXT("%.1f s: the zombie went through %d times, the follower %d"), Waited, ZombieCrossed, FollowerCrossed));
				}

				if (FollowerCrossed == 1 && !bSentBack && Follower->GetSurvivorState() != EExcursionSurvivorState::Ordered)
				{
					bSentBack = true;
					Send(1.0);
				}

				if (ZombieCrossed < 2 || FollowerCrossed < 2)
				{
					if (Waited < 40.0)
					{
						return false;
					}

					Test->AddError(FString::Printf(TEXT("Times through a door in %.0f s: the zombie %d (at %s of %s), the follower %d (at %s of %s)"), Waited,
						ZombieCrossed, *Doors[0]->GetActorTransform().InverseTransformPosition(Zombie->GetActorLocation()).ToCompactString(), *Doors[0]->GetName(),
						FollowerCrossed, *Doors[1]->GetActorTransform().InverseTransformPosition(Follower->GetActorLocation()).ToCompactString(), *Doors[1]->GetName()));
				}

				return true;
			}
		}

	private:

		static FVector Side(const ADoor& Door, double Which)
		{
			return Door.GetActorLocation() + Door.GetActorForwardVector() * (Which * 130.0);
		}

		static void Put(ACharacter& Body, const FVector& At)
		{
			Body.TeleportTo(At + FVector(0.0, 0.0, Body.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 4.0), Body.GetActorRotation());
		}

		static void Blind(const AExplorationEnemyCharacter& Enemy)
		{
			if (UExplorationPerceptionComponent* Senses = Enemy.GetController() ? Enemy.GetController()->FindComponentByClass<UExplorationPerceptionComponent>() : nullptr)
			{
				Senses->SetSenseEnabled(UAISense_Sight::StaticClass(), false);
				Senses->SetSenseEnabled(UAISense_Hearing::StaticClass(), false);
				Senses->SetComponentTickEnabled(false);
			}
		}

		// A door opens away from whoever opens it.
		void OpenAll(ACharacter& Player, double Which)
		{
			for (ADoor* Door : Doors)
			{
				Put(Player, Side(*Door, Which));
				Door->TryOpen(&Player);
			}

			Player.TeleportTo(Home, Player.GetActorRotation());

			Waited = 0.0;
		}

		void CheckWays(FAutomationTestBase& Test, const TCHAR* When) const
		{
			for (const ADoor* Door : Doors)
			{
				for (const double Which : { 1.0, -1.0 })
				{
					// A little off the middle of the door: when the edge of two polygons runs
					// along it, a way right on that edge goes to the end of it and back.
					const FVector Aside = Door->GetActorRightVector() * 7.0;
					const UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(Door->GetWorld(), Side(*Door, Which) + Aside, Side(*Door, -Which) + Aside);

					FString Way;

					for (const FVector& Each : Path ? Path->PathPoints : TArray<FVector>())
					{
						Way += TEXT(" ") + Door->GetActorTransform().InverseTransformPosition(Each).ToCompactString();
					}

					// Not another way round, through another door.
					Test.TestTrue(FString::Printf(TEXT("%s, %s, side %+.0f: a way through (by%s)"), *Door->GetName(), When, Which, *Way),
						Path && Path->IsValid() && !Path->IsPartial() && Path->GetPathLength() < 450.0);
				}
			}
		}

		void Send(double Which) const
		{
			FFollowerOrder Order;
			Order.Location = Side(*Doors[1], Which);

			Follower->GiveOrder(Order);
		}

		static void Follow(const ACharacter& Body, const ADoor& Door, double& Before, int32& Crossed)
		{
			const FVector At = Door.GetActorTransform().InverseTransformPosition(Body.GetActorLocation());

			// Well past it, and in front of it: not another way round.
			if (FMath::Abs(At.X) < 40.0 || FMath::Abs(At.X) > 200.0 || FMath::Abs(At.Y) > 150.0)
			{
				return;
			}

			Crossed += Before * At.X < 0.0 ? 1 : 0;
			Before = At.X;
		}

		TArray<ADoor*> Doors;
		AExplorationEnemyCharacter* Zombie = nullptr;
		AExcursionSurvivorNPC* Follower = nullptr;

		FVector Home = FVector::ZeroVector;

		int32 Step = 0;
		double Waited = 0.0;

		double ZombieAt = 0.0, FollowerAt = 0.0;
		int32 ZombieCrossed = 0, FollowerCrossed = 0, Told = 0;
		bool bSentBack = false;
	};

	// Whoever is to be found waits crouched, comes to the player and speaks first.
	// Recruited and stopped in a doorway, it gives way to a player who walks at
	// it: from both sides, and with a wall behind it too.
	class FCompanyCommand : public IAutomationLatentCommand
	{
	public:

		virtual bool Update() override
		{
			FAutomationTestBase* Test = FAutomationTestFramework::Get().GetCurrentTest();
			UWorld* World = AutomationCommon::GetAnyGameWorld();
			const UBuildingSubsystem* Building = UBuildingSubsystem::Get(World);

			if (!Test || !Building || !Building->IsBuilt())
			{
				return !Test;
			}

			Waited += World->GetDeltaSeconds();

			ACharacter* Player = Cast<ACharacter>(World->GetFirstPlayerController()->GetPawn());
			UDialogueSubsystem* Dialogue = World->GetGameInstance()->GetSubsystem<UDialogueSubsystem>();

			const auto Next = [this]()
			{
				++Step;
				Waited = 0.0;
				return false;
			};

			switch (Step)
			{
			case 0:

				for (TActorIterator<AExplorationEnemyCharacter> It(World); It; ++It)
				{
					It->Destroy();
				}

				for (TActorIterator<AExcursionSurvivorNPC> It(World); It && !Survivor; ++It)
				{
					Survivor = *It;
				}

				if (!Test->TestNotNull(TEXT("A survivor"), Survivor))
				{
					return true;
				}

				Hid = Survivor->GetActorLocation();

				return Next();

			case 1:
			{
				if (Waited < 1.5)
				{
					return false;
				}

				Test->TestTrue(TEXT("Hides crouched"), Survivor->bIsCrouched);
				Test->TestTrue(TEXT("Does not leave by itself"), FVector::Dist2D(Hid, Survivor->GetActorLocation()) < 30.0 && !Dialogue->IsDialogueActive());

				// In front of it, in the open, a few steps away.
				const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
				const FBuildingPlan& Plan = Building->GetPlan();
				const int32 Room = Plan.FindRoom(FVector2f(FVector2D(Hid)));

				double Best = 0.0;
				FVector Place = Hid;

				for (int32 Turn = 0; Turn < 360; Turn += 15)
				{
					for (const double Far : { 250.0, 320.0, 400.0 })
					{
						const FVector At = Hid + FRotator(0.0, Turn, 0.0).Vector() * Far;
						FNavLocation On;

						if (Far > Best && Plan.FindRoom(FVector2f(FVector2D(At))) == Room && Nav->ProjectPointToNavigation(At, On, FVector(20.0, 20.0, 150.0))
							&& !World->LineTraceTestByChannel(On.Location + FVector(0.0, 0.0, 150.0), FVector(Hid.X, Hid.Y, On.Location.Z + 150.0), ECC_Visibility, FCollisionQueryParams(NAME_None, false, Survivor)))
						{
							Best = Far;
							Place = On.Location;
						}
					}
				}

				Test->TestTrue(TEXT("Somewhere to be seen from"), Best > 0.0);
				Put(*Player, Place);
				return Next();
			}

			case 2:

				if (!Dialogue->IsDialogueActive() && Waited < 8.0)
				{
					return false;
				}

				Test->TestTrue(TEXT("Comes to the player and speaks first"), Dialogue->IsDialogueActive());
				Test->TestTrue(TEXT("From near"), FVector::Dist2D(Player->GetActorLocation(), Survivor->GetActorLocation()) < 260.0);
				Test->AddInfo(FString::Printf(TEXT("%s after %.1f s, %.0f cm from the player and %.0f cm from where it hid, at %s; the player at %s"),
					Dialogue->IsDialogueActive() ? TEXT("Spoke") : TEXT("Silent"), Waited,
					FVector::Dist2D(Player->GetActorLocation(), Survivor->GetActorLocation()), FVector::Dist2D(Hid, Survivor->GetActorLocation()),
					*Survivor->GetActorLocation().ToCompactString(), *Player->GetActorLocation().ToCompactString()));

				return Next();

			case 3:

				if (Waited < 1.0)
				{
					return false;
				}

				Dialogue->EndDialogue();
				return Next();

			case 4:

				if (Waited < 2.0)
				{
					return false;
				}

				Test->TestFalse(TEXT("Does not speak over and over"), Dialogue->IsDialogueActive());

				for (const FBuildingDoor& Each : Building->GetPlan().Doors)
				{
					ADoor* Door = Each.bExit || Each.Latch || Each.bLocked ? nullptr : Building->Find<ADoor>(Each.Name);

					if (Door && Doors.Num() < 3)
					{
						Put(*Player, Side(*Door, 1.0));
						Door->TryOpen(Player);
						Doors.Add(Door);
					}
				}

				if (!Test->TestTrue(TEXT("Doors to stand in"), !Doors.IsEmpty()))
				{
					return true;
				}

				Survivor->Recruit();
				return Next();

			case 5:

				// The player on one side, the other one in the doorway.
				if (Waited < 1.5)
				{
					return false;
				}

				Put(*Player, Side(*Doors[Crossing / 2], Way() * 1.3));
				Put(*Survivor, Doors[Crossing / 2]->GetActorLocation());
				Survivor->FollowAgain();
				Survivor->ToggleFollow();
				return Next();

			case 6:
			{
				const ADoor& Door = *Doors[Crossing / 2];

				if (Waited < 0.4)
				{
					return false;
				}

				Player->AddMovementInput(Door.GetActorForwardVector() * -Way());

				const double Past = Door.GetActorTransform().InverseTransformPosition(Player->GetActorLocation()).X * -Way();

				if (Past < 90.0 && Waited < 5.0)
				{
					return false;
				}

				Test->TestTrue(FString::Printf(TEXT("%s, side %+.0f: the player gets through a doorway somebody stood in"), *Door.GetName(), Way()), Past >= 90.0);
				Test->TestTrue(TEXT("And is not left inside anybody"), FVector::Dist2D(Player->GetActorLocation(), Survivor->GetActorLocation()) > 30.0);
				Test->AddInfo(FString::Printf(TEXT("%s, side %+.0f: %.0f cm past it in %.1f s"), *Door.GetName(), Way(), Past, Waited));

				if (++Crossing == Doors.Num() * 2)
				{
					// In front of a shut one, with the player after that door.
					Crossing = 0;
					Test->TestTrue(TEXT("Shut again"), Doors[0]->TryClose(nullptr));
					Step = 7;
					Waited = 0.0;
					return false;
				}

				Step = 5;
				Waited = 0.0;
				return false;
			}

			case 7:

				if (Waited < 1.5)
				{
					return false;
				}

				Put(*Player, Doors[0]->GetActorLocation() + Doors[0]->GetActorForwardVector() * 190.0);
				Put(*Survivor, Doors[0]->GetActorLocation() + Doors[0]->GetActorForwardVector() * 55.0);
				return Next();

			case 8:
			{
				if (Waited < 0.4)
				{
					return false;
				}

				Player->AddMovementInput(-Doors[0]->GetActorForwardVector());

				const double Far = Doors[0]->GetActorTransform().InverseTransformPosition(Player->GetActorLocation()).X;

				if (Far > 65.0 && Waited < 4.0)
				{
					return false;
				}

				Test->TestTrue(TEXT("The player gets to a shut door somebody stood at"), Far <= 65.0);
				Test->TestTrue(TEXT("Who stepped aside, and is not walked through"), FVector::Dist2D(Player->GetActorLocation(), Survivor->GetActorLocation()) > 55.0);
				Test->AddInfo(FString::Printf(TEXT("%.0f cm from the shut door in %.1f s, %.0f cm from the follower"), Far, Waited, FVector::Dist2D(Player->GetActorLocation(), Survivor->GetActorLocation())));
				return true;
			}

			default:

				return true;
			}
		}

	private:

		double Way() const { return Crossing % 2 == 0 ? 1.0 : -1.0; }

		static FVector Side(const ADoor& Door, double Which)
		{
			return Door.GetActorLocation() + Door.GetActorForwardVector() * (Which * 130.0);
		}

		static void Put(ACharacter& Body, const FVector& Floor)
		{
			Body.SetActorLocation(Floor + FVector(0.0, 0.0, Body.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3.0), false, nullptr, ETeleportType::ResetPhysics);
			Body.GetCharacterMovement()->StopMovementImmediately();
		}

		AExcursionSurvivorNPC* Survivor = nullptr;
		TArray<ADoor*> Doors;

		FVector Hid = FVector::ZeroVector;

		int32 Step = 0, Crossing = 0;
		double Waited = 0.0;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneBuildingCompanyTest, "Nevergone.Building.Company", EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneBuildingCompanyTest::RunTest(const FString&)
{
	if (!AutomationOpenMap(NevergoneBuildingWorld::MapPath, true))
	{
		AddError(TEXT("Could not open the building"));
		return false;
	}

	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(NevergoneBuildingWorld::FCompanyCommand());
	ADD_LATENT_AUTOMATION_COMMAND(NevergoneLevelTest::FLeaveLevelCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneBuildingDoorsTest, "Nevergone.Building.Doors", EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneBuildingDoorsTest::RunTest(const FString&)
{
	if (!AutomationOpenMap(NevergoneBuildingWorld::MapPath, true))
	{
		AddError(TEXT("Could not open the building"));
		return false;
	}

	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(NevergoneBuildingWorld::FDoorsCommand());
	ADD_LATENT_AUTOMATION_COMMAND(NevergoneLevelTest::FLeaveLevelCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneBuildingCoverTest, "Nevergone.Building.Cover", EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneBuildingCoverTest::RunTest(const FString&)
{
	if (!AutomationOpenMap(NevergoneBuildingWorld::MapPath, true))
	{
		AddError(TEXT("Could not open the building"));
		return false;
	}

	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(NevergoneBuildingWorld::FCoverCommand());
	ADD_LATENT_AUTOMATION_COMMAND(NevergoneLevelTest::FLeaveLevelCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));

	return true;
}

#define NEVERGONE_BUILDING_WORLD_TEST(Version) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneBuildingWorld##Version##Test, "Nevergone.Building.World." #Version, EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter) \
	bool FNevergoneBuildingWorld##Version##Test::RunTest(const FString&) \
	{ \
		if (!AutomationOpenMap(NevergoneBuildingWorld::MapPath, true)) \
		{ \
			AddError(TEXT("Could not open the building")); \
			return false; \
		} \
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f)); \
		ADD_LATENT_AUTOMATION_COMMAND(NevergoneBuildingWorld::FBuildCommand(TEXT(#Version))); \
		ADD_LATENT_AUTOMATION_COMMAND(NevergoneLevelTest::FLeaveLevelCommand()); \
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f)); \
		return true; \
	}

NEVERGONE_BUILDING_WORLD_TEST(Ring)
NEVERGONE_BUILDING_WORLD_TEST(Corridor)
NEVERGONE_BUILDING_WORLD_TEST(Hall)
NEVERGONE_BUILDING_WORLD_TEST(Shed)
NEVERGONE_BUILDING_WORLD_TEST(Workshop)
NEVERGONE_BUILDING_WORLD_TEST(Homes)

#undef NEVERGONE_BUILDING_WORLD_TEST

#endif
