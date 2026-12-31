// Copyright Xyzto Works

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Tests/LevelTestCommands.h"

#include "ActorComponents/ExplorationPerceptionComponent.h"
#include "Actors/ContainerActor.h"
#include "Building/BuildingBody.h"
#include "Building/BuildingConfig.h"
#include "Building/BuildingLeft.h"
#include "Building/BuildingPlanner.h"
#include "Building/BuildingReturnSubsystem.h"
#include "Building/BuildingRubble.h"
#include "Building/BuildingSubsystem.h"
#include "Characters/ExplorationEnemyCharacter.h"
#include "Cycle/CycleConfig.h"
#include "Data/ItemDefinition.h"
#include "Data/LootTable.h"
#include "World/InventorySubsystem.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "Perception/AISense_Hearing.h"
#include "Perception/AISense_Sight.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace NevergoneBuildingReturn
{
	static const TCHAR* MapPath = TEXT("/Game/Cycle/BuildingKit/Maps/L_Building");

	ACharacter* GetSurvivor(const UWorld* World)
	{
		const APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;

		return Player ? Cast<ACharacter>(Player->GetPawn()) : nullptr;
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

	bool Reaches(UWorld* World, const FVector& From, const FVector& To, const FBox* Not = nullptr)
	{
		const UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(World, From, To);

		if (!Path || !Path->IsValid() || Path->IsPartial())
		{
			return false;
		}

		for (int32 Index = 1; Not && Index < Path->PathPoints.Num(); ++Index)
		{
			const FVector Up(0.0, 0.0, 50.0);

			if (FMath::LineBoxIntersection(*Not, Path->PathPoints[Index - 1] + Up, Path->PathPoints[Index] + Up, Path->PathPoints[Index] - Path->PathPoints[Index - 1]))
			{
				return false;
			}
		}

		return true;
	}

	// The building of the level is changed for one that has what is asked.
	bool Raise(UWorld& World, FName Version, const FBuildingSurpriseOrder& Order)
	{
		UBuildingSubsystem* Building = UBuildingSubsystem::Get(&World);
		const UBuildingConfig* Config = UBuildingConfig::Get();

		for (int32 Seed = 1; Seed < 40; ++Seed)
		{
			FBuildingPlan Plan = BuildingPlanner::Plan(*Config, { Version, Seed, 4, 6 });
			BuildingPlanner::Surprise(*Config, Plan, Order);

			const bool bLies = Plan.Zombies.ContainsByPredicate([](const FBuildingZombie& Each) { return Each.Duty == EBuildingDuty::Lying; });

			if (Plan.Return == Order.Return.GetValue() && bLies == Order.Lying.GetValue() && Building->Build(Plan))
			{
				Building->PutPeople();
				return true;
			}
		}

		return false;
	}

	// Takes the main thing, and waits for what changes.
	class FReturnCommand : public IAutomationLatentCommand
	{
	public:

		FReturnCommand(FName InVersion, EBuildingReturn InKind) : Version(InVersion), Kind(InKind) {}

		virtual bool Update() override
		{
			FAutomationTestBase* Test = FAutomationTestFramework::Get().GetCurrentTest();
			UWorld* World = AutomationCommon::GetAnyGameWorld();
			UBuildingSubsystem* Building = UBuildingSubsystem::Get(World);
			ACharacter* Body = GetSurvivor(World);

			if (!Test || !Building || !Body || !World->HasBegunPlay())
			{
				return !Test;
			}

			UBuildingReturnSubsystem* Return = World->GetSubsystem<UBuildingReturnSubsystem>();

			if (Step == 0)
			{
				Building->Clear();
				Body->SetActorEnableCollision(false);
				Body->TeleportTo(FVector(0.0, 0.0, 3000.0), FRotator::ZeroRotator);
				++Step;
				return false;
			}

			if (Step == 1)
			{
				FBuildingSurpriseOrder Order;
				Order.Return = Kind;
				Order.Lying = false;

				if (!Test->TestTrue(TEXT("A building with it"), Raise(*World, Version, Order)))
				{
					return true;
				}

				++Step;
				Body->SetActorEnableCollision(true);

				Main = Building->GetPlan().FindMain();
				Container = Building->Find<AContainerActor>(Main->Name);

				FRolledLoot Loot;
				Loot.ItemDef = UCycleConfig::Get()->FindItem(CycleItems::Material);
				Loot.Quantity = 3;
				Container->Put({ Loot });

				// Somebody lies where the first of them would fall.
				if (Kind == EBuildingReturn::Collapse && Building->GetPlan().Collapses.Num() > 1)
				{
					const FVector Under = Building->FindCollapse(0)->GetSpace().GetCenter() * FVector(1.0, 1.0, 0.0);

					Dead = Building->AddBody(TEXT("Automation_Body"), 0, FText::GetEmpty(), Under, 0.0f);
				}

				Return->Begin();
				Put(*Body, FVector(Main->Stand));

				for (const FBuildingZombie& Each : Building->GetPlan().Zombies)
				{
					// Nobody walks into the one who waits.
					Building->Find<ACharacter>(Each.Name)->GetCharacterMovement()->DisableMovement();
					Before.Add(Each.Name, Building->Find(Each.Name)->GetActorLocation());
				}

				Began = World->GetTimeSeconds();
				return false;
			}

			const double Now = World->GetTimeSeconds() - Began;

			if (Step == 2)
			{
				Blind(*World);

				if (Now < 7.0)
				{
					return false;
				}

				Test->TestFalse(TEXT("Nothing changes before the main thing is taken"), Return->IsDone());

				TArray<int32> Wear;
				Test->TestTrue(TEXT("It is taken"), Container->ProvideTransfer(UCycleConfig::Get()->FindItem(CycleItems::Material), 1, Wear) == EInventoryResult::Success);

				++Step;
				return false;
			}

			if (!Return->IsDone())
			{
				if (Now < 45.0)
				{
					return false;
				}

				Test->AddError(TEXT("Nothing changed on the way back"));
				return true;
			}

			if (Settled == 0.0)
			{
				Settled = Now;
				Test->AddInfo(FString::Printf(TEXT("%s, seed %d: changed %.1f s after the start"), *Version.ToString(), Building->GetPlan().DrawnSeed, Now));
			}

			// For what falls to be down.
			if (Now - Settled < 1.0)
			{
				return false;
			}

			const FBuildingPlan& Plan = Building->GetPlan();
			const FVector From = Body->GetNavAgentLocation();
			const float Unseen = UBuildingConfig::Get()->Surprises.Unseen;

			Test->TestTrue(TEXT("There is a way out"), Reaches(World, From, FVector(Plan.Start)));
			Test->TestTrue(TEXT("It is over"), Plan.Return == EBuildingReturn::Nothing);

			if (Kind == EBuildingReturn::Collapse)
			{
				const ABuildingRubble* Rubble = Building->FindCollapse(Return->GetPassage());
				const FBox Space = Rubble->GetSpace().ExpandBy(FVector(-20.0, -20.0, 0.0));

				Test->TestTrue(TEXT("It fell"), Rubble->HasFallen());
				Test->TestTrue(TEXT("Not on whoever lies there"), !Dead || !Rubble->GetSpace().IsInsideXY(Dead->GetActorLocation()));
				Test->AddInfo(Dead ? TEXT("With a body under another") : TEXT("Only one may fall"));
				Test->TestTrue(TEXT("Not on somebody"), Space.ComputeSquaredDistanceToPoint(Body->GetActorLocation()) > FMath::Square(UBuildingConfig::Get()->Surprises.Clear));

				for (const FBuildingContainer& Each : Plan.Containers)
				{
					Test->TestTrue(FString::Printf(TEXT("%s has a way to it, and not through what fell"), *Each.Name.ToString()), Reaches(World, FVector(Plan.Start), FVector(Each.Stand), &Space));
				}

				// A body does not go through it.
				FHitResult Hit;
				const FVector Middle(Space.GetCenter().X, Space.GetCenter().Y, 100.0);

				Test->TestTrue(TEXT("It stops a body"), World->SweepSingleByObjectType(Hit, Middle - Rubble->GetActorForwardVector() * 250.0, Middle + Rubble->GetActorForwardVector() * 250.0, FQuat::Identity,
					FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllObjects), FCollisionShape::MakeCapsule(25.0f, 90.0f)));
			}
			else if (Kind == EBuildingReturn::Infest)
			{
				int32 More = 0;

				for (const FBuildingZombie& Each : Plan.Zombies)
				{
					if (!Before.Contains(Each.Name))
					{
						const AActor* Zombie = Building->Find(Each.Name);

						++More;
						Test->TestTrue(TEXT("It is there, and far"), Zombie && FVector::Dist(Zombie->GetActorLocation(), From) > Unseen - 100.0);
					}
				}

				Test->TestEqual(TEXT("More of them"), More, UBuildingConfig::Get()->Surprises.Infest);
			}
			else
			{
				int32 Moved = 0;

				FBuildingPlan Saved;
				FBuildingLeft::Read(*World, Saved);

				for (const FBuildingZombie& Each : Plan.Zombies)
				{
					const AExplorationEnemyCharacter* Zombie = Building->Find<AExplorationEnemyCharacter>(Each.Name);

					// To a post: whoever had a round does not walk it any more.
					if (Zombie && FVector::Dist2D(Zombie->GetHomeLocation(), Before[Each.Name]) > 400.0)
					{
						++Moved;

						const FBuildingZombie* Again = Saved.Zombies.FindByPredicate([&Each](const FBuildingZombie& Other) { return Other.Name == Each.Name; });

						Test->TestTrue(TEXT("And would be there for whoever came next"), Again && Again->Round.IsEmpty());
						Test->TestTrue(TEXT("It stays where it went"), FVector::Dist2D(Zombie->GetActorLocation(), Zombie->GetHomeLocation()) < 60.0 && Zombie->GetRound().IsEmpty());
						Test->TestTrue(TEXT("Far"), FVector::Dist(Zombie->GetActorLocation(), From) > Unseen - 100.0);
					}
				}

				Test->TestEqual(TEXT("One of them stands somewhere else"), Moved, 1);
			}

			return true;
		}

	private:

		FName Version;
		EBuildingReturn Kind;

		const FBuildingContainer* Main = nullptr;
		AContainerActor* Container = nullptr;
		TMap<FName, FVector> Before;
		const ABuildingBody* Dead = nullptr;

		int32 Step = 0;
		double Began = 0.0;
		double Settled = 0.0;
	};

	// Whoever crouches goes by one that lies; whoever walks wakes it.
	class FLyingCommand : public IAutomationLatentCommand
	{
	public:

		virtual bool Update() override
		{
			FAutomationTestBase* Test = FAutomationTestFramework::Get().GetCurrentTest();
			UWorld* World = AutomationCommon::GetAnyGameWorld();
			UBuildingSubsystem* Building = UBuildingSubsystem::Get(World);
			ACharacter* Body = GetSurvivor(World);

			if (!Test || !Building || !Body || !World->HasBegunPlay())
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

			if (Step == 1)
			{
				FBuildingSurpriseOrder Order;
				Order.Return = EBuildingReturn::Nothing;
				Order.Lying = true;

				if (!Test->TestTrue(TEXT("A building with it"), Raise(*World, TEXT("Ring"), Order)))
				{
					return true;
				}

				for (const FBuildingZombie& Each : Building->GetPlan().Zombies)
				{
					AExplorationEnemyCharacter* One = Building->Find<AExplorationEnemyCharacter>(Each.Name);

					if (Each.Duty == EBuildingDuty::Lying)
					{
						Zombie = One;

						// Nobody looks at it, and it is asked where its head is.
						Zombie->GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
					}
					else
					{
						One->Destroy();
					}
				}

				Body->SetActorEnableCollision(true);
				Put(*Body, FVector(Building->GetPlan().Start));
				Began = World->GetTimeSeconds();
				++Step;
				return false;
			}

			const double Now = World->GetTimeSeconds() - Began;

			switch (Step)
			{
			case 2:
				if (Now < 1.0)
				{
					return false;
				}

				Test->TestTrue(TEXT("It lies"), Zombie->GetBehaviorState() == EExplorationEnemyState::Lying);

				// Its head is near the floor: it plays what it lies with.
				Test->TestTrue(FString::Printf(TEXT("Flat on the floor, the head at %s from it"), *(Zombie->GetMesh()->GetBoneLocation(TEXT("mixamorig_Head")) - Zombie->GetActorLocation()).ToCompactString()),
					Zombie->GetMesh()->GetBoneLocation(TEXT("mixamorig_Head")).Z < 45.0);

				Body->Crouch();
				break;

			case 3:
				if (!Body->bIsCrouched && Now < 2.0)
				{
					return false;
				}

				Put(*Body, Zombie->GetLyingLocation() * FVector(1.0, 1.0, 0.0) + Zombie->GetActorForwardVector() * 60.0);
				break;

			case 4:
				// Longer than it takes to get up.
				if (Now < 4.0)
				{
					return false;
				}

				Test->TestTrue(TEXT("Crouched"), Body->bIsCrouched);
				Test->TestTrue(TEXT("Whoever crouches by does not wake it"), Zombie->GetBehaviorState() == EExplorationEnemyState::Lying);

				Body->UnCrouch();
				break;

			default:

				if (Zombie->GetBehaviorState() == EExplorationEnemyState::Lying && Now < 6.0)
				{
					return false;
				}

				Test->AddInfo(FString::Printf(TEXT("Up %.1f s after somebody stood by it"), Now));
				Test->TestTrue(TEXT("Whoever stands by it wakes it"), Zombie->GetBehaviorState() != EExplorationEnemyState::Lying);
				Test->TestTrue(TEXT("Not at once"), Now > 1.5);
				return true;
			}

			Began = World->GetTimeSeconds();
			++Step;
			return false;
		}

	private:

		AExplorationEnemyCharacter* Zombie = nullptr;

		int32 Step = 0;
		double Began = 0.0;
	};
}

