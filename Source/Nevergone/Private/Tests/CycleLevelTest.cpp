// Copyright Xyzto Works

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Tests/LevelTestCommands.h"

#include "ActorComponents/ExplorationModeComponent.h"
#include "ActorComponents/InteractableComponent.h"
#include "Audio/AnimNotify_Footstep.h"
#include "Data/NoiseDefinition.h"
#include "Characters/PlayerControllers/ExplorationEnemyController.h"
#include "Components/SkeletalMeshComponent.h"
#include "ActorComponents/UnitStatsComponent.h"
#include "Actors/ContainerActor.h"
#include "Characters/CharacterBase.h"
#include "Characters/ExplorationEnemyCharacter.h"
#include "Building/BuildingBody.h"
#include "Building/BuildingConfig.h"
#include "Building/BuildingPlanner.h"
#include "Building/BuildingSubsystem.h"
#include "Cycle/CycleConfig.h"
#include "Cycle/CyclePlaceSubsystem.h"
#include "Cycle/CycleExcursionLink.h"
#include "Cycle/CycleMenu.h"
#include "Cycle/CyclePlayerController.h"
#include "Cycle/CycleNightGameMode.h"
#include "Cycle/CycleProps.h"
#include "Cycle/CycleRules.h"
#include "Cycle/CycleShelterGameMode.h"
#include "Cycle/CycleSubsystem.h"
#include "Data/ItemDefinition.h"
#include "Data/LootTable.h"
#include "Nevergone.h"
#include "Night/NightPlayerController.h"
#include "Night/NightShelter.h"
#include "Night/NightSurvivorComponent.h"
#include "Night/NightZombie.h"
#include "World/ExcursionSubsystem.h"
#include "World/InventorySubsystem.h"

