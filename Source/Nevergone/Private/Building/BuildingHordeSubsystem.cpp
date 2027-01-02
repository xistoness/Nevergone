// Copyright Xyzto Works

#include "Building/BuildingHordeSubsystem.h"

#include "Building/BuildingConfig.h"
#include "Building/BuildingSubsystem.h"
#include "Characters/ExplorationEnemyCharacter.h"
#include "Characters/PlayerControllers/ExplorationEnemyController.h"
#include "EngineTools/NavReach.h"
#include "Nevergone.h"
#include "World/ExcursionEncounterSubsystem.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"

namespace
{
	// Seconds from the street to the floor: pushing through, and the fall.
	constexpr float ThroughSeconds = 0.9f;
	constexpr float FallSeconds = 0.4f;

	// From the middle of the wall to where its feet are, before and after.
	constexpr double OutsideBy = 210.0;
	constexpr double InsideBy = 40.0;

	// How far from under the opening the floor somebody lands on may be.
	constexpr double LandReach = 200.0;

	// Nobody comes by a way somebody is still coming by.
	constexpr double SameWay = 120.0;

	// With nowhere to come in by, this long until the next look.
	constexpr float LookAgain = 0.5f;

	// How far from head to feet one on the floor is.
	constexpr double BodyLength = 190.0;

	constexpr double StoreyUp = 300.0;

	const TCHAR* WindowKinds[] = { TEXT("Window"), TEXT("ShopWindow"), TEXT("HighWindow") };

	const FName HoleName(TEXT("Floor_Broken"));

	FVector2f Across(const FVector3f& At) { return FVector2f(At.X, At.Y); }

	void PlaySound(const UObject* Context, FName Name, const FVector& At)
	{
		const UBuildingConfig* Config = UBuildingConfig::Get();

		if (USoundBase* Sound = Config ? Config->Sounds.FindRef(Name).LoadSynchronous() : nullptr)
		{
			UGameplayStatics::PlaySoundAtLocation(Context, Sound, At, 1.0f, FMath::FRandRange(0.94f, 1.06f));
		}
	}
}

// ---------------------------------------------------------------------------
// BuildingHorde
// ---------------------------------------------------------------------------

TArray<FBuildingEntry> BuildingHorde::FindEntries(const FBuildingPlan& Plan, float FromExit)
{
	TArray<FBuildingEntry> Windows, Holes;

	const auto IsGood = [&](const FVector& At, int32 Room)
	{
		if (!Plan.Rooms.IsValidIndex(Room) || Plan.Rooms[Room].bShut || Plan.Rooms[Room].bRefuge)
		{
			return false;
		}

		return !Plan.Doors.ContainsByPredicate([&](const FBuildingDoor& Each) { return Each.bExit && FVector::Dist2D(FVector(Each.At), At) < FromExit; });
	};

	for (const FBuildingPiece& Piece : Plan.Pieces)
	{
		FBuildingEntry Entry;
		Entry.Piece = Piece.At;

		for (const TCHAR* Kind : WindowKinds)
		{
			if (Piece.Piece == *FString::Printf(TEXT("%s_Frame"), Kind))
			{
				Entry.Kind = Kind;
			}
		}

		if (!Entry.Kind.IsNone())
		{
			// What looks outside has its +X there.
			Entry.Way = -FRotator(0.0, Piece.Turn.Yaw, 0.0).Vector();
			Entry.At = FVector(Piece.At);

			const FVector Inside = Entry.At + Entry.Way * 60.0;

			Entry.Room = Plan.FindRoom(FVector2f(Inside.X, Inside.Y));

			const FVector Outside = Entry.At - Entry.Way * 60.0;

			if (Plan.FindRoom(FVector2f(Outside.X, Outside.Y)) == INDEX_NONE && IsGood(Inside, Entry.Room))
			{
				Windows.Add(Entry);
			}
		}
		// Of the roof: the floor is never broken.
		else if (Piece.Piece == HoleName && Piece.At.Z > StoreyUp * 0.5)
		{
			Entry.At = FVector(Piece.At) + FRotator(0.0, Piece.Turn.Yaw, 0.0).RotateVector(FVector(150.0, 150.0, 0.0));
			Entry.Room = Plan.FindRoom(FVector2f(Entry.At.X, Entry.At.Y));

			if (IsGood(Entry.At, Entry.Room))
			{
				Holes.Add(Entry);
			}
		}
	}

	Windows.Append(Holes);

	return Windows;
}