#define NEVERGONE_RETURN_TEST(Name, Command) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneBuilding##Name##Test, "Nevergone.Building.Surprise." #Name, EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter) \
	bool FNevergoneBuilding##Name##Test::RunTest(const FString&) \
	{ \
		if (!AutomationOpenMap(NevergoneBuildingReturn::MapPath, true)) \
		{ \
			AddError(TEXT("Could not open the building")); \
			return false; \
		} \
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f)); \
		ADD_LATENT_AUTOMATION_COMMAND(NevergoneBuildingReturn::Command); \
		ADD_LATENT_AUTOMATION_COMMAND(NevergoneLevelTest::FLeaveLevelCommand()); \
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f)); \
		return true; \
	}

NEVERGONE_RETURN_TEST(Move, FReturnCommand(TEXT("Hall"), EBuildingReturn::Move))
NEVERGONE_RETURN_TEST(Collapse, FReturnCommand(TEXT("Ring"), EBuildingReturn::Collapse))
NEVERGONE_RETURN_TEST(CollapseInCorridor, FReturnCommand(TEXT("Corridor"), EBuildingReturn::Collapse))
NEVERGONE_RETURN_TEST(Infest, FReturnCommand(TEXT("Ring"), EBuildingReturn::Infest))
NEVERGONE_RETURN_TEST(Lying, FLyingCommand())

#undef NEVERGONE_RETURN_TEST

#endif
