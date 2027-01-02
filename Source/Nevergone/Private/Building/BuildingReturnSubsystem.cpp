// Copyright Xyzto Works

#include "Building/BuildingReturnSubsystem.h"

#include "Actors/ContainerActor.h"
#include "Audio/AudioSubsystem.h"
#include "Building/BuildingBody.h"
#include "Building/BuildingConfig.h"
#include "Building/BuildingHordeSubsystem.h"
#include "Building/BuildingRubble.h"
#include "Building/BuildingSubsystem.h"
#include "Characters/ExcursionSurvivorNPC.h"
#include "Characters/ExplorationEnemyCharacter.h"
#include "Characters/PlayerControllers/ExplorationEnemyController.h"
#include "Data/ExplorationEnemyDefinition.h"
#include "Level/WorldItemActor.h"
#include "Nevergone.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"

namespace
{
	// Between two looks for a good moment.
	constexpr float LookSeconds = 0.5f;

	// When a worse place, and then a worse moment, will do.
	constexpr float AnyPassage = 4.0f;
	constexpr float LongLook = 6.0f;

	// Not in a doorway.
	constexpr double FromDoor = 170.0;

	// From the middle of what lies on the floor to under what falls.
	constexpr double FromThings = 100.0;

	// Between the old place of a zombie and the new.
	constexpr double LeastMove = 450.0;

	// How tall somebody seen over a counter is.
	constexpr double EyesAt = 150.0;

	int32 CountItems(const AContainerActor& Container)
	{
		int32 Count = 0;

		for (const FInventoryEntry& Each : Container.GetItemEntries())
		{
			Count += Each.Quantity;
		}

		return Count;
	}
}

bool UBuildingReturnSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UBuildingReturnSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UBuildingReturnSubsystem, STATGROUP_Tickables);
}

void UBuildingReturnSubsystem::Begin()
{
	const UBuildingSubsystem* Building = UBuildingSubsystem::Get(this);

	Kind = Building && Building->IsBuilt() ? Building->GetPlan().Return : EBuildingReturn::Nothing;

	const FBuildingContainer* Planned = Kind == EBuildingReturn::Nothing ? nullptr : Building->GetPlan().FindMain();

	Main = Planned ? Building->Find<AContainerActor>(Planned->Name) : nullptr;

	if (!Main.IsValid())
	{
		return;
	}

	Step = EStep::Waiting;
	MainCount = CountItems(*Main);
	TakenHandle = Main->OnContentsChanged.AddUObject(this, &UBuildingReturnSubsystem::HandleTaken);

	UE_LOG(LogNevergone, Log, TEXT("[BuildingReturnSubsystem] The way back changes (%s) once %s is emptied of something"), *UEnum::GetValueAsString(Kind), *GetNameSafe(Main.Get()));
}

void UBuildingReturnSubsystem::HandleTaken()
{
	if (Step == EStep::Waiting && Main.IsValid() && CountItems(*Main) < MainCount)
	{
		Main->OnContentsChanged.Remove(TakenHandle);

		Step = EStep::Delay;
		Left = UBuildingConfig::Get()->Surprises.Delay;
	}
}

void UBuildingReturnSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	const APlayerController* Player = Step == EStep::None || Step == EStep::Done ? nullptr : GetWorld()->GetFirstPlayerController();
	const APawn* Body = Player ? Player->GetPawn() : nullptr;

	if (!Body)
	{
		return;
	}

	Left -= DeltaTime;

	// With the horde in, the way back has changed enough.
	if (const UBuildingHordeSubsystem* Horde = UBuildingHordeSubsystem::Get(this); Horde && Horde->IsHorde() && (Step == EStep::Looking || Step == EStep::Warned))
	{
		Step = EStep::Looking;
		return;
	}

	switch (Step)
	{
	case EStep::Waiting:
		// Nothing in it, or taken in a visit before: having been there is enough.
		if (MainCount == 0 && FVector::Dist2D(Body->GetActorLocation(), Main.IsValid() ? Main->GetActorLocation() : FVector::ZeroVector) < 200.0)
		{
			Step = EStep::Delay;
			Left = UBuildingConfig::Get()->Surprises.Delay;
		}
		break;

	case EStep::Delay:
		if (Left <= 0.0f)
		{
			Step = EStep::Looking;
			Looked = 0.0f;
		}
		break;

	case EStep::Looking:
		Looked += DeltaTime;

		if (Left <= 0.0f)
		{
			Left = LookSeconds;

			if (Look())
			{
				Step = EStep::Warned;
				Left = UBuildingConfig::Get()->Surprises.Warning;
			}
		}
		break;

	case EStep::Warned:
		if (Left <= 0.0f)
		{
			if (Happen())
			{
				Step = EStep::Done;
				UBuildingSubsystem::Get(this)->EndReturn();
			}
			else
			{
				// Somebody came too near. Another moment, and another sign.
				Step = EStep::Looking;
				Left = LookSeconds * 4.0f;
			}
		}
		break;

	default:
		break;
	}
}

// ---------------------------------------------------------------------------
// Where and when
// ---------------------------------------------------------------------------

TArray<FVector> UBuildingReturnSubsystem::FindWayOut() const
{
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	APawn* Body = Player ? Player->GetPawn() : nullptr;

	const UNavigationPath* Path = Body ? UNavigationSystemV1::FindPathToLocationSynchronously(GetWorld(), Body->GetNavAgentLocation(), FVector(UBuildingSubsystem::Get(this)->GetPlan().Start), Body) : nullptr;

	TArray<FVector> Way;

	if (!Path || !Path->IsValid() || Path->IsPartial())
	{
		return Way;
	}

	// A point for each step of it.
	for (int32 Index = 1; Index < Path->PathPoints.Num(); ++Index)
	{
		const FVector From = Path->PathPoints[Index - 1], To = Path->PathPoints[Index];
		const int32 Steps = FMath::Max(FMath::CeilToInt32(FVector::Dist(From, To) / 100.0), 1);

		for (int32 Each = 0; Each < Steps; ++Each)
		{
			Way.Add(FMath::Lerp(From, To, static_cast<double>(Each) / Steps));
		}
	}

	return Way;
}

bool UBuildingReturnSubsystem::IsUnseen(const FVector& Floor) const
{
	const float Unseen = UBuildingConfig::Get()->Surprises.Unseen;

	TArray<AActor*> Bodies;
	AExcursionSurvivorNPC::GatherSurvivorBodies(GetWorld(), Bodies);

	if (Bodies.ContainsByPredicate([&](const AActor* Each) { return FVector::Dist(Each->GetActorLocation(), Floor) < Unseen; }))
	{
		return false;
	}

	const APlayerController* Player = GetWorld()->GetFirstPlayerController();

	if (!Player || !Player->PlayerCameraManager)
	{
		return true;
	}

	const FVector Eyes = Player->PlayerCameraManager->GetCameraLocation();

	// Whichever way it looks, for it may turn. But windows may show it all of the
	// building: after a while, what is behind it will do.
	if (Looked > LongLook && ((Floor - Eyes).GetSafeNormal() | Player->PlayerCameraManager->GetCameraRotation().Vector()) < 0.2)
	{
		return true;
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(BuildingReturn), false, Player->GetPawn());

	for (const double Up : { 30.0, EyesAt })
	{
		if (!GetWorld()->LineTraceTestByObjectType(Eyes, Floor + FVector(0.0, 0.0, Up), FCollisionObjectQueryParams(ECC_WorldStatic), Params))
		{
			return false;
		}
	}

	return true;
}