int32 BuildingHorde::CountBrought(const FBuildingHorde& Numbers, int32 Shots)
{
	return Shots <= 0 ? 0 : Numbers.Brought.IsValidIndex(Shots - 1) ? Numbers.Brought[Shots - 1] : INDEX_NONE;
}

// ---------------------------------------------------------------------------
// UBuildingHordeSubsystem
// ---------------------------------------------------------------------------

UBuildingHordeSubsystem* UBuildingHordeSubsystem::Get(const UObject* Context)
{
	const UWorld* World = Context ? Context->GetWorld() : nullptr;

	return World ? World->GetSubsystem<UBuildingHordeSubsystem>() : nullptr;
}

bool UBuildingHordeSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UBuildingHordeSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UBuildingHordeSubsystem, STATGROUP_Tickables);
}

void UBuildingHordeSubsystem::NoteShot(const FVector& At)
{
	++Shots;

	LastShot = At;

	AActor* Shooter = GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr;

	// Who is on the way in hears it too.
	for (FEntering& Each : Entering)
	{
		Each.Shot = At;
	}

	// Through any wall, and as far as the building goes.
	for (TActorIterator<AExplorationEnemyCharacter> It(GetWorld()); It; ++It)
	{
		if (AExplorationEnemyController* Mind = Cast<AExplorationEnemyController>(It->GetController()))
		{
			Mind->HearShot(At, Shooter);
		}
	}

	const UBuildingSubsystem* Building = UBuildingSubsystem::Get(this);

	if (!Building || !Building->IsBuilt())
	{
		return;
	}

	const FBuildingHorde& Numbers = UBuildingConfig::Get()->Horde;

	const int32 Count = BuildingHorde::CountBrought(Numbers, Shots);

	if (Count == INDEX_NONE)
	{
		Call(At);

		return;
	}

	float After = FMath::FRandRange(Numbers.FirstLeast, Numbers.FirstMost);

	for (int32 Each = 0; Each < Count; ++Each)
	{
		Due.Add({ After, At });

		After += FMath::FRandRange(Numbers.ApartLeast, Numbers.ApartMost);
	}

	UE_LOG(LogNevergone, Log, TEXT("[BuildingHordeSubsystem] Shot %d at %s brings %d"), Shots, *At.ToCompactString(), Count);
}

void UBuildingHordeSubsystem::Call(const FVector& At)
{
	LastShot = At;

	if (bHorde)
	{
		return;
	}

	const FBuildingHorde& Numbers = UBuildingConfig::Get()->Horde;

	bHorde = true;
	NextOfHorde = FMath::FRandRange(Numbers.FirstLeast, Numbers.FirstMost);

	// Out in the street, somewhere behind the walls: the only thing that tells.
	if (USoundBase* Howl = UBuildingConfig::Get()->Sounds.FindRef(TEXT("Howl")).LoadSynchronous())
	{
		UGameplayStatics::PlaySound2D(this, Howl);
	}

	UE_LOG(LogNevergone, Log, TEXT("[BuildingHordeSubsystem] The horde comes, after %d shots"), Shots);
}

int32 UBuildingHordeSubsystem::CountAlive() const
{
	int32 Count = 0;

	for (const TWeakObjectPtr<AExplorationEnemyCharacter>& Each : Outsiders)
	{
		Count += Each.IsValid() && Each->GetBehaviorState() != EExplorationEnemyState::Dead ? 1 : 0;
	}

	return Count;
}

void UBuildingHordeSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (Due.IsEmpty() && Entering.IsEmpty() && !bHorde)
	{
		return;
	}

	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const APawn* Body = Player ? Player->GetPawn() : nullptr;
	const UExcursionEncounterSubsystem* Encounter = GetWorld()->GetSubsystem<UExcursionEncounterSubsystem>();

	// The world stands still around somebody who is caught, and stays so once
	// they are dead.
	if (!Body || !Encounter || Encounter->IsInCapture(Body) || Encounter->HasPlayerDied())
	{
		return;
	}

	UpdateEntering(DeltaTime);

	const UBuildingConfig* Config = UBuildingConfig::Get();

	for (FDue& Each : Due)
	{
		Each.Left -= DeltaTime;
	}

	NextOfHorde -= DeltaTime;

	if (CountAlive() >= Config->Horde.MostAlive)
	{
		return;
	}

	// One at a time: the next waits for the next frame.
	const int32 Ready = Due.IndexOfByPredicate([](const FDue& Each) { return Each.Left <= 0.0f; });

	if (Ready != INDEX_NONE)
	{
		if (BeBorn(Due[Ready].Shot))
		{
			Due.RemoveAt(Ready);
		}
		else
		{
			Due[Ready].Left = LookAgain;
		}
	}
	else if (bHorde && NextOfHorde <= 0.0f)
	{
		NextOfHorde = BeBorn(LastShot) ? FMath::FRandRange(Config->Horde.EveryLeast, Config->Horde.EveryMost) : LookAgain;
	}
}

// ---------------------------------------------------------------------------
// Ways in
// ---------------------------------------------------------------------------

void UBuildingHordeSubsystem::FindWays()
{
	const FBuildingPlan& Plan = UBuildingSubsystem::Get(this)->GetPlan();

	if (WaysVersion == Plan.Version && WaysSeed == Plan.DrawnSeed)
	{
		return;
	}

	WaysVersion = Plan.Version;
	WaysSeed = Plan.DrawnSeed;
	Ways = BuildingHorde::FindEntries(Plan, UBuildingConfig::Get()->Horde.FromExit);

	Used.Init(0, Ways.Num());

	UE_LOG(LogNevergone, Log, TEXT("[BuildingHordeSubsystem] %s has %d ways in"), *Plan.Version.ToString(), Ways.Num());
}

bool UBuildingHordeSubsystem::PickWay(const FVector& Shot, int32& OutWay, FVector& OutFloor)
{
	FindWays();

	const FBuildingPlan& Plan = UBuildingSubsystem::Get(this)->GetPlan();

	const APawn* Body = GetWorld()->GetFirstPlayerController()->GetPawn();
	const FVector Here = Body->GetActorLocation();
	const int32 Room = Plan.FindRoom(FVector2f(Here.X, Here.Y));

	// What is asked last is what costs the most.
	TArray<int32> Order;

	for (int32 Index = 0; Index < Ways.Num(); ++Index)
	{
		const FBuildingEntry& Way = Ways[Index];

		const bool bBusy = Entering.ContainsByPredicate([&](const FEntering& Each) { return FVector::Dist2D(Each.Through, Way.At) < SameWay; });

		if (Way.Room != Room && !bBusy)
		{
			Order.Add(Index);
		}
	}

	// A window before a hole, then the one fewest came by, and of those any.
	TArray<float> Worth;
	Worth.SetNumZeroed(Ways.Num());

	for (const int32 Index : Order)
	{
		Worth[Index] = (Ways[Index].Kind.IsNone() ? 1000.0f : 0.0f) + Used[Index] + FMath::FRand() * 0.9f;
	}

	Order.Sort([&Worth](int32 A, int32 B) { return Worth[A] < Worth[B]; });

	FVector Goal;

	if (!NevergoneNav::ProjectToNavMesh(Body, Shot - FVector(0.0, 0.0, Body->GetSimpleCollisionHalfHeight()), FVector(150.0, 150.0, 200.0), Goal))
	{
		Goal = Shot;
	}

	for (const int32 Index : Order)
	{
		const FBuildingEntry& Way = Ways[Index];
		const FVector Under(Way.At.X + Way.Way.X * 70.0, Way.At.Y + Way.Way.Y * 70.0, Plan.Start.Z);

		FVector Floor;

		if (!NevergoneNav::ProjectToNavMesh(Body, Under, FVector(LandReach, LandReach, 120.0), Floor) || Plan.FindRoom(FVector2f(Floor.X, Floor.Y)) != Way.Room
			|| Plan.Doors.ContainsByPredicate([&](const FBuildingDoor& Each) { return Each.bExit && FVector::Dist2D(FVector(Each.At), Floor) < UBuildingConfig::Get()->Horde.FromExit; }))
		{
			continue;
		}

		const UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(GetWorld(), Floor, Goal);

		if (Path && Path->IsValid() && !Path->IsPartial())
		{
			OutWay = Index;
			OutFloor = Floor;

			return true;
		}
	}

	return false;
}

