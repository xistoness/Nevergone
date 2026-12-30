// Copyright Xyzto Works

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Tests/LevelTestCommands.h"

#include "Actors/ContainerActor.h"
#include "Actors/Door.h"
#include "Building/BuildingConfig.h"
#include "Building/BuildingPlanner.h"
#include "Building/BuildingSubsystem.h"
#include "Characters/ExplorationEnemyCharacter.h"
#include "ActorComponents/SaveableComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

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
