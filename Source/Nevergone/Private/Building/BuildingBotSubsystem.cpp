// Copyright Xyzto Works

#include "Building/BuildingBotSubsystem.h"

#include "Actors/ContainerActor.h"
#include "Actors/Door.h"
#include "ActorComponents/ExcursionPistolComponent.h"
#include "ActorComponents/ExplorationModeComponent.h"
#include "ActorComponents/ExplorationPerceptionComponent.h"
#include "Building/BuildingHordeSubsystem.h"
#include "Building/BuildingReturnSubsystem.h"
#include "Building/BuildingSubsystem.h"
#include "Characters/CharacterBase.h"
#include "Characters/ExcursionSurvivorNPC.h"
#include "Characters/ExplorationEnemyCharacter.h"
#include "Characters/PlayerControllers/ExplorationEnemyController.h"
#include "Cycle/CyclePlaceSubsystem.h"
#include "Data/ExplorationEnemyDefinition.h"
#include "Data/ItemDefinition.h"
#include "EngineTools/NavReach.h"
#include "Interfaces/Interactable.h"
#include "Level/WorldItemActor.h"
#include "Nevergone.h"
#include "World/ExcursionEncounterSubsystem.h"

#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "JsonObjectConverter.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "Perception/AISense_Hearing.h"
#include "Perception/AISense_Sight.h"

namespace
{
	// Within this of a point of the route, the next one.
	constexpr double BotClose = 25.0;

	// A door this near on the route is opened.
	constexpr double BotDoorReach = 130.0;
	constexpr double BotLeafReach = 220.0;
	constexpr int32 BotMostClosed = 10;

	// Less than this ahead in that long is being stuck.
	constexpr double BotAhead = 40.0;
	constexpr float BotStuckSeconds = 2.0f;

	// Stuck this many times on the way to the same goal, it is put there.
	constexpr int32 BotTries = 3;

	// No walk lasts this long.
	constexpr double BotMostSeconds = 900.0;

	// The leaves it opens take their floor from the paths.
	constexpr float BotRouteSeconds = 1.0f;
}

bool UBuildingBotSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	FString Path;

	return Super::ShouldCreateSubsystem(Outer) && FParse::Value(FCommandLine::Get(), TEXT("BuildingBot="), Path);
}

bool UBuildingBotSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game;
}

TStatId UBuildingBotSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UBuildingBotSubsystem, STATGROUP_Tickables);
}

FVector UBuildingBotSubsystem::Feet() const
{
	return Body->GetActorLocation() - FVector(0.0, 0.0, Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
}

bool UBuildingBotSubsystem::IsInDoorway() const
{
	for (TActorIterator<ADoor> It(GetWorld()); It; ++It)
	{
		if (It->IsInDoorway(Body.Get()))
		{
			return true;
		}
	}

	return false;
}

void UBuildingBotSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	const UWorld* World = GetWorld();
	const UCyclePlaceSubsystem* Place = World->GetSubsystem<UCyclePlaceSubsystem>();

	if (Report.bDone || !Place || !Place->IsReady())
	{
		return;
	}

	if (!bPrepared)
	{
		Prepare();
		return;
	}

	const UBuildingReturnSubsystem* Return = World->GetSubsystem<UBuildingReturnSubsystem>();

	if (Report.ReturnLap < 0 && Return->IsDone())
	{
		Report.ReturnLap = Lap;
		Report.ReturnSeconds = World->GetTimeSeconds() - TookAt;

		// There may be more of them.
		Quiet();

		// The way it was going by may be shut.
		if (!Route.IsEmpty())
		{
			FindRoute(Going.At);
		}
	}

	// The paths wait for every door to have begun.
	if (World->GetTimeSeconds() < 1.0)
	{
		return;
	}

	if (World->GetTimeSeconds() > BotMostSeconds)
	{
		UE_LOG(LogNevergone, Error, TEXT("[BuildingBotSubsystem] It never ends: on the way to %s at %s"), *Going.Name.ToString(), Body.IsValid() ? *Feet().ToCompactString() : TEXT("-"));
		Finish();
		return;
	}

	if (!Body.IsValid())
	{
		UE_LOG(LogNevergone, Error, TEXT("[BuildingBotSubsystem] The body is gone"));
		Finish();
		return;
	}

	if (bShooting)
	{
		Shoot();
		return;
	}

	if (bRunning)
	{
		WatchRun();

		if (Report.bDone)
		{
			return;
		}
	}

	Walked += FVector::Dist2D(Last, Feet());
	Last = Feet();

	Watch();

	if (Route.IsEmpty())
	{
		Choose();
		return;
	}

	Walk(DeltaTime);
}