bool UBuildingReturnSubsystem::IsClear(const FBox& Space) const
{
	const float Clear = UBuildingConfig::Get()->Surprises.Clear;

	TArray<AActor*> Bodies;
	AExcursionSurvivorNPC::GatherSurvivorBodies(GetWorld(), Bodies);

	for (const FBuildingZombie& Each : UBuildingSubsystem::Get(this)->GetPlan().Zombies)
	{
		if (AActor* Zombie = UBuildingSubsystem::Get(this)->Find(Each.Name); Zombie && Space.ExpandBy(60.0).IsInsideXY(Zombie->GetActorLocation()))
		{
			return false;
		}
	}

	// Nor on what somebody may have come for.
	const FBox Floor = Space.ExpandBy(FromThings);

	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if ((It->IsA<ABuildingBody>() || It->IsA<AWorldItemActor>()) && Floor.IsInsideXY(It->GetActorLocation()))
		{
			return false;
		}
	}

	return !Bodies.ContainsByPredicate([&](const AActor* Each) { return Space.ComputeSquaredDistanceToPoint(Each->GetActorLocation()) < FMath::Square(Clear); });
}

bool UBuildingReturnSubsystem::Look()
{
	if (Kind == EBuildingReturn::Move)
	{
		return LookForMove();
	}

	return LookForPassage();
}

bool UBuildingReturnSubsystem::LookForMove()
{
	const UBuildingSubsystem* Building = UBuildingSubsystem::Get(this);
	const FBuildingPlan& Plan = Building->GetPlan();
	const TArray<FVector> Way = FindWayOut();

	for (int32 Index = 0; Index + 1 < Way.Num(); ++Index)
	{
		const FVector& At = Way[Index];

		if (Plan.IsAtTheWayIn(FVector3f(At)) || !IsUnseen(At)
			|| Plan.Doors.ContainsByPredicate([&At](const FBuildingDoor& Each) { return FVector::Dist2D(FVector(Each.At), At) < FromDoor; }))
		{
			continue;
		}

		// Whoever is calm, out of sight and not already around there.
		const AExplorationEnemyCharacter* Nearest = nullptr;
		double Best = MAX_dbl;

		for (const FBuildingZombie& Each : Plan.Zombies)
		{
			const AExplorationEnemyCharacter* Zombie = Each.Duty == EBuildingDuty::Lying || Each.Duty == EBuildingDuty::Behind ? nullptr : Building->Find<AExplorationEnemyCharacter>(Each.Name);
			const double Far = Zombie ? FVector::Dist2D(Zombie->GetActorLocation(), At) : 0.0;

			if (!Zombie)
			{
				continue;
			}

			// Somebody is there already, and that is that way taken.
			if (Far < LeastMove)
			{
				Nearest = nullptr;
				break;
			}

			if (Zombie->GetBehaviorState() == EExplorationEnemyState::Patrol && Far < Best && IsUnseen(Zombie->GetActorLocation() - FVector(0.0, 0.0, Zombie->GetSimpleCollisionHalfHeight())))
			{
				Nearest = Zombie;
				Best = Far;
			}
		}

		if (Nearest)
		{
			Mover = Nearest->GetFName();
			Spot = At;

			// Its back to whoever comes: they see it before it sees them.
			SpotYaw = (Way[Index + 1] - At).Rotation().Yaw;

			Groan(Spot);
			return true;
		}
	}

	return false;
}

bool UBuildingReturnSubsystem::LookForPassage()
{
	const UBuildingSubsystem* Building = UBuildingSubsystem::Get(this);
	const TArray<FVector> Way = FindWayOut();

	int32 Best = INDEX_NONE;

	for (int32 Index = 0; Index < Building->GetPlan().Collapses.Num(); ++Index)
	{
		const ABuildingRubble* Each = Building->FindCollapse(Index);

		if (!Each || Each->HasFallen())
		{
			continue;
		}

		const FBox Space = Each->GetSpace();
		const FVector Floor(Space.GetCenter().X, Space.GetCenter().Y, Space.Min.Z);

		if (Kind == EBuildingReturn::Collapse ? !IsClear(Space) : !IsUnseen(Floor) || Building->GetPlan().IsAtTheWayIn(FVector3f(Floor)))
		{
			continue;
		}

		// One they would go by. After a while without, any.
		if (Way.ContainsByPredicate([&Space](const FVector& At) { return Space.IsInsideXY(At); }))
		{
			Best = Index;
			break;
		}

		if (Looked > AnyPassage)
		{
			Best = Index;
		}
	}

	if (Best == INDEX_NONE)
	{
		return false;
	}

	Passage = Best;

	const ABuildingRubble* There = Building->FindCollapse(Best);

	if (Kind == EBuildingReturn::Collapse)
	{
		There->Warn();
	}
	else
	{
		const FBox Space = There->GetSpace();

		Spot = FVector(Space.GetCenter().X, Space.GetCenter().Y, Space.Min.Z);
		Groan(Spot);
	}

	return true;
}

