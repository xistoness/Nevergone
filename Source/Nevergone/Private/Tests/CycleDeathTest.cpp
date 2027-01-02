// Copyright Xyzto Works

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Tests/LevelTestCommands.h"

#include "Actors/ContainerActor.h"
#include "Actors/Door.h"
#include "Actors/ExcursionDevice.h"
#include "Actors/KnockableProp.h"
#include "Building/BuildingBody.h"
#include "Building/BuildingConfig.h"
#include "Building/BuildingLeft.h"
#include "Building/BuildingRubble.h"
#include "Building/BuildingSubsystem.h"
#include "Characters/CharacterBase.h"
#include "Characters/ExplorationEnemyCharacter.h"
#include "Characters/PlayerControllers/ExplorationEnemyController.h"
#include "Characters/PlayerControllers/ExplorationPlayerController.h"
#include "Cycle/CycleConfig.h"
#include "Cycle/CycleMenu.h"
#include "Cycle/CyclePlaceSubsystem.h"
#include "Cycle/CyclePlayerController.h"
#include "Cycle/CycleShelterGameMode.h"
#include "Cycle/CycleSubsystem.h"
#include "Data/ItemDefinition.h"
#include "Interface/MenuHostComponent.h"
#include "Level/WorldItemActor.h"
#include "World/ExcursionEncounterSubsystem.h"
#include "World/ExcursionSubsystem.h"
#include "World/InventorySubsystem.h"