void UBuildingBotSubsystem::Prepare()
{
	UWorld* World = GetWorld();

	const APlayerController* Player = World->GetFirstPlayerController();

	Body = Player ? Cast<ACharacterBase>(Player->GetPawn()) : nullptr;

	if (!Body.IsValid())
	{
		return;
	}

	const UBuildingSubsystem* Building = UBuildingSubsystem::Get(this);

	Plan = Building->GetPlan();

	Report.Version = Plan.Version.ToString();
	Report.Seed = Plan.Seed;
	Report.bReserve = Plan.bReserve;
	Report.BuildSeconds = Building->GetBuildSeconds();
	Report.PathSeconds = Building->GetPathSeconds();
	Report.WalkSpeed = Body->GetCharacterMovement()->GetMaxSpeed();
	Report.Containers = Plan.Containers.Num();

	// Who waits to be found is not walked round by a path: the plan sees to it that
	// there is room.
	for (TActorIterator<AExcursionSurvivorNPC> It(World); It; ++It)
	{
		Body->GetCapsuleComponent()->IgnoreActorWhenMoving(*It, true);

		// Nor does it come to talk.
		if (AController* Mind = It->GetController())
		{
			Mind->SetActorTickEnabled(false);
		}
	}

	Quiet();

	int32 Shots = 0;

	if (FParse::Value(FCommandLine::Get(), TEXT("BuildingShots="), Shots))
	{
		ShotsWanted = Shots;
		FParse::Value(FCommandLine::Get(), TEXT("BuildingShotsStay="), StayAfter);
		Report.Shots = 0;

		GetWorld()->GetSubsystem<UExcursionEncounterSubsystem>()->OnCaptureResolved.AddWeakLambda(this, [this](const ACharacter* Victim, const AExplorationEnemyCharacter*, EExcursionCaptureOutcome Outcome)
		{
			Report.Bites += Victim == Body.Get() && Outcome == EExcursionCaptureOutcome::Infected ? 1 : 0;
		});
	}

	if (Plan.Return != EBuildingReturn::Nothing)
	{
		Report.Return = StaticEnum<EBuildingReturn>()->GetNameStringByValue(static_cast<int64>(Plan.Return));
	}

	bPrepared = true;

	BeginLap();
}

void UBuildingBotSubsystem::Quiet()
{
	int32 Zombies = 0;

	for (TActorIterator<AExplorationEnemyCharacter> It(GetWorld()); It; ++It)
	{
		++Zombies;

		It->GetCapsuleComponent()->IgnoreActorWhenMoving(Body.Get(), true);
		Body->GetCapsuleComponent()->IgnoreActorWhenMoving(*It, true);

		if (UExplorationPerceptionComponent* Senses = It->GetController() ? It->GetController()->FindComponentByClass<UExplorationPerceptionComponent>() : nullptr)
		{
			Senses->SetSenseEnabled(UAISense_Sight::StaticClass(), false);
			Senses->SetSenseEnabled(UAISense_Hearing::StaticClass(), false);
			Senses->SetComponentTickEnabled(false);
		}
	}

	Report.Zombies = Zombies;
}