// ---------------------------------------------------------------------------
// Coming in
// ---------------------------------------------------------------------------

bool UBuildingHordeSubsystem::BeBorn(const FVector& Shot)
{
	int32 Index = INDEX_NONE;
	FVector Floor;

	if (!PickWay(Shot, Index, Floor))
	{
		return false;
	}

	const UBuildingConfig* Config = UBuildingConfig::Get();
	const FBuildingEntry& Way = Ways[Index];

	FBuildingZombie Kind;
	Kind.Name = *FString::Printf(TEXT("Outsider_%d"), Born + 1);
	// The guards and the walkers of the place, in turns.
	Kind.Duty = Born % 2 ? EBuildingDuty::Guard : EBuildingDuty::Patrol;

	UClass* Class = UBuildingSubsystem::Get(this)->FindZombieClass(Kind);

	if (!Class)
	{
		return false;
	}

	FEntering Each;
	Each.Shot = Shot;
	Each.Through = Way.At;

	const double Half = Class->GetDefaultObject<AExplorationEnemyCharacter>()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();

	Each.To = Floor + FVector(0.0, 0.0, Half + 2.0);

	// To where there is room for a body on the floor, straight in if it can be.
	Each.ToYaw = Way.Kind.IsNone() ? FMath::FRandRange(-180.0f, 180.0f) : Way.Way.Rotation().Yaw;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(BuildingHorde), false);

	for (const float Turn : { 0.0f, 35.0f, -35.0f, 70.0f, -70.0f, 105.0f, -105.0f, 145.0f, -145.0f, 180.0f })
	{
		const FVector Low = Floor + FVector(0.0, 0.0, 45.0);

		if (!GetWorld()->SweepTestByObjectType(Low, Low + FRotator(0.0, Each.ToYaw + Turn, 0.0).Vector() * BodyLength, FQuat::Identity,
			FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeSphere(25.0f), Params))
		{
			Each.ToYaw += Turn;
			break;
		}
	}

	if (Way.Kind.IsNone())
	{
		// Over the hole, already flat.
		Each.FromYaw = Each.ToYaw;
		Each.From = Way.At - FRotator(0.0, Each.ToYaw, 0.0).Vector() * (BodyLength * 0.5) + FVector(0.0, 0.0, Half + 60.0);
		Each.Through = Each.From - FVector(0.0, 0.0, 30.0);
	}
	else
	{
		// Flat, head first, at the height of the sill.
		Each.FromYaw = Way.Way.Rotation().Yaw;
		Each.From = Way.At - Way.Way * OutsideBy + FVector(0.0, 0.0, Half + 8.0);
		Each.Through = Way.At + Way.Way * InsideBy + FVector(0.0, 0.0, Half + 8.0);
	}

	FActorSpawnParameters Spawn;
	Spawn.Name = Kind.Name;
	Spawn.NameMode = FActorSpawnParameters::ESpawnActorNameMode::Requested;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Spawn.bDeferConstruction = true;

	const FTransform Start(FRotator(0.0, Each.FromYaw, 0.0), Each.From);

	AExplorationEnemyCharacter* Body = GetWorld()->SpawnActor<AExplorationEnemyCharacter>(Class, Start, Spawn);

	if (!Body)
	{
		return false;
	}

	// Nobody drives it until it is on the floor.
	Body->AutoPossessAI = EAutoPossessAI::Disabled;
	Body->SetLying(Config->Surprises.Lying);
	Body->FinishSpawning(Start);
	Body->GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->GetCharacterMovement()->DisableMovement();
	Body->SetBehaviorState(EExplorationEnemyState::Lying);

	Each.Body = Body;

	++Born;
	++Used[Index];

	Outsiders.Add(Body);
	Entering.Add(Each);

	Break(Way);

	UE_LOG(LogNevergone, Log, TEXT("[BuildingHordeSubsystem] %s comes in by a %s of room %d, for the shot at %s"), *Body->GetName(),
		Way.Kind.IsNone() ? TEXT("hole") : *Way.Kind.ToString(), Way.Room, *Shot.ToCompactString());

	OnBorn.Broadcast(*Body, Way);

	ClearDead();

	return true;
}

