// Copyright Xyzto Works

#include "Building/BuildingLeft.h"

#include "Actors/ContainerActor.h"
#include "Actors/Door.h"
#include "Actors/ExcursionDevice.h"
#include "Actors/KnockableProp.h"
#include "Building/BuildingConfig.h"
#include "Building/BuildingRubble.h"
#include "Building/BuildingSubsystem.h"
#include "Characters/ExcursionSurvivorNPC.h"
#include "Characters/ExplorationEnemyCharacter.h"
#include "Data/ItemDefinition.h"
#include "Level/WorldItemActor.h"
#include "Nevergone.h"
#include "World/InventorySubsystem.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace
{
	FVector3f GetFloor(const APawn& Body)
	{
		return FVector3f(Body.GetNavAgentLocation());
	}
}

TArray<uint8> FBuildingLeft::Pack() const
{
	return BuildingBytes::Pack(*StaticStruct(), this);
}

FBuildingLeft FBuildingLeft::Unpack(const TArray<uint8>& Packed)
{
	FBuildingLeft Left;

	BuildingBytes::Unpack(*StaticStruct(), &Left, Packed);

	return Left;
}

FBuildingLeft FBuildingLeft::Read(UWorld& World, FBuildingPlan& OutPlan)
{
	const UBuildingSubsystem& Building = *World.GetSubsystem<UBuildingSubsystem>();

	FBuildingPlan& Plan = OutPlan;
	Plan = Building.GetPlan();

	FBuildingLeft Left;
	Left.bVisited = true;

	// --- Who is in it ---

	for (FBuildingZombie& Each : Plan.Zombies)
	{
		const AExplorationEnemyCharacter* Body = Building.Find<AExplorationEnemyCharacter>(Each.Name);

		if (!Body || Each.bDead)
		{
			continue;
		}

		Each.bDead = Body->GetBehaviorState() == EExplorationEnemyState::Dead;

		const FVector3f At = GetFloor(*Body);

		// Nobody waits where the next one comes in.
		if (!Each.bDead && (Body->GetBehaviorState() == EExplorationEnemyState::Lying || Plan.IsAtTheWayIn(At)))
		{
			continue;
		}

		Each.At = At;
		Each.Yaw = Body->GetActorRotation().Yaw;

		// The way back that changed gave it a post.
		if (Body->GetRound().IsEmpty())
		{
			Each.Round.Reset();
			Each.Pauses.Reset();
		}

		if (Each.Duty == EBuildingDuty::Lying)
		{
			Each.Duty = EBuildingDuty::Guard;
		}
	}

	for (int32 Index = 0; Index < Plan.Marks.Num(); ++Index)
	{
		FBuildingMark& Mark = Plan.Marks[Index];
		const FName Name = UBuildingSubsystem::GetMarkName(Plan, Index);

		if (Mark.Kind == TEXT("Survivor"))
		{
			if (const AExcursionSurvivorNPC* Body = Building.Find<AExcursionSurvivorNPC>(Name))
			{
				Mark.At = GetFloor(*Body);
				Mark.Yaw = Body->GetActorRotation().Yaw;

				// Nobody waits there any more. The floor tells what happened.
				if (Body->GetSurvivorState() == EExcursionSurvivorState::Dead)
				{
					Mark.Kind = TEXT("Body");
				}
			}
		}
		else if (const AKnockableProp* Prop = Building.Find<AKnockableProp>(Name); Prop && Prop->HasMoved())
		{
			Left.Props.Add({ Name, Prop->GetActorTransform() });
		}
		else if (const AExcursionDevice* Device = Building.Find<AExcursionDevice>(Name); Device && Device->IsOn())
		{
			Left.Running.Add(Name);
		}
	}

	// --- What is in it ---

	for (int32 Index = 0; Index < Plan.Collapses.Num(); ++Index)
	{
		const ABuildingRubble* Rubble = Building.FindCollapse(Index);

		Plan.Collapses[Index].bFallen = Rubble && Rubble->HasFallen();
	}

	for (const FBuildingDoor& Each : Plan.Doors)
	{
		if (const ADoor* Door = Building.Find<ADoor>(Each.Name))
		{
			Left.Doors.Add({ Each.Name, Door->GetState(), Door->GetSwing() });
		}
	}

	for (const FBuildingContainer& Each : Plan.Containers)
	{
		if (const AContainerActor* Container = Building.Find<AContainerActor>(Each.Name))
		{
			Left.Containers.Add({ Each.Name, Container->GetLock() > 0, Container->IsSearched(), Container->GetItemEntries() });
		}
	}

	for (TActorIterator<AWorldItemActor> It(&World); It; ++It)
	{
		if (UItemDefinition* Item = It->GetItemDefinition())
		{
			Left.Items.Add({ Item, It->GetWear(), It->GetActorLocation(), It->GetActorRotation() });
		}
	}

	return Left;
}

void FBuildingLeft::PutBack(UWorld& World) const
{
	if (!bVisited)
	{
		return;
	}

	const UBuildingSubsystem& Building = *World.GetSubsystem<UBuildingSubsystem>();

	for (const FBuildingLeftDoor& Each : Doors)
	{
		if (ADoor* Door = Building.Find<ADoor>(Each.Name))
		{
			Door->PutBack(Each.State, Each.Swing);
		}
	}

	for (const FBuildingLeftProp& Each : Props)
	{
		if (AKnockableProp* Prop = Building.Find<AKnockableProp>(Each.Name))
		{
			Prop->PutBack(Each.Where);
		}
	}

	for (const FName Name : Running)
	{
		if (AExcursionDevice* Device = Building.Find<AExcursionDevice>(Name))
		{
			Device->LeaveOn();
		}
	}

	UInventorySubsystem* Inventory = World.GetGameInstance()->GetSubsystem<UInventorySubsystem>();

	for (const FBuildingLeftItem& Each : Items)
	{
		if (UItemDefinition* Item = Inventory ? Each.Item.LoadSynchronous() : nullptr)
		{
			Inventory->SpawnWorldItem(Item, Each.At, Each.Turn, Each.Wear);
		}
	}

	// A key that was taken away without a use is back where it was: nobody is
	// left shut in for good.
	const FBuildingLoose* Key = UBuildingConfig::Get()->Loose.Find(TEXT("RoomKey"));

	const bool bLocked = Doors.ContainsByPredicate([](const FBuildingLeftDoor& Each) { return Each.State == EDoorState::Locked; });

	if (Key && Inventory && bLocked && !Items.ContainsByPredicate([Key](const FBuildingLeftItem& Each) { return Each.Item == Key->Item; }))
	{
		for (const FBuildingMark& Mark : Building.GetPlan().Marks)
		{
			if (Mark.What == TEXT("RoomKey"))
			{
				Inventory->SpawnWorldItem(Key->Item.LoadSynchronous(), FVector(Mark.At), FRotator(0.0, Mark.Yaw, 0.0), 0);
			}
		}
	}

	UE_LOG(LogNevergone, Log, TEXT("[BuildingLeft] Put back as it was left: %d doors, %d fallen things, %d running, %d items on the floor"),
		Doors.Num(), Props.Num(), Running.Num(), Items.Num());
}