// ---------------------------------------------------------------------------
// The change
// ---------------------------------------------------------------------------

bool UBuildingReturnSubsystem::Happen()
{
	UBuildingSubsystem* Building = UBuildingSubsystem::Get(this);

	if (Kind == EBuildingReturn::Move)
	{
		AExplorationEnemyCharacter* Zombie = Building->Find<AExplorationEnemyCharacter>(Mover);
		AExplorationEnemyController* Brain = Zombie ? Cast<AExplorationEnemyController>(Zombie->GetController()) : nullptr;

		const FVector Up(0.0, 0.0, Zombie ? Zombie->GetSimpleCollisionHalfHeight() + 4.0 : 0.0);

		if (!Brain || Zombie->GetBehaviorState() != EExplorationEnemyState::Patrol || !IsUnseen(Spot) || !IsUnseen(Zombie->GetActorLocation() - Up)
			|| !Zombie->TeleportTo(Spot + Up, FRotator(0.0, SpotYaw, 0.0)))
		{
			return false;
		}

		Brain->TakePost();

		UE_LOG(LogNevergone, Log, TEXT("[BuildingReturnSubsystem] %s is now at %s"), *Mover.ToString(), *Spot.ToCompactString());
		return true;
	}

	ABuildingRubble* There = Building->FindCollapse(Passage);

	if (!There)
	{
		return false;
	}

	if (Kind == EBuildingReturn::Collapse)
	{
		if (!IsClear(There->GetSpace()))
		{
			return false;
		}

		There->Fall(false);
		return true;
	}

	if (!IsUnseen(Spot))
	{
		return false;
	}

	const int32 Count = UBuildingConfig::Get()->Surprises.Infest;
	const FVector Along = There->GetActorForwardVector();

	for (int32 Index = 0; Index < Count; ++Index)
	{
		// Along the passage, each looking its own way.
		const float Side = Count > 1 ? 2.0f * Index / (Count - 1) - 1.0f : 0.0f;

		FBuildingZombie New;
		New.Name = *FString::Printf(TEXT("Zombie_%d_Back%d"), FMath::Abs(Building->GetPlan().Seed), Index + 1);
		New.At = FVector3f(Spot + Along * Side * 90.0);
		New.Yaw = There->GetActorRotation().Yaw + (Side < 0.0f ? 180.0f : 0.0f);
		New.Room = Building->GetPlan().FindRoom(FVector2f(New.At.X, New.At.Y));

		Building->AddZombie(New);
	}

	UE_LOG(LogNevergone, Log, TEXT("[BuildingReturnSubsystem] %d more at %s"), Count, *Spot.ToCompactString());
	return true;
}

void UBuildingReturnSubsystem::Groan(const FVector& Floor) const
{
	const FBuildingZombie Any;

	const UClass* Class = UBuildingSubsystem::Get(this)->FindZombieClass(Any);
	const AExplorationEnemyCharacter* Body = Class ? Class->GetDefaultObject<AExplorationEnemyCharacter>() : nullptr;
	const UExplorationEnemyDefinition* Definition = Body ? Body->GetDefinition() : nullptr;

	UAudioSubsystem* Audio = GetWorld()->GetGameInstance() ? GetWorld()->GetGameInstance()->GetSubsystem<UAudioSubsystem>() : nullptr;

	if (Audio && Definition && Definition->SuspicionSignal.Sound)
	{
		Audio->PlaySFXAtLocation(Definition->SuspicionSignal.Sound, Floor + FVector(0.0, 0.0, EyesAt));
	}
}