void UBuildingBotSubsystem::Wake()
{
	for (TActorIterator<AExplorationEnemyCharacter> It(GetWorld()); It; ++It)
	{
		It->GetCapsuleComponent()->IgnoreActorWhenMoving(Body.Get(), false);
		Body->GetCapsuleComponent()->IgnoreActorWhenMoving(*It, false);

		if (UExplorationPerceptionComponent* Senses = It->GetController() ? It->GetController()->FindComponentByClass<UExplorationPerceptionComponent>() : nullptr)
		{
			Senses->SetSenseEnabled(UAISense_Sight::StaticClass(), true);
			Senses->SetSenseEnabled(UAISense_Hearing::StaticClass(), true);
			Senses->SetComponentTickEnabled(true);
		}
	}
}

void UBuildingBotSubsystem::Shoot()
{
	UExcursionPistolComponent* Pistol = Body->FindComponentByClass<UExcursionPistolComponent>();

	if (!Pistol)
	{
		UE_LOG(LogNevergone, Error, TEXT("[BuildingBotSubsystem] No pistol"));
		Finish();
		return;
	}

	if (Report.Shots < ShotsWanted.GetValue())
	{
		Pistol->SetDrawn(true);

		// Up, at nobody: what is measured is the price.
		Report.Shots += Pistol->FireAt(Body->GetActorLocation() + Body->GetActorForwardVector() * 300.0 + FVector(0.0, 0.0, 400.0)) ? 1 : 0;

		return;
	}

	LastShotAt = LastShotAt > 0.0 ? LastShotAt : GetWorld()->GetTimeSeconds();

	if (GetWorld()->GetTimeSeconds() < LastShotAt + StayAfter)
	{
		return;
	}

	bShooting = false;
	bRunning = true;
	RunBegan = GetWorld()->GetTimeSeconds();

	Pistol->SetDrawn(false);

	Wake();

	if (UExplorationModeComponent* Mode = Body->FindComponentByClass<UExplorationModeComponent>())
	{
		Mode->Input_SprintPressed();
	}
}

void UBuildingBotSubsystem::WatchRun()
{
	const UBuildingHordeSubsystem* Horde = UBuildingHordeSubsystem::Get(this);
	const UExcursionEncounterSubsystem* Encounter = GetWorld()->GetSubsystem<UExcursionEncounterSubsystem>();

	Report.RunSeconds = GetWorld()->GetTimeSeconds() - RunBegan;
	Report.Outsiders = Horde->CountBorn();

	if (Encounter->HasPlayerDied())
	{
		Finish();
	}
	// Held: that is not being stuck.
	else if (Encounter->IsInCapture(Body.Get()))
	{
		SinceMark = 0.0f;
	}
}

void UBuildingBotSubsystem::BeginLap()
{
	const UBuildingSubsystem* Building = UBuildingSubsystem::Get(this);

	Goals.Reset();
	Route.Reset();
	bLeaving = false;

	for (const FBuildingContainer& Each : Plan.Containers)
	{
		if (Lap > 0 || Each.bMain)
		{
			Goals.Add({ Each.Name, FVector(Each.Stand), true });
		}
	}

	for (const FBuildingDoor& Each : Plan.Doors)
	{
		ADoor* Door = Building->Find<ADoor>(Each.Name);

		if (!Door || !Door->IsLatched())
		{
			continue;
		}

		// From the other side it stays shut: no way goes through it until its
		// bolt is drawn.
		Door->SetOnPaths(false);

		if (Lap > 0)
		{
			Goals.Add({ Each.Name, FVector(Each.At) + FRotator(0.0, Each.Yaw, 0.0).Vector() * (Each.Latch * 100.0), false, Door });
		}
	}

	// The key first, and behind it whoever waits to be found.
	for (const FBuildingMark& Each : Plan.Marks)
	{
		if (Lap > 0 && Each.What == TEXT("RoomKey"))
		{
			Report.bLocked = true;
			Goals.Add({ Each.What, FVector(Each.At), false, nullptr, true });
		}
		else if (Lap > 0 && Each.Kind == TEXT("Survivor"))
		{
			Goals.Add({ Each.Kind, FVector(Each.At) });
		}
	}

	Body->TeleportTo(FVector(Plan.Start) + FVector(0.0, 0.0, Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 4.0), FRotator(0.0, Plan.StartYaw, 0.0));

	LapBegan = GetWorld()->GetTimeSeconds();
	Walked = 0.0;
	Last = Feet();
}