#include "Characters/PlayerControllers/ExplorationPlayerController.h"
#include "Characters/PlayerControllers/MenuController.h"
#include "Interface/MenuHostComponent.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "Kismet/GameplayStatics.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace NevergoneCycleLevel
{
	static const TCHAR* const Slot = TEXT("Automation_Cycle_Test");

	// Out of the shelter, into the real building, and home; and out again, to a
	// building nobody has opened yet.
	class FCrossCommand : public IAutomationLatentCommand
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
				return Finish(*Cycle);
			}

			switch (Step)
			{
			case 0:
			{
				Cycle->SetSlots(Slot);
				Cycle->DeleteAll();
				Cycle->StartNew();

				const FCycleSurvivor Who = Cycle->GetState().Group[0];
				Strength = Who.Strength;

				Cycle->Send(Who.Id, TEXT("School"));
				Test->TestTrue(TEXT("Packs a safeguard"), Cycle->Pack(CycleItems::Safeguard));
				Test->TestTrue(TEXT("The day starts"), Cycle->StartDay());

				const FCycleBuilding* Building = Cycle->GetState().FindBuilding(TEXT("School"));
				Test->TestTrue(TEXT("With its building drawn"), Building && FBuildingPlan::Unpack(Building->Plan).IsValid());
				Drawn = Building ? Building->Plan : TArray<uint8>();

				// Quit at the door, and back: the campaign is what was saved.
				Cycle->Leave();
				Test->TestTrue(TEXT("The campaign goes on"), Cycle->Continue());
				Test->TestTrue(TEXT("To the same building"), Cycle->GetState().FindBuilding(TEXT("School")) && Cycle->GetState().FindBuilding(TEXT("School"))->Plan == Drawn);
				Cycle->Travel();
				return Next();
			}

			case 1:
			{
				if (!IsOutside())
				{
					return false;
				}

				const ACharacterBase* Body = Cast<ACharacterBase>(World->GetFirstPlayerController()->GetPawn());

				Test->TestEqual(TEXT("Goes out with their own Strength"), Body->GetUnitStats()->Attributes.Strength,
					FMath::RoundToInt32(Strength * Cycle->GetNumbers().ExcursionAttributeScale));
				Test->TestEqual(TEXT("With only what was packed"), CountCarried(), 1);
				CheckHand();

				const FBuildingPlan& Plan = UBuildingSubsystem::Get(World)->GetPlan();

				// The surprises are drawn from it on the way in, always the same.
				FBuildingPlan Saved = FBuildingPlan::Unpack(Drawn);
				BuildingPlanner::Surprise(*UBuildingConfig::Get(), Saved);

				Test->TestTrue(TEXT("The building is the one that was drawn"), Plan == Saved);
				Test->TestEqual(TEXT("Containers to open"), OpenAll(), Plan.Containers.Num());
				Test->TestTrue(TEXT("One for each crate of the place, at least"), Plan.Containers.Num() >= Cycle->GetNumbers().Crates.Num());
				CheckPlace(*Cycle);

				const FCycleStock Before = Cycle->GetState().Stock;
				const FCycleItem Looted = TakeOne();
				Test->TestTrue(TEXT("Something in them to take home"), Looted.Count > 0);

				UItemDefinition* Bottle = UBuildingConfig::Get()->Loose.FindChecked(TEXT("Bottle")).Item.LoadSynchronous();
				UInventorySubsystem* Carried = World->GetGameInstance()->GetSubsystem<UInventorySubsystem>();

				Test->TestTrue(TEXT("A bottle is picked up"), Bottle->IsThrowable() && Carried->AddItem(Bottle, 2) == EInventoryResult::Success);

				PutAtHand(CycleItems::Safeguard);
				CheckBite(*Cycle);

				UExcursionSubsystem::Get(World)->ExitExcursion();

				Test->TestTrue(TEXT("What is in a quick slot was not spent"), UExcursionSubsystem::Get(World)->GetResult().ItemsSpent.IsEmpty());

				const FExcursionResult Told = CycleExcursionLink::Describe(World, UExcursionSubsystem::Get(World)->GetResult());

				Test->TestTrue(TEXT("The result tells of what goes home"), !Told.ItemsFound.IsEmpty());
				Test->TestFalse(TEXT("And not of a bottle"), Told.ItemsFound.ContainsByPredicate([](const FExcursionItemCount& Each) { return Each.Item->IsThrowable(); }));

				// Before its screen is read: who quits there loses nothing.
				Test->TestTrue(TEXT("Already in the campaign"), Cycle->GetState().Phase == ECyclePhase::Preparation);
				Test->TestNull(TEXT("Nobody goes back to that building"), Cycle->GetState().FindBuilding(TEXT("School")));
				Test->TestEqual(TEXT("What was found is in the depot"), Cycle->GetState().Stock.Get(Looted.Id), Before.Get(Looted.Id) + Looted.Count);
				Test->TestEqual(TEXT("What is thrown stays there"), Cycle->GetState().Stock.Get(UCycleConfig::Get()->GetItemId(Bottle)), 0);
				Test->TestTrue(TEXT("The safeguard is home, from the quick slot too"), Cycle->GetState().Group[0].bSafeguard
					&& Cycle->GetState().Stock.Get(CycleItems::Safeguard) == Cycle->GetNumbers().StartSafeguards - 1);

				UCycleMenu* Menu = CastChecked<AExplorationPlayerController>(World->GetFirstPlayerController())->GetHost()->GetMenu();

				Test->TestTrue(TEXT("The result is on screen"), Menu->GetScreen() == ECycleScreen::Result);
				Menu->Use();
				return Next();
			}

			case 2:
			{
				ACycleShelterGameMode* Mode = World->GetAuthGameMode<ACycleShelterGameMode>();
				ACyclePlayerController* Player = Cast<ACyclePlayerController>(World->GetFirstPlayerController());

				if (!Mode || !Player || !Player->GetMenu() || World->GetTimeSeconds() < 1.0)
				{
					return false;
				}

				UCycleMenu* Menu = Player->GetMenu();

				Test->TestTrue(TEXT("Home, before the night"), Cycle->GetState().Phase == ECyclePhase::Preparation);
				Test->TestTrue(TEXT("Told what the day did"), Menu->GetScreen() == ECycleScreen::Summary);
				Test->TestEqual(TEXT("Everybody is here"), Mode->GetSurvivors().Num(), Cycle->GetState().Group.Num());

				Menu->Use();
				Test->TestFalse(TEXT("And read"), Menu->IsOpen());

				// Every person has a post of their own.
				TSet<FName> Posts;
				for (const FCycleSurvivor& Each : Cycle->GetState().Group) { Posts.Add(Each.Post); }
				Test->TestTrue(TEXT("A post each"), Posts.Num() == Cycle->GetState().Group.Num() && !Posts.Contains(NAME_None));

				// The night by the board, as a player would.
				Menu->Open(ECycleScreen::StartNight);

				// The first of the group is the one the player drives: armed from here.
				const FName Weapon = Cycle->GetState().Group[0].Weapon;
				Menu->Turn(1);
				Menu->Use();
				Test->TestTrue(TEXT("Their weapon changes"), Cycle->GetState().Group[0].Weapon != Weapon);

				// The last row, from the first.
				Menu->Move(-1);
				Menu->Use();
				Test->TestTrue(TEXT("The night begins"), Cycle->GetState().Phase == ECyclePhase::Night);

				// A quiet one, without playing it.
				FCycleNightResult Night;
				Night.AmmoLeft = { { CycleItems::Shells, 5 } };
				Cycle->FinishNight(Night);
				Test->TestFalse(TEXT("Not to the same place again"), Cycle->Send(Cycle->GetState().Group[0].Id, TEXT("School")));
				Cycle->Send(Cycle->GetState().Group[0].Id, TEXT("PoliceStation"));
				Cycle->StartDay();
				return Next();
			}

			case 3:
				// The night's level opens first: only then to the building.
				if (World->GetAuthGameMode<ACycleShelterGameMode>() || World->GetTimeSeconds() < 1.0)
				{
					return false;
				}

				Cycle->Travel();
				return Next();

			case 4:
				if (!IsOutside())
				{
					return false;
				}

				Test->TestEqual(TEXT("Nothing left over from yesterday"), CountCarried(), 0);

				CheckPlace(*Cycle);

				return Finish(*Cycle);

			default:
				return true;
			}
		}

	private:

		bool IsOutside() const
		{
			const APlayerController* Player = World->GetFirstPlayerController();

			const UCyclePlaceSubsystem* Place = World->GetSubsystem<UCyclePlaceSubsystem>();

			return World->GetMapName().EndsWith(TEXT("L_Building")) && World->GetTimeSeconds() > 1.0 && Place && Place->IsReady() && Player && Cast<ACharacterBase>(Player->GetPawn());
		}

		int32 CountCarried() const
		{
			int32 Count = 0;

			for (const FInventoryEntry& Entry : World->GetGameInstance()->GetSubsystem<UInventorySubsystem>()->GetInventory())
			{
				Count += Entry.Quantity;
			}

			return Count;
		}

		// The first thing in any container that is worth something at home.
		FCycleItem TakeOne() const
		{
			UInventorySubsystem* Inventory = World->GetGameInstance()->GetSubsystem<UInventorySubsystem>();

			FCycleItem Taken;

			for (TActorIterator<AContainerActor> It(World); It && Taken.Count == 0; ++It)
			{
				for (const FInventoryEntry& Entry : It->GetItemEntries())
				{
					UItemDefinition* Item = Entry.Definition.LoadSynchronous();
					TArray<int32> Wear;

					if (Item->Category != EItemCategory::KeyItem && UCycleConfig::Get()->GetItemId(Item) != CycleItems::Safeguard
						&& It->ProvideTransfer(Item, 1, Wear) == EInventoryResult::Success && Inventory->AddWornItem(Item, 1, Wear) == EInventoryResult::Success)
					{
						Taken.Id = UCycleConfig::Get()->GetItemId(Item);
						Taken.Count = 1;
						break;
					}
				}
			}

			return Taken;
		}

		// Whoever is out this time is good with their hands: at the doors, and with
		// what they strike with.
		// How loud a step of this one is reported to be, from the subsystem's log.
		float StepLoudness(APawn& Pawn) const
		{
			struct FListener : public FOutputDevice
			{
				virtual void Serialize(const TCHAR* Line, ELogVerbosity::Type, const FName&) override
				{
					if (FCString::Strstr(Line, TEXT("] ")) && FCString::Strstr(Line, TEXT(" emitted "))) { FParse::Value(Line, TEXT("loudness "), Loudness); }
				}
				virtual bool CanBeUsedOnMultipleThreads() const override { return true; }
				float Loudness = 0.0f;
			};

			UNoiseDefinition* Noise = NewObject<UNoiseDefinition>();
			Noise->Loudness = 10.0f;
			Noise->MaxRange = 1.0f;

			UAnimNotify_Footstep* Foot = NewObject<UAnimNotify_Footstep>();
			CastFieldChecked<FObjectProperty>(Foot->GetClass()->FindPropertyByName(TEXT("Noise")))->SetObjectPropertyValue_InContainer(Foot, Noise);

			FListener Listener;
			const ELogVerbosity::Type Usual = LogNevergone.GetVerbosity();

			LogNevergone.SetVerbosity(ELogVerbosity::Verbose);
			GLog->AddOutputDevice(&Listener);
			Foot->Notify(Pawn.FindComponentByClass<USkeletalMeshComponent>(), nullptr, FAnimNotifyEventReference());
			GLog->RemoveOutputDevice(&Listener);
			LogNevergone.SetVerbosity(Usual);

			return Listener.Loudness;
		}

		void CheckHand() const
		{
			UCycleSubsystem* Cycle = UCycleSubsystem::Get(World);
			APawn* Pawn = World->GetFirstPlayerController()->GetPawn();
			UInventorySubsystem* Inventory = World->GetGameInstance()->GetSubsystem<UInventorySubsystem>();

			Test->TestEqual(TEXT("An average pair of hands"), UExplorationModeComponent::GetAptitudeOf(Pawn).DoorLoudness, 1.0f);
			Test->TestEqual(TEXT("And items as they are"), Inventory->GetExtraStrikes(), 0);

			const FCycleSurvivor Able = *Cycle->GetState().Group.FindByPredicate([](const FCycleSurvivor& Each) { return Each.Skill >= 4; });
			const FExcursionAptitude Good = CycleRules::GetAptitude(Able, Cycle->GetNumbers());

			UExplorationModeComponent* Mode = Pawn->FindComponentByClass<UExplorationModeComponent>();
			const FExcursionAptitude Before = UExplorationModeComponent::GetAptitudeOf(Pawn);

			Mode->SetAptitude(Good);
			Inventory->SetExtraStrikes(Good.ExtraStrikes);
			Test->TestTrue(TEXT("An able one is heard less at a door"), UExplorationModeComponent::GetAptitudeOf(Pawn).DoorLoudness < 1.0f);

			// One strike more than it takes on anybody else, and it breaks all the same.
			const FGameplayTag Tag = TAG_Item_Safeguard;
			const int32 Usual = Inventory->FindMostWorn(Tag)->StrikesToBreak;
			const auto Worn = Inventory->GetAllWear();
			UItemDefinition* Item = Inventory->FindMostWorn(Tag);
			int32 Strikes = 0;
			for (int32 Left = 1; Left > 0 && Strikes < 50; ++Strikes) { Inventory->WearMostWorn(Tag, Left); }
			Test->TestEqual(TEXT("The item takes more strikes"), Strikes, Usual + Good.ExtraStrikes);

			// Light on their feet: what is heard of a step, and what a zombie needs to be sure.
			FCycleSurvivor Light;
			Light.Dexterity = 5;

			const FExcursionAptitude Lighter = CycleRules::GetAptitude(Light, Cycle->GetNumbers());

			Mode->SetAptitude(Before);
			const float UsualStep = StepLoudness(*Pawn);
			TActorIterator<AExplorationEnemyController> Zombie(World);
			const float UsualConfirm = Zombie ? Zombie->GetSecondsToConfirm(Pawn) : 0.0f;

			Mode->SetAptitude(Lighter);
			Test->TestTrue(TEXT("A step is heard"), UsualStep > 0.0f);

			ACharacter* Walker = CastChecked<ACharacter>(Pawn);
			Walker->bIsCrouched = true;
			Test->TestEqual(TEXT("And none of whoever is crouched"), StepLoudness(*Pawn), 0.0f);
			Walker->bIsCrouched = false;

			Test->TestEqual(TEXT("Less of it from the light one"), StepLoudness(*Pawn), UsualStep * Lighter.StepLoudness, 0.011f);
			Test->TestTrue(TEXT("A zombie to look at them"), UsualConfirm > 0.0f);
			Test->TestEqual(TEXT("It takes longer to be sure"), Zombie ? Zombie->GetSecondsToConfirm(Pawn) : 0.0f, UsualConfirm * Lighter.SightConfirm, 0.001f);

			Mode->SetAptitude(Before);
			Inventory->SetExtraStrikes(0);
			Inventory->AddItem(Item, 1);
			Inventory->SetAllWear(Worn);
		}

		void PutAtHand(FName Item) const
		{
			Test->TestTrue(TEXT("In a quick slot"), World->GetGameInstance()->GetSubsystem<UInventorySubsystem>()->EquipConsumable(
				0, UCycleConfig::Get()->FindItem(Item)) == EInventoryResult::Success);
		}

		// What the screen says of a first bite. The second is in LastNight.
		void CheckBite(UCycleSubsystem& Cycle) const
		{
			FExcursionResult Bitten;
			Bitten.Condition = EExcursionSurvivorCondition::Infected;
			Bitten.RescuedSurvivors.Add(FText::AsCultureInvariant(TEXT("Ana")));

			const FExcursionResult Told = CycleExcursionLink::Describe(World, Bitten);

			Test->TestTrue(TEXT("The result names who went"), Told.SurvivorName.ToString() == Cycle.GetState().FindLeaver()->Name);
			Test->TestTrue(TEXT("Bitten once, comes home"), Told.Condition == EExcursionSurvivorCondition::Infected && Told.RescuedSurvivors.Num() == 1);
		}

		// The building is the place: at least what it holds, and its zombies.
		void CheckPlace(const UCycleSubsystem& Cycle) const
		{
			const FCyclePlace& Place = *CycleRules::FindPlace(Cycle.GetState().FindLeaver()->Place, Cycle.GetNumbers());

			FCycleStock Sum;
			int32 Containers = 0;

			for (TActorIterator<AContainerActor> It(World); It; ++It)
			{
				++Containers;

				for (const FInventoryEntry& Entry : It->GetItemEntries())
				{
					Sum.Add(UCycleConfig::Get()->GetItemId(Entry.Definition.LoadSynchronous()), Entry.Quantity);
				}
			}

			for (const TPair<FName, int32>& Each : Place.Holds)
			{
				// And a little that is not of the place, from LT_Cycle: never two in each.
				Test->TestTrue(FString::Printf(TEXT("%s holds %d %s, and has %d"), *Place.Id.ToString(), Each.Value, *Each.Key.ToString(), Sum.Get(Each.Key)), Sum.Get(Each.Key) >= Each.Value && Sum.Get(Each.Key) <= Each.Value + Containers * 2);
			}

			int32 Zombies = 0;

			for (TActorIterator<AExplorationEnemyCharacter> It(World); It; ++It)
			{
				++Zombies;
				Test->TestNotNull(TEXT("With a mind of its own"), It->GetController());
			}

			Test->TestEqual(TEXT("The zombies of ") + Place.Id.ToString(), Zombies, UBuildingSubsystem::Get(World)->GetPlan().Zombies.Num());
		}

		// Opens every container and checks that what is in it is the campaign's.
		int32 OpenAll() const
		{
			TSet<const UItemDefinition*> Known;

			for (const auto& Each : UCycleConfig::Get()->Items)
			{
				Known.Add(Each.Value.LoadSynchronous());
			}

			for (const FLootEntry& Row : UCycleConfig::Get()->Loot.LoadSynchronous()->Entries)
			{
				const UItemDefinition* Held = Row.ItemDef.LoadSynchronous();

				Known.Add(Held);
				Test->TestFalse(FString::Printf(TEXT("%s is not in containers"), *GetNameSafe(Held)), Held->IsThrowable());
			}

			int32 Opened = 0;

			APawn* Pawn = World->GetFirstPlayerController()->GetPawn();
			UExplorationModeComponent* Mode = Pawn->FindComponentByClass<UExplorationModeComponent>();

			TArray<int32> Locks;

			// How much it shines with the player that far from it.
			const FVector Where = Pawn->GetActorLocation();

			const auto ShineAt = [Pawn, Where](AActor& Each, double Far)
			{
				UInteractableComponent* Interactable = Each.FindComponentByClass<UInteractableComponent>();

				Pawn->SetActorLocation(Each.GetActorLocation() + FVector(Far, 0.0, 0.0), false, nullptr, ETeleportType::TeleportPhysics);
				Interactable->TickComponent(0.0f, LEVELTICK_All, nullptr);
				Pawn->SetActorLocation(Where, false, nullptr, ETeleportType::TeleportPhysics);

				return Interactable->GetShine();
			};

			for (TActorIterator<AContainerActor> It(World); It; ++It)
			{
				Test->TestEqual(TEXT("Nothing shines from far away"), ShineAt(**It, 600.0), 0);
				Test->TestTrue(TEXT("It shines more the nearer one is"), ShineAt(**It, 100.0) > ShineAt(**It, 400.0) && ShineAt(**It, 400.0) > 1);

				if (const int32 Skill = It->GetLock(); Skill > 0)
				{
					Locks.Add(Skill);

					FExcursionAptitude Hands;
					Hands.Skill = Skill - 1;
					Mode->SetAptitude(Hands);
					IInteractable::Execute_Interact(*It, Pawn);
					Test->TestEqual(TEXT("Shut for whoever is one short"), It->GetLock(), Skill);

					Hands.Skill = Skill;
					Mode->SetAptitude(Hands);
				}

				IInteractable::Execute_Interact(*It, Pawn);
				Test->TestEqual(TEXT("Open, and for good"), It->GetLock(), 0);
				Mode->SetAptitude(FExcursionAptitude());
				++Opened;

				Test->TestEqual(TEXT("Searched, it shines only for what is left in it"), ShineAt(**It, 100.0) > 0, !It->GetItemEntries().IsEmpty());

				for (const FInventoryEntry& Entry : It->GetItemEntries())
				{
					const UItemDefinition* Item = Entry.Definition.LoadSynchronous();

					Test->TestTrue(FString::Printf(TEXT("%s belongs to a campaign"), *GetNameSafe(Item)), Known.Contains(Item) || Item->Category == EItemCategory::KeyItem);
				}
			}

			Locks.Sort();
			Test->TestTrue(TEXT("Two of them locked, one more than the other"), Locks.Num() == 2 && Locks[0] < Locks[1]);

			return Opened;
		}

		bool Next()
		{
			++Step;
			Start = FPlatformTime::Seconds();
			return false;
		}

		bool Finish(UCycleSubsystem& Cycle)
		{
			Cycle.DeleteAll();
			return true;
		}

		FAutomationTestBase* Test = nullptr;
		UWorld* World = nullptr;
		int32 Strength = 0;
		TArray<uint8> Drawn;
		int32 Step = 0;
		double Start = FPlatformTime::Seconds();
	};

	// Somebody bitten on day 1 and never treated, to the end: the real night, from
	// the campaign and back to it.
	class FLastNightCommand : public IAutomationLatentCommand
	{
	public:

		virtual bool Update() override
		{
			FAutomationTestBase* Test = FAutomationTestFramework::Get().GetCurrentTest();
			UWorld* World = AutomationCommon::GetAnyGameWorld();
			UCycleSubsystem* Cycle = UCycleSubsystem::Get(World);

			if (!Test || !Cycle)
			{
				return false;
			}

			if (FPlatformTime::Seconds() - Start > 150.0)
			{
				Test->AddError(FString::Printf(TEXT("Stuck at step %d"), Step));
				return Finish(*World, *Cycle);
			}

			ACycleNightGameMode* Night = World->GetAuthGameMode<ACycleNightGameMode>();

			switch (Step)
			{
			case 0:
			{
				Cycle->SetSlots(Slot);
				Cycle->DeleteAll();
				Cycle->StartNew();

				Ill = Cycle->GetState().Group[1].Id;
				People = Cycle->GetState().Group.Num();

				Cycle->Send(Ill, TEXT("School"));
				Cycle->StartDay();

				FCycleExcursionResult Bitten;
				Bitten.bBitten = true;
				Bitten.Brought.Add(CycleItems::Food, 40);
				Cycle->FinishExcursion(Bitten);

				while (Cycle->GetState().Day < 10 && !CycleRules::TurnsTonight(*Cycle->GetState().Find(Ill)))
				{
					Cycle->StartNight();
					Cycle->FinishNight(FCycleNightResult());

					if (Cycle->GetState().Day == 2)
					{
						// Out again, ill: what the screen says of a second bite.
						Cycle->Send(Ill, TEXT("Market"));
						Cycle->StartDay();

						FExcursionResult Second;
						Second.Condition = EExcursionSurvivorCondition::Infected;
						Second.RescuedSurvivors.Add(FText::AsCultureInvariant(TEXT("Ana")));

						const FExcursionResult Told = CycleExcursionLink::Describe(World, Second);

						Test->TestTrue(TEXT("Bitten twice, comes home with whoever follows"), Told.Condition == EExcursionSurvivorCondition::Infected
							&& Told.RescuedSurvivors.Num() == 1);

						Cycle->FinishExcursion(FCycleExcursionResult());
					}
					else
					{
						Cycle->StartDay();
					}
				}

				Test->TestTrue(TEXT("Within five days"), Cycle->GetState().Day <= 5);

				LastDay = Cycle->GetState().Day;

				Cycle->StartNight();
				Cycle->Travel();

				++Step;
				return false;
			}

			case 1:
				if (!Night || Night->GetSurvivors().IsEmpty() || World->GetTimeSeconds() < 1.0)
				{
					return false;
				}

				Test->TestEqual(TEXT("Everybody is in the night"), Night->GetSurvivors().Num(), People);

				World->GetWorldSettings()->SetTimeDilation(8.0f);

				++Step;
				return false;

			case 2:
			{
				if (!Night)
				{
					return false;
				}

				const TObjectPtr<UNightSurvivorComponent>* Found = Night->GetSurvivors().FindByPredicate([this](const UNightSurvivorComponent* Each) { return Each->GetId() == Ill; });

				if (!Found)
				{
					Test->AddError(TEXT("The infected one is not in the night"));
					return Finish(*World, *Cycle);
				}

				bWarned |= (*Found)->IsTurning();

				for (ANightZombie* Zombie : TArray<ANightZombie*>(Night->GetZombies()))
				{
					if (Zombie->bWasOneOfUs && !bRose)
					{
						bRose = true;
						Test->TestTrue(TEXT("Rises inside"), Night->GetShelter()->GetZone(Zombie->GetFeet()) == ENightZone::Interior);
					}

					if (Zombie->IsAlive() && Zombie->GetGameTimeSinceCreation() > 2.0f)
					{
						Zombie->TakeRawDamage(100000.0f, TEXT("Test"));
					}
				}

				if (!Night->IsOver())
				{
					return false;
				}

				Test->TestTrue(TEXT("With a warning"), bWarned);
				Test->TestTrue(TEXT("Turned"), (*Found)->HasTurned() && bRose);

				// Before the result is confirmed: who quits there loses nothing.
				const FCycleState& State = Cycle->GetState();

				Test->TestTrue(TEXT("Already in the campaign"), State.Phase == ECyclePhase::Morning && State.Day == LastDay + 1);
				Test->TestTrue(TEXT("Gone from the group"), State.Find(Ill) == nullptr && State.Group.Num() == People - 1);
				Test->TestTrue(TEXT("And told"), State.Lines.ContainsByPredicate([](const FCycleLine& Line) { return Line.Note == ECycleNote::Turned; }));

				Result = CastChecked<ANightPlayerController>(World->GetFirstPlayerController())->GetHost()->GetMenu();

				++Step;
				return false;
			}

			case 3:
				if (!Result.IsValid() || Result->GetScreen() != ECycleScreen::NightOver)
				{
					return false;
				}

				Result->Use();

				++Step;
				return false;

			case 4:
			{
				const ACycleShelterGameMode* Shelter = World->GetAuthGameMode<ACycleShelterGameMode>();

				if (!Shelter || World->GetTimeSeconds() < 1.0)
				{
					return false;
				}

				Test->TestEqual(TEXT("The dawn finds the others"), Shelter->GetSurvivors().Num(), People - 1);

				return Finish(*World, *Cycle);
			}

			default:
				return true;
			}
		}

	private:

		bool Finish(UWorld& World, UCycleSubsystem& Cycle)
		{
			World.GetWorldSettings()->SetTimeDilation(1.0f);

			Cycle.DeleteAll();
			return true;
		}

		TWeakObjectPtr<UCycleMenu> Result;
		int32 Ill = 0;
		int32 People = 0;
		int32 Step = 0;
		bool bWarned = false;
		int32 LastDay = 0;
		bool bRose = false;
		double Start = FPlatformTime::Seconds();
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneCycleLastNightTest, "Nevergone.Cycle.Level.LastNight",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneCycleLastNightTest::RunTest(const FString&)
{
	ADD_LATENT_AUTOMATION_COMMAND(NevergoneCycleLevel::FLastNightCommand());
	ADD_LATENT_AUTOMATION_COMMAND(NevergoneLevelTest::FLeaveLevelCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneCycleCrossTest, "Nevergone.Cycle.Level.ThereAndBack",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneCycleCrossTest::RunTest(const FString&)
{
	ADD_LATENT_AUTOMATION_COMMAND(NevergoneCycleLevel::FCrossCommand());
	ADD_LATENT_AUTOMATION_COMMAND(NevergoneLevelTest::FLeaveLevelCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));

	return true;
}

#endif