#include "Components/SkeletalMeshComponent.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace NevergoneCycleDeath
{
	static const TCHAR* const Slot = TEXT("Automation_CycleDeath_Test");
	const FName Pharmacy = TEXT("Pharmacy");
	const FName Shotgun = TEXT("Shotgun");

	// Somebody touches everything in a building and dies in it. Somebody else goes
	// there the next day, and finds it as it was left, and them.
	class FDieAndReturnCommand : public IAutomationLatentCommand
	{
	public:

		virtual bool Update() override
		{
			Test = FAutomationTestFramework::Get().GetCurrentTest();
			World = AutomationCommon::GetAnyGameWorld();

			UCycleSubsystem* Cycle = UCycleSubsystem::Get(World);

			if (!Test || !Cycle)
			{
				return false;
			}

			if (FPlatformTime::Seconds() - Start > 60.0)
			{
				Test->AddError(FString::Printf(TEXT("Stuck at step %d"), Step));
				Cycle->DeleteAll();
				return true;
			}

			switch (Step)
			{
			case 0:
				Cycle->SetSlots(Slot);
				Cycle->DeleteAll();
				Cycle->StartNew();

				Name = Cycle->GetState().Group[0].Name;
				First = Cycle->GetState().Group[0].Id;
				Second = Cycle->GetState().Group[1].Id;
				Shotguns = Cycle->GetState().Weapons.Get(Shotgun);

				Cycle->Send(First, Pharmacy);
				Test->TestTrue(TEXT("Packs a safeguard"), Cycle->Pack(CycleItems::Safeguard));
				Cycle->StartDay();
				Cycle->Travel();
				return Next();

			case 1:
				if (!IsOutside())
				{
					return false;
				}

				Touch();
				return Next();

			case 2:
				// The leaf, the prop and the ceiling settle.
				if (World->GetTimeSeconds() < 5.0)
				{
					return false;
				}

				Die(*Cycle);
				return Next();

			case 3:
			{
				ACycleShelterGameMode* Mode = World->GetAuthGameMode<ACycleShelterGameMode>();
				ACyclePlayerController* Player = Cast<ACyclePlayerController>(World->GetFirstPlayerController());

				if (!Mode || !Player || !Player->GetMenu() || World->GetTimeSeconds() < 1.0)
				{
					return false;
				}

				Player->GetMenu()->Use();

				// Another one, who went without the player: nobody saw where, and what
				// they took is still in the crates.
				FCycleBuilding& Kept = const_cast<FCycleState&>(Cycle->GetState()).OpenBuilding(Pharmacy);
				FCycleBody& Other = Kept.Bodies.AddDefaulted_GetRef();
				Other.Survivor = 99;
				Other.Name = TEXT("Ida");
				Other.Look = 1;
				Other.Items.Add(CycleItems::Medicine, 1);
				Kept.Due.Add(CycleItems::Medicine, 1);

				// As in a campaign from when what is thrown was taken home.
				const FName Bottle = UCycleConfig::Get()->GetItemId(GetBottle());
				Other.Items.Add(Bottle, 2);
				const_cast<FCycleState&>(Cycle->GetState()).Stock.Add(Bottle, 3);

				Cycle->StartNight();

				FCycleNightResult Night;
				Night.AmmoLeft = { { CycleItems::Shells, 5 } };
				Cycle->FinishNight(Night);

				Test->TestTrue(TEXT("Somebody may go there again"), Cycle->Send(Second, Pharmacy));
				Cycle->StartDay();

				// Quit and back: nothing of it is lost.
				Cycle->Leave();
				Test->TestTrue(TEXT("The campaign goes on"), Cycle->Continue());
				Test->TestEqual(TEXT("No bottle in the depot"), Cycle->GetState().Stock.Get(UCycleConfig::Get()->GetItemId(GetBottle())), 0);
				Cycle->Travel();
				return Next();
			}

			case 4:
				if (!IsOutside())
				{
					return false;
				}

				CheckBuilding();
				CheckBodies(*Cycle);

				Cycle->DeleteAll();
				return true;

			default:
				return true;
			}
		}

	private:

		bool Next()
		{
			++Step;
			Start = FPlatformTime::Seconds();
			return false;
		}

		bool IsOutside() const
		{
			const APlayerController* Player = World->GetFirstPlayerController();
			const UCyclePlaceSubsystem* Place = World->GetSubsystem<UCyclePlaceSubsystem>();

			return World->GetMapName().EndsWith(TEXT("L_Building")) && World->GetTimeSeconds() > 0.3 && Place && Place->IsReady() && Player && Cast<ACharacterBase>(Player->GetPawn());
		}

		static UItemDefinition* GetBottle()
		{
			return UBuildingConfig::Get()->Loose.FindChecked(TEXT("Bottle")).Item.LoadSynchronous();
		}

		static FCycleStock ReadItems(const TArray<FInventoryEntry>& Entries)
		{
			FCycleStock Stock;

			for (const FInventoryEntry& Entry : Entries)
			{
				Stock.Add(UCycleConfig::Get()->GetItemId(Entry.Definition.LoadSynchronous()), Entry.Quantity, Entry.Wear);
			}

			return Stock;
		}

		FCycleStock ReadCrates() const
		{
			FCycleStock All;

			for (const FBuildingContainer& Each : UBuildingSubsystem::Get(World)->GetPlan().Containers)
			{
				All.AddAll(ReadItems(UBuildingSubsystem::Get(World)->Find<AContainerActor>(Each.Name)->GetItemEntries()));
			}

			return All;
		}

		void Touch()
		{
			UBuildingSubsystem* Building = UBuildingSubsystem::Get(World);
			const FBuildingPlan& Plan = Building->GetPlan();
			ACharacterBase* Body = Cast<ACharacterBase>(World->GetFirstPlayerController()->GetPawn());

			// One of the things out to be taken, taken: it is not to come back.
			TArray<AWorldItemActor*> Out;

			for (TActorIterator<AWorldItemActor> It(World); It; ++It)
			{
				Out.Add(*It);
			}

			Test->TestTrue(TEXT("Things to take"), Out.Num() >= 6);

			// Not a key: that one, taken and never used, is back where it was.
			AWorldItemActor* const* Thing = Out.FindByPredicate([](const AWorldItemActor* Each) { return !Each->GetItemDefinition()->bIsKeyItem; });
			AWorldItemActor* const* Key = Out.FindByPredicate([](const AWorldItemActor* Each) { return Each->GetItemDefinition()->bIsKeyItem; });

			if (Thing)
			{
				IInteractable::Execute_Interact(*Thing, Body);
				Test->TestFalse(TEXT("One of them taken"), IsValid(*Thing));
			}

			if (Key)
			{
				IInteractable::Execute_Interact(*Key, Body);
				Test->TestFalse(TEXT("And the key of the locked room"), IsValid(*Key));
				Test->AddInfo(TEXT("With the key of a locked room taken"));
				bKeyTaken = true;
			}

			StillOut = Out.Num() - 1;

			// Nobody walks about while it is touched.
			TArray<AExplorationEnemyCharacter*> Zombies;

			for (TActorIterator<AExplorationEnemyCharacter> It(World); It; ++It)
			{
				Zombies.Add(*It);
				It->CustomTimeDilation = 0.0f;
			}

			Test->TestTrue(TEXT("Zombies enough"), Zombies.Num() >= 3);

			// One open, one broken down.
			for (const FBuildingDoor& Each : Plan.Doors)
			{
				if (ADoor* Door = Building->Find<ADoor>(Each.Name))
				{
					if (Opened.IsNone() && Door->GetState() == EDoorState::Closed && Door->TryOpen(Body))
					{
						Opened = Each.Name;
					}
					else if (Broken.IsNone() && Door->TryBreak(Zombies[0]))
					{
						Broken = Each.Name;
					}
				}
			}

			Test->TestFalse(TEXT("A door was opened"), Opened.IsNone());

			for (int32 Index = 0; Index < Plan.Marks.Num(); ++Index)
			{
				const FName Mark = UBuildingSubsystem::GetMarkName(Plan, Index);

				if (AKnockableProp* Prop = Building->Find<AKnockableProp>(Mark); Prop && Knocked.IsNone())
				{
					Prop->KnockByRunner(Body, 600.0f);
					Knocked = Mark;
				}
				else if (AExcursionDevice* Device = Building->Find<AExcursionDevice>(Mark))
				{
					Device->SetOn(true, Body);
					Running = Mark;
				}
			}

			for (int32 Index = 0; Index < Plan.Collapses.Num() && Fallen == INDEX_NONE; ++Index)
			{
				Building->FindCollapse(Index)->Fall(false);
				Fallen = Index;
			}

			// One lock opened, and something taken: on them when they die.
			for (const FBuildingContainer& Each : Plan.Containers)
			{
				AContainerActor* Container = Building->Find<AContainerActor>(Each.Name);

				if (Container->GetLock() > 0 && Unlocked.IsNone())
				{
					Container->Lock(0, 0, nullptr, nullptr, nullptr);
					Unlocked = Each.Name;
				}
				else if (Container->GetLock() > 0)
				{
					Locked = Each.Name;
				}

				for (const FInventoryEntry& Entry : TArray<FInventoryEntry>(Container->GetItemEntries()))
				{
					TArray<int32> Wear;
					UItemDefinition* Item = Entry.Definition.LoadSynchronous();

					if (Collected.IsNone() && UCycleConfig::Get()->GetItemId(Item) == CycleItems::Medicine && Container->ProvideTransfer(Item, 1, Wear) == EInventoryResult::Success)
					{
						Test->TestTrue(TEXT("Taken"), World->GetGameInstance()->GetSubsystem<UInventorySubsystem>()->AddItem(Item, 1) == EInventoryResult::Success);
						Collected = CycleItems::Medicine;
					}
				}
			}

			Test->TestFalse(TEXT("Something was taken"), Collected.IsNone());
		}

		void Die(UCycleSubsystem& Cycle)
		{
			APawn* Body = World->GetFirstPlayerController()->GetPawn();

			const UBuildingSubsystem* Building = UBuildingSubsystem::Get(World);
			const FBuildingPlan& Plan = Building->GetPlan();

			TArray<AExplorationEnemyCharacter*> Zombies;

			for (const FBuildingZombie& Each : Plan.Zombies)
			{
				Zombies.Add(Building->Find<AExplorationEnemyCharacter>(Each.Name));
			}

			// Only now, for none to catch them first. Somewhere else, all of them: one dead, one by the way in.
			const FBuildingContainer* Far = &Plan.Containers[0];

			for (const FBuildingContainer& Each : Plan.Containers)
			{
				Far = Each.Stand.Size2D() > Far->Stand.Size2D() ? &Each : Far;
			}

			const auto Stand = [](APawn& Pawn, const FVector& Floor) { Pawn.TeleportTo(Floor + FVector(0.0, 0.0, Pawn.GetSimpleCollisionHalfHeight() + 4.0), FRotator(0.0, 70.0, 0.0), false, true); };

			Stand(*Zombies[0], FVector(Far->Stand));
			Moved = Zombies[0]->GetFName();

			CastChecked<AExplorationEnemyController>(Zombies[1]->GetController())->Kill();
			Killed = Zombies[1]->GetFName();

			Stand(*Zombies[2], FVector(Plan.Start) + FVector(150.0, 0.0, 0.0));
			AtTheDoor = Zombies[2]->GetFName();

			UItemDefinition* Loose = UCycleConfig::Get()->FindItem(CycleItems::Safeguard);
			World->GetGameInstance()->GetSubsystem<UInventorySubsystem>()->SpawnWorldItem(Loose, FVector(Far->Stand) + FVector(0.0, 0.0, 20.0), FRotator::ZeroRotator, 2);

			Stand(*Body, FVector(Plan.FindMain()->Stand));

			DiedAt = Body->GetNavAgentLocation();
			UInventorySubsystem* Inventory = World->GetGameInstance()->GetSubsystem<UInventorySubsystem>();
			Test->TestTrue(TEXT("With a bottle on them"), Inventory->AddItem(GetBottle(), 1) == EInventoryResult::Success);

			// What is thrown is never brought to anybody, not by a body either.
			TArray<FInventoryEntry> Kept = Inventory->GetInventory();
			Kept.RemoveAll([](const FInventoryEntry& Each) { return Each.Definition.LoadSynchronous()->IsThrowable(); });

			Carried = ReadItems(Kept);
			Crates = ReadCrates();
			Left = FBuildingLeft::Read(*World, Was);

			World->GetSubsystem<UExcursionEncounterSubsystem>()->OnCaptureResolved.Broadcast(Cast<ACharacter>(Body), nullptr, EExcursionCaptureOutcome::Killed);

			Test->TestTrue(TEXT("Dead"), UExcursionSubsystem::Get(World)->GetResult().Condition == EExcursionSurvivorCondition::Dead && !Cycle.GetState().Find(First));
			Test->TestTrue(TEXT("The place is not over"), !CycleRules::IsVisited(Cycle.GetState(), Pharmacy) && Cycle.GetState().HasBody(Pharmacy));

			CastChecked<AExplorationPlayerController>(World->GetFirstPlayerController())->GetHost()->GetMenu()->Use();
		}

		void CheckBuilding()
		{
			const UBuildingSubsystem* Building = UBuildingSubsystem::Get(World);
			const FBuildingPlan& Now = Building->GetPlan();

			Test->TestTrue(TEXT("The same building"), Now.DrawnSeed == Was.DrawnSeed && Now.Pieces == Was.Pieces && Now.Zombies == Was.Zombies);

			for (const FBuildingLeftDoor& Each : Left.Doors)
			{
				const ADoor* Door = Building->Find<ADoor>(Each.Name);

				Test->TestTrue(Each.Name.ToString() + TEXT(" is as it was"), Door && Door->GetState() == Each.State && FMath::IsNearlyEqual(Door->GetSwing(), Each.Swing, 0.1f));
			}

			Test->TestTrue(TEXT("Open"), Building->Find<ADoor>(Opened)->GetState() == EDoorState::Open);
			Test->TestTrue(TEXT("And broken"), Broken.IsNone() || Building->Find<ADoor>(Broken)->GetState() == EDoorState::Broken);

			if (!Knocked.IsNone())
			{
				Test->TestTrue(TEXT("What fell is where it fell"), Left.Props.Num() == 1 && Building->Find(Knocked)->GetActorTransform().Equals(Left.Props[0].Where, 1.0));
			}

			if (!Running.IsNone())
			{
				Test->TestTrue(TEXT("What was running runs"), Building->Find<AExcursionDevice>(Running)->IsOn());
			}

			if (Fallen != INDEX_NONE)
			{
				Test->TestTrue(TEXT("The passage is closed"), Building->FindCollapse(Fallen)->HasFallen());
			}

			Test->TestEqual(TEXT("The lock somebody opened"), Building->Find<AContainerActor>(Unlocked)->GetLock(), 0);
			Test->TestTrue(TEXT("The other one"), Locked.IsNone() || Building->Find<AContainerActor>(Locked)->GetLock() > 0);

			// But for the one taken by who went without the player.
			const FCycleStock Here = ReadCrates();

			for (const FCycleItem& Item : Crates.Items)
			{
				Test->TestEqual(TEXT("In the crates, of ") + Item.Id.ToString(), Here.Get(Item.Id), Item.Count - (Item.Id == CycleItems::Medicine ? 1 : 0));
			}

			int32 Loose = 0;
			int32 Out = 0;

			for (TActorIterator<AWorldItemActor> It(World); It; ++It)
			{
				Loose += It->GetWear() == 2 ? 1 : 0;
				++Out;
			}

			Test->TestEqual(TEXT("What was dropped is on the floor"), Loose, 1);
			Test->TestEqual(TEXT("And what was not taken, once each"), Out, StillOut + 1);

			const auto Seen = [&](FName Zombie) { return Building->Find<AExplorationEnemyCharacter>(Zombie); };
			const auto Planned = [&](FName Zombie) { return Was.Zombies.FindByPredicate([Zombie](const FBuildingZombie& Each) { return Each.Name == Zombie; }); };

			const AExplorationEnemyCharacter* Corpse = Seen(Killed);

			Test->TestTrue(TEXT("The dead one is dead"), Corpse && !Corpse->GetController() && Corpse->GetBehaviorState() == EExplorationEnemyState::Dead);
			Test->TestTrue(TEXT("The others are calm"), Seen(Moved)->GetController() && Seen(Moved)->GetBehaviorState() == EExplorationEnemyState::Patrol);
			Test->TestTrue(FString::Printf(TEXT("Where it was: at %s, kept at %s turned %.0f"), *Seen(Moved)->GetActorLocation().ToCompactString(), *Planned(Moved)->At.ToCompactString(), Planned(Moved)->Yaw), FVector::Dist2D(Seen(Moved)->GetActorLocation(), FVector(Planned(Moved)->At)) < 150.0 && FMath::IsNearlyEqual(Planned(Moved)->Yaw, 70.0f, 5.0f));
			Test->TestTrue(TEXT("None by the way in"), FVector3f::Dist2D(Planned(AtTheDoor)->At, Was.Start) > 600.0);
		}

		void CheckBodies(UCycleSubsystem& Cycle)
		{
			const UBuildingSubsystem* Building = UBuildingSubsystem::Get(World);
			const TArray<FCycleBody>& Bodies = World->GetSubsystem<UCyclePlaceSubsystem>()->GetBodies();

			if (!Test->TestEqual(TEXT("Two lie there"), Bodies.Num(), 2))
			{
				return;
			}

			ABuildingBody* Mine = Building->Find<ABuildingBody>(UCyclePlaceSubsystem::GetBodyName(Bodies[0]));
			ABuildingBody* Other = Building->Find<ABuildingBody>(UCyclePlaceSubsystem::GetBodyName(Bodies[1]));

			if (!Test->TestNotNull(TEXT("One seen"), Mine) || !Test->TestNotNull(TEXT("One not"), Other))
			{
				return;
			}

			Test->TestTrue(TEXT("Where they died"), FVector::Dist2D(Mine->GetActorLocation(), DiedAt) < 155.0);
			Test->TestEqual(TEXT("By name"), Mine->GetSourceDisplayName().ToString(), Name);

			for (ABuildingBody* Each : { Mine, Other })
			{
				const USkeletalMeshComponent* Shape = Each->GetBody();

				const FVector Head = Shape->GetBoneLocation(TEXT("head"));
				const FVector Hips = Shape->GetBoneLocation(TEXT("pelvis"));
				const double Floor = Each->GetActorLocation().Z - 30.0;

				Test->TestTrue(FString::Printf(TEXT("Flat on the floor: head %.0f, hips %.0f"), Head.Z - Floor, Hips.Z - Floor), FMath::Abs(Head.Z - Floor) < 45.0 && FMath::Abs(Hips.Z - Floor) < 45.0 && FVector::Dist2D(Head, Hips) > 40.0);

				const UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(World, FVector(Was.Start), Each->GetActorLocation());

				Test->TestTrue(TEXT("Somebody can get there"), Path && Path->IsValid() && FVector::Dist2D(Path->PathPoints.Last(), Each->GetActorLocation()) < 120.0);
			}

			Test->TestEqual(TEXT("No bottle on the other one"), ReadItems(Other->GetItemEntries()).Items.Num(), 1);

			FCycleStock On = ReadItems(Mine->GetItemEntries());

			Test->TestEqual(TEXT("The shotgun is on them"), On.Get(Shotgun), 1);
			Test->TestEqual(TEXT("What they had taken"), On.Get(Collected), Carried.Get(Collected));
			Test->TestEqual(TEXT("And what they had brought"), On.Get(CycleItems::Safeguard), 1);
			Test->TestEqual(TEXT("And no more"), On.Items.Num(), Carried.Items.Num() + 1 - (bKeyTaken ? 1 : 0));

			// Searched like a container, and home.
			UInventorySubsystem* Inventory = World->GetGameInstance()->GetSubsystem<UInventorySubsystem>();

			for (const FInventoryEntry& Entry : TArray<FInventoryEntry>(Mine->GetItemEntries()))
			{
				TArray<int32> Wear;
				UItemDefinition* Item = Entry.Definition.LoadSynchronous();

				Test->TestTrue(TEXT("Taken from them"), Mine->ProvideTransfer(Item, Entry.Quantity, Wear) == EInventoryResult::Success && Inventory->AddWornItem(Item, Entry.Quantity, Wear) == EInventoryResult::Success);
			}

			Test->TestEqual(TEXT("One shotgun less, until then"), Cycle.GetState().Weapons.Get(Shotgun), Shotguns - 1);

			UExcursionSubsystem::Get(World)->ExitExcursion();

			Test->TestEqual(TEXT("The shotgun is home"), Cycle.GetState().Weapons.Get(Shotgun), Shotguns);
			Test->TestTrue(TEXT("And the place is over"), CycleRules::IsVisited(Cycle.GetState(), Pharmacy) && !Cycle.GetState().FindBuilding(Pharmacy));
		}

		FAutomationTestBase* Test = nullptr;
		UWorld* World = nullptr;

		int32 Step = 0;
		double Start = FPlatformTime::Seconds();

		FString Name;
		int32 First = 0;
		int32 Second = 0;
		int32 Shotguns = 0;

		FName Opened, Broken, Knocked, Running, Unlocked, Locked, Collected, Moved, Killed, AtTheDoor;
		int32 Fallen = INDEX_NONE;
		int32 StillOut = 0;
		bool bKeyTaken = false;

		FVector DiedAt = FVector::ZeroVector;
		FCycleStock Carried, Crates;
		FBuildingPlan Was;
		FBuildingLeft Left;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneCycleDeathTest, "Nevergone.Cycle.Level.DieAndReturn",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneCycleDeathTest::RunTest(const FString&)
{
	ADD_LATENT_AUTOMATION_COMMAND(NevergoneCycleDeath::FDieAndReturnCommand());
	ADD_LATENT_AUTOMATION_COMMAND(NevergoneLevelTest::FLeaveLevelCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));

	return true;
}

#endif