bool UBuildingBotSubsystem::FindRoute(const FVector& To)
{
	const UNavigationPath* Path = FindPath(To);

	SinceRoute = 0.0f;

	if (!Path)
	{
		return false;
	}

	Route = Path->PathPoints;

	// The first one is where it stands.
	Route.RemoveAt(0);

	return true;
}

bool UBuildingBotSubsystem::CloseLeaf()
{
	ADoor* Nearest = nullptr;
	double Best = BotLeafReach;

	for (TActorIterator<ADoor> It(GetWorld()); It; ++It)
	{
		const double Distance = FVector::Dist2D(It->GetActorLocation(), Body->GetActorLocation());

		if (It->GetState() == EDoorState::Open && Distance < Best)
		{
			Nearest = *It;
			Best = Distance;
		}
	}

	if (!Nearest || Report.DoorsClosed >= BotMostClosed)
	{
		return false;
	}

	IInteractable::Execute_Interact(Nearest, Body.Get());

	++Report.DoorsClosed;

	return Nearest->GetState() != EDoorState::Open;
}

const UNavigationPath* UBuildingBotSubsystem::FindPath(const FVector& To) const
{
	// Whoever stands at a shelf is closer to it than the paths go.
	const FVector Near(80.0, 80.0, 150.0);

	FVector From, Goal;

	if (!NevergoneNav::ProjectToNavMesh(Body.Get(), Feet(), Near, From) || !NevergoneNav::ProjectToNavMesh(Body.Get(), To, Near, Goal))
	{
		return nullptr;
	}

	const UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(GetWorld(), From, Goal, Body.Get());

	return Path && Path->IsValid() && !Path->IsPartial() && Path->PathPoints.Num() > 1 ? Path : nullptr;
}

void UBuildingBotSubsystem::Choose()
{
	Tries = 0;
	SinceMark = 0.0f;
	Mark = Feet();

	int32 Nearest = INDEX_NONE;
	double Shortest = MAX_dbl;

	for (int32 Index = 0; Index < Goals.Num(); ++Index)
	{
		const UNavigationPath* Path = FindPath(Goals[Index].At);

		if (Path && Path->GetPathLength() < Shortest)
		{
			Shortest = Path->GetPathLength();
			Nearest = Index;
		}
	}

	if (Nearest != INDEX_NONE)
	{
		Going = Goals[Nearest];
		Goals.RemoveAt(Nearest);
		FindRoute(Going.At);
		return;
	}

	// Shut in by the leaf it opened.
	if (!Goals.IsEmpty() && CloseLeaf())
	{
		Choose();
		return;
	}

	for (const FGoal& Each : Goals)
	{
		Report.NoWay.Add(Each.Name.ToString());
	}

	Goals.Reset();

	// Out, by the nearest of the ways there are.
	bLeaving = true;

	for (const FBuildingDoor& Each : Plan.Doors)
	{
		if (!Each.bExit)
		{
			continue;
		}

		const FVector Inside = FVector(Each.At) - FRotator(0.0, Each.Yaw, 0.0).Vector() * 110.0;
		const UNavigationPath* Path = FindPath(Inside);

		if (Path && Path->GetPathLength() < Shortest)
		{
			Shortest = Path->GetPathLength();
			Going = { Each.Name, Inside };
		}
	}

	if (Shortest == MAX_dbl && CloseLeaf())
	{
		Choose();
		return;
	}

	if (Shortest == MAX_dbl || !FindRoute(Going.At))
	{
		Report.NoWay.Add(TEXT("Exit"));
		Finish();
	}
}