void UBuildingHordeSubsystem::Break(const FBuildingEntry& Way)
{
	if (Way.Kind.IsNone())
	{
		return;
	}

	UBuildingSubsystem* Building = UBuildingSubsystem::Get(this);

	const FString Kind = Way.Kind.ToString();

	if (Building->ChangePiece(*(Kind + TEXT("_Planks")), Way.Piece, NAME_None))
	{
		PlaySound(this, TEXT("PlanksBreak"), Way.At);
	}

	if (Building->ChangePiece(*(Kind + TEXT("_Glass")), Way.Piece, *(Kind + TEXT("_GlassBroken"))))
	{
		PlaySound(this, TEXT("WindowBreak"), Way.At);
	}
}

void UBuildingHordeSubsystem::UpdateEntering(float DeltaTime)
{
	for (int32 Index = Entering.Num() - 1; Index >= 0; --Index)
	{
		FEntering& Each = Entering[Index];
		AExplorationEnemyCharacter* Body = Each.Body.Get();

		// Shot on its way.
		if (!Body || Body->GetBehaviorState() == EExplorationEnemyState::Dead)
		{
			Entering.RemoveAt(Index);
			continue;
		}

		Each.Elapsed += DeltaTime;

		const float Through = FMath::Clamp(Each.Elapsed / ThroughSeconds, 0.0f, 1.0f);
		const float Fall = FMath::Clamp((Each.Elapsed - ThroughSeconds) / FallSeconds, 0.0f, 1.0f);

		FVector At = FMath::Lerp(Each.From, Each.Through, FMath::InterpEaseIn(0.0f, 1.0f, Through, 1.6f));

		if (Fall > 0.0f)
		{
			At = FMath::Lerp(Each.Through, Each.To, static_cast<double>(Fall));
			At.Z = FMath::Lerp(Each.Through.Z, Each.To.Z, static_cast<double>(Fall * Fall));
		}

		const double Yaw = Each.FromYaw + FMath::FindDeltaAngleDegrees(Each.FromYaw, Each.ToYaw) * Fall;

		Body->SetActorLocationAndRotation(At, FRotator(0.0, Yaw, 0.0), false, nullptr, ETeleportType::TeleportPhysics);

		if (Fall >= 1.0f)
		{
			const FEntering Done = Each;

			Entering.RemoveAt(Index);

			Land(Done);
		}
	}
}

void UBuildingHordeSubsystem::Land(const FEntering& Each)
{
	AExplorationEnemyCharacter* Body = Each.Body.Get();

	Body->GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Body->GetCharacterMovement()->SetMovementMode(MOVE_Walking);

	// Around the shot, once there is nothing more to look for.
	Body->SetWandering(Each.Shot);
	Body->SpawnDefaultController();

	if (AExplorationEnemyController* Mind = Cast<AExplorationEnemyController>(Body->GetController()))
	{
		Mind->HearShot(Each.Shot, GetWorld()->GetFirstPlayerController()->GetPawn());
	}
}

void UBuildingHordeSubsystem::ClearDead()
{
	Outsiders.RemoveAll([](const TWeakObjectPtr<AExplorationEnemyCharacter>& Each) { return !Each.IsValid(); });

	int32 Spare = Outsiders.Num() - CountAlive() - UBuildingConfig::Get()->Horde.MostDead;

	for (int32 Index = 0; Index < Outsiders.Num() && Spare > 0; ++Index)
	{
		AExplorationEnemyCharacter* Body = Outsiders[Index].Get();

		if (Body->GetBehaviorState() == EExplorationEnemyState::Dead && !Body->GetMesh()->WasRecentlyRendered(1.0f))
		{
			Body->Destroy();
			--Spare;
		}
	}
}
