// Copyright Xyzto Works

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"

#include "ActorComponents/SaveableComponent.h"
#include "Actors/ContainerActor.h"
#include "Actors/Door.h"
#include "Cycle/CycleConfig.h"
#include "Data/ActorSaveData.h"
#include "Data/ContainerDefinition.h"
#include "Data/ItemDefinition.h"
#include "Data/LootTable.h"
#include "EngineUtils.h"
#include "Level/WorldItemActor.h"
#include "World/InventorySubsystem.h"
#include "World/WorldManagerSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// A place left one way, loaded again and put back: what was moved into a
// container, dropped, taken away and unlocked is as it was left.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneWorldStateTest, "Nevergone.World.State.ThereAndBack",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

namespace NevergoneWorldState
{
	static const TCHAR* LevelPath = TEXT("/Game/Blueprints/Level/LevelPrototype/Level_01/Level_01");

	static const TCHAR* ItemPath = TEXT("/Game/Data/ItemDefinition/Throwable/ID_Throwable_Canteen.ID_Throwable_Canteen");

	// High above the level, where nothing else is.
	const FVector DropSpot(0.0, 0.0, 30000.0);

	const FVector ContainerSpot(1000.0, 0.0, 30000.0);

	// What the first half leaves for the second, by the names of the level.
	struct FLeft
	{
		FLevelSaveData Level;

		FName Taken;

		FName Unlocked;
	};

	template <typename ActorType>
	TArray<ActorType*> FindAt(UWorld* World, const FVector& Spot)
	{
		TArray<ActorType*> Found;

		for (TActorIterator<ActorType> It(World); It; ++It)
		{
			if (It->GetActorLocation().Equals(Spot, 1.0))
			{
				Found.Add(*It);
			}
		}

		return Found;
	}

	template <typename ActorType>
	ActorType* FindNamed(UWorld* World, FName Name)
	{
		for (TActorIterator<ActorType> It(World); It; ++It)
		{
			if (It->GetFName() == Name)
			{
				return *It;
			}
		}

		return nullptr;
	}

	void Leave(FAutomationTestBase& Test, FLeft& Left)
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UItemDefinition* Item = LoadObject<UItemDefinition>(nullptr, ItemPath);

		TActorIterator<ADoor> Door(World);
		TActorIterator<AWorldItemActor> Placed(World);

		FBoolProperty* Unlocked = FindFProperty<FBoolProperty>(ADoor::StaticClass(), TEXT("bIsUnlocked"));

		if (!Test.TestTrue(TEXT("The level has a door and an item of its own"), Item && Unlocked && Door && Placed && !Door->IsUnlocked()))
		{
			return;
		}

		Left.Taken = Placed->GetFName();
		Left.Unlocked = Door->GetFName();

		Placed->Destroy();
		Unlocked->SetPropertyValue_InContainer(*Door, true);

		// The level has no container of its own.
		AContainerActor* Container = World->SpawnActor<AContainerActor>(AContainerActor::StaticClass(), FTransform(ContainerSpot));
		Container->FindComponentByClass<USaveableComponent>()->bPersistAcrossLoads = true;
		Container->Stock(UCycleConfig::Get()->Container.LoadSynchronous(), FContainerLook(), 0.0, {});
		Test.TestTrue(TEXT("The item goes into the container"),
			Container->ReceiveTransfer(Item, 1, { 1 }) == EInventoryResult::Success);

		AWorldItemActor* Dropped = World->SpawnActor<AWorldItemActor>(AWorldItemActor::StaticClass(), FTransform(DropSpot));
		Dropped->InitializeAsDroppedItem(Item, 1);

		World->GetSubsystem<UWorldManagerSubsystem>()->CollectWorldSaveData(Left.Level);

		Test.TestTrue(TEXT("The level counts as collected"), Left.Level.bHasBeenVisited);
	}

	void ComeBack(FAutomationTestBase& Test, const FLeft& Left)
	{
		if (!Left.Level.bHasBeenVisited)
		{
			return;
		}

		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UItemDefinition* Item = LoadObject<UItemDefinition>(nullptr, ItemPath);

		ADoor* Door = FindNamed<ADoor>(World, Left.Unlocked);

		if (!Test.TestTrue(TEXT("The level is new again"), Door && !Door->IsUnlocked()
			&& FindNamed<AWorldItemActor>(World, Left.Taken) && FindAt<AActor>(World, DropSpot).IsEmpty()))
		{
			return;
		}

		UWorldManagerSubsystem& Manager = *World->GetSubsystem<UWorldManagerSubsystem>();

		Manager.RestoreWorldState(FLevelSaveData());
		Test.TestNotNull(TEXT("A level never collected changes nothing"), FindNamed<AWorldItemActor>(World, Left.Taken));

		Manager.RestoreWorldState(Left.Level);

		Test.TestNull(TEXT("The item taken away is gone"), FindNamed<AWorldItemActor>(World, Left.Taken));
		Test.TestTrue(TEXT("The door is unlocked"), Door->IsUnlocked() && !Door->IsLocked());

		const TArray<AContainerActor*> Containers = FindAt<AContainerActor>(World, ContainerSpot);

		if (Test.TestEqual(TEXT("The container is there, once"), Containers.Num(), 1))
		{
			Test.TestTrue(TEXT("With the item in it"), Containers[0]->HasItem(Item, 1));
		}

		const TArray<AWorldItemActor*> Items = FindAt<AWorldItemActor>(World, DropSpot);

		if (Test.TestEqual(TEXT("What was dropped is there, once"), Items.Num(), 1))
		{
			Test.TestTrue(TEXT("And is the same item"), Items[0]->GetItemDefinition() == Item);
		}
	}
}

bool FNevergoneWorldStateTest::RunTest(const FString& Parameters)
{
	using namespace NevergoneWorldState;

	const TSharedRef<FLeft> Left = MakeShared<FLeft>();

	if (!AutomationOpenMap(LevelPath))
	{
		AddError(TEXT("Could not open Level_01"));

		return false;
	}

	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Left]() { Leave(*this, *Left); return true; }));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]()
	{
		AutomationOpenMap(LevelPath, true);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Left]() { ComeBack(*this, *Left); return true; }));

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