void UBuildingBotSubsystem::Walk(float DeltaTime)
{
	SinceRoute += DeltaTime;
	SinceMark += DeltaTime;

	while (!Route.IsEmpty() && FVector::Dist2D(Route[0], Feet()) < BotClose)
	{
		Route.RemoveAt(0);
	}

	if (Route.IsEmpty())
	{
		Arrive();
		return;
	}

	const FVector Way = (Route[0] - Feet()).GetSafeNormal2D();

	// The doors it is about to go through.
	const FVector Middle = Body->GetActorLocation();
	const FVector Next = Middle + Way * FMath::Min(BotDoorReach, FVector::Dist2D(Route[0], Feet()) + BotClose);

	if (ADoor* Door = ADoor::FindClosedDoorBetween(GetWorld(), Middle, Next))
	{
		const bool bLocked = Door->IsLocked();

		IInteractable::Execute_Interact(Door, Body.Get());

		Report.bUnlocked |= bLocked && !Door->IsLocked();

		++Report.DoorsOpened;
	}

	if (FVector::Dist2D(Mark, Feet()) > BotAhead)
	{
		Mark = Feet();
		SinceMark = 0.0f;
	}
	else if (SinceMark > BotStuckSeconds)
	{
		// What is in the way, a step ahead.
		const FVector From = Body->GetActorLocation();
		const FVector Step = Route.IsEmpty() ? FVector::ZeroVector : (Route[0] - Feet()).GetSafeNormal2D() * 25.0;

		FCollisionQueryParams Params(SCENE_QUERY_STAT(BuildingBot), false, Body.Get());

		for (TActorIterator<AExplorationEnemyCharacter> It(GetWorld()); It; ++It)
		{
			Params.AddIgnoredActor(*It);
		}

		FHitResult Hit;

		GetWorld()->SweepSingleByChannel(Hit, From, From + Step, FQuat::Identity, ECC_Pawn, Body->GetCapsuleComponent()->GetCollisionShape(-1.0f), Params);

		Report.Stuck.Add(FString::Printf(TEXT("%s, for %s, against %s of %s at %s, next %s"), *Feet().ToCompactString(), *Going.Name.ToString(),
			*GetNameSafe(Hit.GetComponent()), *GetNameSafe(Hit.GetActor()), *Hit.ImpactPoint.ToCompactString(),
			Route.IsEmpty() ? TEXT("-") : *Route[0].ToCompactString()));

		SinceMark = 0.0f;

		// Somebody in the way is what it is there for.
		if (bRunning)
		{
			FindRoute(Going.At);
		}
		else if (++Tries >= BotTries)
		{
			Body->TeleportTo(Going.At + FVector(0.0, 0.0, Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 4.0), Body->GetActorRotation());
			Arrive();
			return;
		}
	}

	// Not between the two sides of a door: from there the paths begin wherever.
	// Unless its leaf came in the way.
	if (SinceRoute > BotRouteSeconds && (!IsInDoorway() || SinceMark > BotRouteSeconds))
	{
		if (!FindRoute(Going.At) && SinceMark > BotRouteSeconds && CloseLeaf())
		{
			FindRoute(Going.At);
		}
	}

	Body->AddMovementInput(Way);
}

void UBuildingBotSubsystem::Arrive()
{
	Route.Reset();

	if (Going.bContainer && Lap > 0)
	{
		++Report.Reached;
	}

	// One thing out of the main container, for what waits for it.
	AContainerActor* Container = Lap == 0 && Going.bContainer ? UBuildingSubsystem::Get(this)->Find<AContainerActor>(Going.Name) : nullptr;

	if (Container && !Container->GetItemEntries().IsEmpty())
	{
		TArray<int32> Wear;
		Container->ProvideTransfer(Container->GetItemEntries()[0].Definition.LoadSynchronous(), 1, Wear);

		TookAt = GetWorld()->GetTimeSeconds();
	}

	if (ShotsWanted.IsSet() && Lap == 0 && Going.bContainer)
	{
		bShooting = true;
		return;
	}

	if (ADoor* Door = Going.Bolted.Get())
	{
		Door->SetOnPaths(true);

		// Held, it only draws the bolt.
		if (Door->CanInteractHold(Body.Get()))
		{
			Door->InteractHold(Body.Get());
		}

		Report.BoltsDrawn += Door->IsLatched() ? 0 : 1;
	}

	if (Going.bItem)
	{
		for (TActorIterator<AWorldItemActor> It(GetWorld()); It; ++It)
		{
			if (FVector::Dist2D(It->GetActorLocation(), Going.At) < 30.0)
			{
				IInteractable::Execute_Interact(*It, Body.Get());
				break;
			}
		}

		for (const FBuildingDoor& Each : Plan.Doors)
		{
			if (ADoor* Door = Each.bLocked ? UBuildingSubsystem::Get(this)->Find<ADoor>(Each.Name) : nullptr)
			{
				Door->SetOnPaths(true);
			}
		}
	}

	if (!bLeaving)
	{
		return;
	}

	if (bRunning)
	{
		Report.bAlive = true;

		Finish();
		return;
	}

	const float Seconds = GetWorld()->GetTimeSeconds() - LapBegan;

	if (Lap == 0)
	{
		Report.MainSeconds = Seconds;
		Report.MainMetres = Walked / 100.0;
		Report.Seers = Seen.Num();

		++Lap;

		BeginLap();
		return;
	}

	Report.TourSeconds = Seconds;
	Report.TourMetres = Walked / 100.0;
	Report.bDone = true;

	Finish();
}

void UBuildingBotSubsystem::Watch()
{
	if (Lap > 0)
	{
		return;
	}

	const FVector At = Body->GetActorLocation() + FVector(0.0, 0.0, 40.0);

	for (TActorIterator<AExplorationEnemyCharacter> It(GetWorld()); It; ++It)
	{
		const UExplorationEnemyDefinition* Kind = It->GetDefinition();

		if (!Kind || Seen.Contains(It->GetFName()))
		{
			continue;
		}

		const FVector Eyes = It->GetPawnViewLocation();
		const FVector To = At - Eyes;

		if (To.Size() > Kind->SightRadius || FVector::DotProduct(To.GetSafeNormal2D(), It->GetActorForwardVector()) < FMath::Cos(FMath::DegreesToRadians(Kind->SightHalfAngleDegrees)))
		{
			continue;
		}

		FCollisionQueryParams Params(SCENE_QUERY_STAT(BuildingBotSight), false, Body.Get());
		Params.AddIgnoredActor(*It);

		if (!GetWorld()->LineTraceTestByChannel(Eyes, At, ECC_Visibility, Params))
		{
			Seen.Add(It->GetFName());
		}
	}
}

void UBuildingBotSubsystem::Finish()
{
	FString Path;
	FString Text;

	FParse::Value(FCommandLine::Get(), TEXT("BuildingBot="), Path);

	if (!FJsonObjectConverter::UStructToJsonObjectString(Report, Text) || !FFileHelper::SaveStringToFile(Text, *Path))
	{
		UE_LOG(LogNevergone, Error, TEXT("[BuildingBotSubsystem] Could not write %s"), *Path);
	}

	UE_LOG(LogNevergone, Log, TEXT("[BuildingBotSubsystem] Done"));

	// Told once: the game takes some frames to close.
	Report.bDone = true;

	FPlatformMisc::RequestExit(false);
}
