// Copyright Xyzto Works

#include "Building/BuildingSubsystem.h"

#include "ActorComponents/ExplorationModeComponent.h"
#include "ActorComponents/SaveableComponent.h"
#include "Actors/ContainerActor.h"
#include "Actors/Door.h"
#include "Actors/ExcursionDevice.h"
#include "Actors/ExcursionExit.h"
#include "Actors/ExcursionNoiseMaskVolume.h"
#include "Building/BuildingRubble.h"
#include "Building/BuildingBody.h"
#include "Building/BuildingConfig.h"
#include "Building/BuildingDead.h"
#include "Characters/ExcursionSurvivorNPC.h"
#include "Characters/ExplorationEnemyCharacter.h"
#include "Cycle/CycleConfig.h"
#include "Cycle/CycleExcursionLink.h"
#include "Data/ContainerDefinition.h"
#include "Data/LootTable.h"
#include "Nevergone.h"
#include "Night/NightNav.h"

#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/LevelStreamingDynamic.h"
#include "Engine/StaticMesh.h"
#include "Components/DecalComponent.h"
#include "Engine/DecalActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "NavMesh/RecastNavMesh.h"
#include "Sound/SoundBase.h"
#include "StaticMeshCompiler.h"
#include "TimerManager.h"

namespace
{
	// The grain of the paths: in the project's, of 10 by 10, nobody finds the way
	// through an opening of 120.
	constexpr double PathCell = 5.0;

	// Of floor past the walls, for the way in.
	constexpr double Around = 400.0;

	constexpr double StoreyHeight = 320.0;

	// What walks these floors.
	constexpr float BodyRadius = 42.0f;
	constexpr float BodyHalfHeight = 96.0f;

	// How far what a device covers reaches, on each side.
	constexpr double MaskReach = 900.0;

	FVector ToWorld(const FVector3f& At) { return FVector(At); }
}

UBuildingSubsystem* UBuildingSubsystem::Get(const UObject* Context)
{
	const UWorld* World = Context ? Context->GetWorld() : nullptr;

	return World ? World->GetSubsystem<UBuildingSubsystem>() : nullptr;
}

bool UBuildingSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

AActor* UBuildingSubsystem::Find(FName Name) const
{
	const TObjectPtr<AActor>* Found = Named.Find(Name);

	return Found && IsValid(*Found) ? Found->Get() : nullptr;
}

FName UBuildingSubsystem::GetMarkName(const FBuildingPlan& Plan, int32 Mark)
{
	return *FString::Printf(TEXT("%s_%d"), *Plan.Marks[Mark].Kind.ToString(), Mark + 1);
}

AActor* UBuildingSubsystem::Spawn(UClass* Class, FName Name, const FVector& At, const FRotator& Turn)
{
	FActorSpawnParameters Parameters;
	Parameters.Name = Name;
	Parameters.NameMode = FActorSpawnParameters::ESpawnActorNameMode::Required_ErrorAndReturnNull;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AActor* New = Class ? GetWorld()->SpawnActor(Class, &At, &Turn, Parameters) : nullptr;

	if (!New)
	{
		UE_LOG(LogNevergone, Error, TEXT("[BuildingSubsystem] Could not put %s (%s) in %s"), *Name.ToString(), *GetNameSafe(Class), *GetNameSafe(GetWorld()));
		return nullptr;
	}

	if (USaveableComponent* Saveable = New->FindComponentByClass<USaveableComponent>())
	{
		Saveable->SetSaveIdentifier(Name);
	}

	Actors.Add(New);
	Named.Add(Name, New);

	return New;
}

// ---------------------------------------------------------------------------
// Building
// ---------------------------------------------------------------------------

bool UBuildingSubsystem::Build(const FBuildingPlan& InPlan)
{
	const UBuildingConfig* Config = UBuildingConfig::Get();

	Clear();

	if (!Config || !InPlan.IsValid())
	{
		UE_LOG(LogNevergone, Error, TEXT("[BuildingSubsystem] No plan to build in %s"), *GetNameSafe(GetWorld()));
		return false;
	}

	const double Before = FPlatformTime::Seconds();

	Plan = InPlan;

	PutPieces(*Config);
	PutKeyRooms();
	PutContainers(*Config);
	PutMarks(*Config);
	PutCollapses(*Config);

	// Before the paths: what a door leaves of its opening is cut out of them.
	PutDoors(*Config);

	MakePaths();

	// What is locked is looked into too: the key is somewhere.
	const auto SetLockedOnPaths = [this](bool bOnPaths)
	{
		for (const FBuildingDoor& Each : Plan.Doors)
		{
			if (ADoor* Door = Each.bLocked ? Find<ADoor>(Each.Name) : nullptr)
			{
				Door->SetOnPaths(bOnPaths);
			}
		}
	};

	SetLockedOnPaths(true);

	const TArray<FString> Faults = Check();

	SetLockedOnPaths(false);

	// What fell the last time, after the check: it holds for the building as it
	// was drawn, and what fell may lie in front of a door.
	for (int32 Index = 0; Index < Collapses.Num(); ++Index)
	{
		if (Plan.Collapses[Index].bFallen)
		{
			Collapses[Index]->Fall(true);
		}
	}

	for (const FString& Fault : Faults)
	{
		UE_LOG(LogNevergone, Error, TEXT("[BuildingSubsystem] %s, seed %d: %s"), *Plan.Version.ToString(), Plan.DrawnSeed, *Fault);
	}

	BuildSeconds = FPlatformTime::Seconds() - Before;

	UE_LOG(LogNevergone, Log, TEXT("[BuildingSubsystem] %s, seed %d (%d)%s: %d pieces, %d doors, %d containers in %.2f s, %.2f of them for the paths"),
		*Plan.Version.ToString(), Plan.Seed, Plan.DrawnSeed, Plan.bReserve ? TEXT(", the reserve") : TEXT(""), Plan.Pieces.Num(), Plan.Doors.Num(), Plan.Containers.Num(), BuildSeconds, PathSeconds);

	if (!Faults.IsEmpty())
	{
		Clear();
		return false;
	}

	bBuilt = true;

	return true;
}

void UBuildingSubsystem::Clear()
{
	for (AActor* Each : Actors)
	{
		if (IsValid(Each))
		{
			// Its name is free for the next one.
			Each->Rename(nullptr, nullptr, REN_DontCreateRedirectors | REN_NonTransactional);
			Each->Destroy();
		}
	}

	for (UAudioComponent* Each : Air)
	{
		if (IsValid(Each))
		{
			Each->Stop();
		}
	}

	Air.Reset();
	GetWorld()->GetTimerManager().ClearTimer(CreakTimer);

	for (ULevelStreamingDynamic* Each : KeyRooms)
	{
		if (Each)
		{
			Each->SetIsRequestingUnloadAndRemoval(true);
		}
	}

	Actors.Reset();
	PieceActors.Reset();
	Named.Reset();
	Collapses.Reset();
	KeyRooms.Reset();
	Plan = FBuildingPlan();
	bBuilt = false;
}

void UBuildingSubsystem::PutPieces(const UBuildingConfig& Config)
{
	PieceActors.Reset(Plan.Pieces.Num());

	for (const FBuildingPiece& Piece : Plan.Pieces)
	{
		PieceActors.Add(PutPiece(Config, Piece));
	}
}

AActor* UBuildingSubsystem::PutPiece(const UBuildingConfig& Config, const FBuildingPiece& Piece)
{
	const FBuildingPieceInfo* Info = Config.Pieces.Find(Piece.Piece);
	UStaticMesh* Mesh = Info ? Info->Mesh.LoadSynchronous() : nullptr;

	if (!Mesh)
	{
		UE_LOG(LogNevergone, Error, TEXT("[BuildingSubsystem] No mesh for %s"), *Piece.Piece.ToString());
		return nullptr;
	}

	AActor* Actor = GetWorld()->SpawnActor<AActor>();

	// Made and set before it is registered: from then on it stands still.
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(Actor);
	Part->SetMobility(EComponentMobility::Static);

	// Before its mesh: a mesh given to it is already told to the paths, at
	// the origin, and what is out of them from then on is left there.
	if (Piece.bGhost)
	{
		Part->SetCanEverAffectNavigation(false);
	}

	Part->SetStaticMesh(Mesh);
	Part->SetRelativeLocationAndRotation(ToWorld(Piece.At), FRotator(Piece.Turn));

	for (int32 Slot = 0; Slot < Piece.Wear.Num(); ++Slot)
	{
		if (const TSoftObjectPtr<UMaterialInterface>* Surface = Config.Surfaces.Find(Piece.Wear[Slot]))
		{
			Part->SetMaterial(Slot, Surface->LoadSynchronous());
		}
	}

	Part->SetCustomPrimitiveDataFloat(0, Piece.Shift.X);
	Part->SetCustomPrimitiveDataFloat(1, Piece.Shift.Y);

	if (Piece.bGhost)
	{
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	Actor->SetRootComponent(Part);
	Part->RegisterComponent();
	Actor->AddInstanceComponent(Part);

	Actors.Add(Actor);

	return Actor;
}

bool UBuildingSubsystem::ChangePiece(FName From, const FVector3f& At, FName To)
{
	const int32 Index = Plan.Pieces.IndexOfByPredicate([&](const FBuildingPiece& Each) { return Each.Piece == From && Each.At.Equals(At, 1.0f); });

	if (Index == INDEX_NONE || !PieceActors.IsValidIndex(Index))
	{
		return false;
	}

	if (AActor* Old = PieceActors[Index])
	{
		Actors.Remove(Old);
		Old->Destroy();
	}

	if (To.IsNone())
	{
		Plan.Pieces.RemoveAt(Index);
		PieceActors.RemoveAt(Index);

		return true;
	}

	Plan.Pieces[Index].Piece = To;
	Plan.Pieces[Index].bGhost = true;

	PieceActors[Index] = PutPiece(*UBuildingConfig::Get(), Plan.Pieces[Index]);

	return true;
}

void UBuildingSubsystem::PutKeyRooms()
{
	UWorld& World = *GetWorld();

	for (const FBuildingKeyPlace& Place : Plan.KeyPlaces)
	{
		bool bLoaded = false;

		ULevelStreamingDynamic* Room = ULevelStreamingDynamic::LoadLevelInstanceBySoftObjectPtr(&World, TSoftObjectPtr<UWorld>(Place.Level), ToWorld(Place.At), FRotator(0.0, Place.Yaw, 0.0), bLoaded);

		if (!Room)
		{
			UE_LOG(LogNevergone, Error, TEXT("[BuildingSubsystem] No level %s"), *Place.Level.ToString());
			continue;
		}

		Room->bShouldBlockOnLoad = true;

		KeyRooms.Add(Room);
	}

	if (!KeyRooms.IsEmpty())
	{
		World.FlushLevelStreaming();
	}

	for (const ULevelStreamingDynamic* Room : KeyRooms)
	{
		UE_CLOG(!Room->IsLevelVisible(), LogNevergone, Error, TEXT("[BuildingSubsystem] %s did not load"), *Room->GetWorldAssetPackageName());
	}
}

void UBuildingSubsystem::PutDoors(const UBuildingConfig& Config)
{
	for (const FBuildingDoor& Door : Plan.Doors)
	{
		const FRotator Turn(0.0, Door.Yaw, 0.0);

		if (Door.bExit)
		{
			Spawn(Config.Exits.FindRef(Door.Kind).LoadSynchronous(), Door.Name, ToWorld(Door.At), Turn);
			continue;
		}

		if (ADoor* New = Cast<ADoor>(Spawn(Config.Doors.FindRef(Door.Kind).LoadSynchronous(), Door.Name, ToWorld(Door.At), Turn)))
		{
			const FBuildingLoose* Key = Door.bLocked ? Config.Loose.Find(TEXT("RoomKey")) : nullptr;

			New->SetUp(Door.Latch > 0 ? EDoorLatchSide::Front : Door.Latch < 0 ? EDoorLatchSide::Back : EDoorLatchSide::None,
				Key ? Key->Item : nullptr, NSLOCTEXT("Building", "RefugeLocked", "Locked, and somebody breathes behind it. The key must be in the building."));

			ISaveParticipant::Execute_OnPostRestore(New);
		}
	}
}

void UBuildingSubsystem::PutContainers(const UBuildingConfig& Config)
{
	UContainerDefinition* Definition = UCycleConfig::Get()->Container.LoadSynchronous();

	for (const FBuildingContainer& Each : Plan.Containers)
	{
		const FContainerLook* Look = Config.Looks.Find(Each.Look);

		if (!Look || !Look->Body)
		{
			UE_LOG(LogNevergone, Error, TEXT("[BuildingSubsystem] No look %s"), *Each.Look.ToString());
			continue;
		}

		// The actor is in the middle of its body, where a hand goes.
		const double Middle = Look->Body->GetBoundingBox().GetCenter().Z;

		AContainerActor* Container = Cast<AContainerActor>(Spawn(AContainerActor::StaticClass(), Each.Name, ToWorld(Each.At) + FVector(0.0, 0.0, Middle), FRotator(Each.Turn)));

		if (Container)
		{
			Container->Stock(Definition, *Look, -Middle, {});
		}
	}
}

void UBuildingSubsystem::PutMarks(const UBuildingConfig& Config)
{
	int32 Dead = 0;

	for (int32 Index = 0; Index < Plan.Marks.Num(); ++Index)
	{
		const FBuildingMark& Mark = Plan.Marks[Index];
		const FName Name = GetMarkName(Plan, Index);

		if (Mark.Kind == TEXT("Knock"))
		{
			Spawn(Config.Knocks.FindRef(Mark.What).LoadSynchronous(), Name, ToWorld(Mark.At), FRotator(0.0, Mark.Yaw, 0.0));
		}
		else if (Mark.Kind == TEXT("Device"))
		{
			AExcursionDevice* Device = Cast<AExcursionDevice>(Spawn(Config.Devices.FindRef(Mark.What).LoadSynchronous(), Name, ToWorld(Mark.At), FRotator(0.0, Mark.Yaw, 0.0)));

			AExcursionNoiseMaskVolume* Mask = Device ? Cast<AExcursionNoiseMaskVolume>(Spawn(AExcursionNoiseMaskVolume::StaticClass(), FName(*(Name.ToString() + TEXT("_Mask"))), ToWorld(Mark.At), FRotator::ZeroRotator)) : nullptr;

			if (Mask)
			{
				Mask->SetBox(FVector(MaskReach, MaskReach, StoreyHeight));
				Device->SetMaskVolume(Mask);
			}
		}
		else if (Mark.Kind == TEXT("Crack"))
		{
			PutDecal(Config, Mark.What, ToWorld(Mark.At), FRotator(0.0, Mark.Yaw, 0.0), Mark.What == TEXT("CrackLong") ? 85.0 : 48.0);
		}
		else if (Mark.Kind == TEXT("Body") || Mark.Kind == TEXT("Dead"))
		{
			// The place is empty until there is a body for it. What happened there is
			// told by the floor: a pool, and the way it was dragged.
			const FVector At = ToWorld(Mark.At);
			const FVector Way = FRotator(0.0, Mark.Yaw, 0.0).Vector();

			// Down, and turned: every one with another side up.
			PutDecal(Config, TEXT("Blood"), At, FRotator(-90.0, Mark.Yaw, 0.0), 150.0);

			for (int32 Step = 1; Step <= 3; ++Step)
			{
				PutDecal(Config, TEXT("Drag"), At + Way * (Step * 65.0), FRotator(-90.0, Mark.Yaw + Step * 137.0, 0.0), 95.0 - Step * 20.0);
			}

			if (Mark.Kind == TEXT("Dead"))
			{
				PutDead(Config, Name, At, Mark.Yaw, Dead++);
			}
		}
	}
}

void UBuildingSubsystem::PutDead(const UBuildingConfig& Config, FName Name, const FVector& At, float Yaw, int32 Which)
{
	const TArray<FBuildingPose>& Poses = Config.Dead.Poses;
	const TArray<TSoftClassPtr<AExplorationEnemyCharacter>>& Kinds = Config.Guards;

	// Like the ones that walk, by its name.
	const UClass* Kind = Kinds.IsEmpty() ? nullptr : Kinds[FCrc::StrCrc32(*Name.ToString()) % Kinds.Num()].LoadSynchronous();

	if (!Kind || Poses.IsEmpty())
	{
		return;
	}

	const int32 Pose = Which % 2 == 0 || Poses.Num() == 1 ? 0 : 1 + Which / 2 % (Poses.Num() - 1);

	if (ABuildingDead* New = Cast<ABuildingDead>(Spawn(ABuildingDead::StaticClass(), Name, At, FRotator(0.0, Yaw, 0.0))))
	{
		New->SetUp(*Kind->GetDefaultObject<AExplorationEnemyCharacter>()->GetMesh(), Poses[Pose]);
	}
}

void UBuildingSubsystem::PutDecal(const UBuildingConfig& Config, FName What, const FVector& At, const FRotator& Turn, double HalfSize)
{
	UMaterialInterface* Material = Config.Decals.FindRef(What).LoadSynchronous();

	if (!Material)
	{
		UE_LOG(LogNevergone, Error, TEXT("[BuildingSubsystem] No decal %s"), *What.ToString());
		return;
	}

	ADecalActor* Decal = GetWorld()->SpawnActor<ADecalActor>();

	// Spawned with a turn, it would keep its own under it, which looks down.
	Decal->SetActorLocationAndRotation(At, Turn);

	// Shallow: a wall is 18 thick, and the other side is another room.
	Decal->GetDecal()->DecalSize = FVector(8.0, HalfSize, HalfSize);
	Decal->GetDecal()->SetDecalMaterial(Material);
	Decal->GetDecal()->SetFadeScreenSize(0.004f);

	Actors.Add(Decal);
}

void UBuildingSubsystem::PutCollapses(const UBuildingConfig& Config)
{
	for (int32 Index = 0; Index < Plan.Collapses.Num(); ++Index)
	{
		const FBuildingCollapse& Each = Plan.Collapses[Index];
		const FRotator Turn(0.0, Each.Yaw, 0.0);

		ABuildingRubble* New = Cast<ABuildingRubble>(Spawn(ABuildingRubble::StaticClass(), *FString::Printf(TEXT("Collapse_%d"), Index + 1), ToWorld(Each.At), Turn));

		if (!New)
		{
			continue;
		}

		New->SetUp(Config, Each);
		Collapses.Add(New);

		// The ceiling over it is cracked, whether it falls or not.
		const FVector Middle = New->GetSpace().GetCenter();

		FHitResult Ceiling;

		if (GetWorld()->LineTraceSingleByChannel(Ceiling, Middle, Middle + FVector(0.0, 0.0, StoreyHeight), ECC_Visibility))
		{
			UE_LOG(LogNevergone, Verbose, TEXT("[BuildingSubsystem] %s is under %s"), *New->GetName(), *Ceiling.ImpactPoint.ToCompactString());

			for (int32 Crack = 0; Crack < 3; ++Crack)
			{
				PutDecal(Config, TEXT("CrackLong"), Ceiling.ImpactPoint + Turn.RotateVector(FVector(Crack * 60.0 - 60.0, Crack % 2 * 70.0 - 35.0, 0.0)), FRotator(90.0, Each.Yaw + Crack * 70.0, 0.0), 110.0);
			}
		}
	}
}

void UBuildingSubsystem::MakePaths()
{
	UWorld& World = *GetWorld();

	const double Before = FPlatformTime::Seconds();

	const FBox2f Floor = Plan.Bounds.ExpandBy(Around);

	int32 Floors = 1;

	for (const FBuildingRoom& Room : Plan.Rooms)
	{
		Floors = FMath::Max(Floors, Room.Floor + 1);
	}

	const double Height = Floors * StoreyHeight * 0.5 + 100.0;

	ANightNavBounds* Bounds = ANightNavBounds::Spawn(World, FVector(Floor.GetExtent().X, Floor.GetExtent().Y, Height), FVector2D(PathCell, PathCell), FVector(Floor.GetCenter().X, Floor.GetCenter().Y, Floors * StoreyHeight * 0.5));

	UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(&World);

	if (!Bounds || !Navigation)
	{
		UE_LOG(LogNevergone, Error, TEXT("[BuildingSubsystem] No paths in %s"), *GetNameSafe(&World));
		return;
	}

	Actors.Add(Bounds);

#if WITH_EDITOR
	// Not cooked, a mesh just loaded is still being made ready, and until it is
	// the paths go through it: a generator stood in the way of whoever came.
	FStaticMeshCompilingManager::Get().FinishAllCompilation();
#endif

	// Whole and at once.
	Navigation->Build();

	if (ARecastNavMesh* Paths = Cast<ARecastNavMesh>(Navigation->GetDefaultNavDataInstance()))
	{
		ANightNavBounds::Freeze(*Paths);
		Actors.Add(Paths);
	}

	PathSeconds = FPlatformTime::Seconds() - Before;
}

// ---------------------------------------------------------------------------
// The world against the plan
// ---------------------------------------------------------------------------

TArray<FString> UBuildingSubsystem::Check() const
{
	const UWorld& World = *GetWorld();

	const UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(&World);
	const ANavigationData* Paths = Navigation ? Navigation->GetDefaultNavDataInstance() : nullptr;

	if (!Paths)
	{
		return { TEXT("no paths") };
	}

	TArray<FString> Faults;

	const FVector Near(60.0, 60.0, 150.0);

	const auto Reaches = [&](const FVector& From, const FVector& To, const FVector& Extent)
	{
		FNavLocation A, B;

		if (!Navigation->ProjectPointToNavigation(From, A, Near, Paths) || !Navigation->ProjectPointToNavigation(To, B, Extent, Paths))
		{
			return false;
		}

		FPathFindingQuery Query(nullptr, *Paths, A.Location, B.Location);
		Query.SetAllowPartialPaths(false);

		return const_cast<UNavigationSystemV1*>(Navigation)->FindPathSync(Query).IsSuccessful();
	};

	const FVector Start = ToWorld(Plan.Start);

	for (const FBuildingContainer& Each : Plan.Containers)
	{
		if (!Reaches(Start, ToWorld(Each.Stand), Near))
		{
			Faults.Add(FString::Printf(TEXT("no path to %s (%s) at %s"), *Each.Name.ToString(), *Each.Look.ToString(), *Each.Stand.ToCompactString()));
		}

		if (!Find(Each.Name))
		{
			Faults.Add(FString::Printf(TEXT("%s is not there"), *Each.Name.ToString()));
		}
	}

	for (int32 Index = 0; Index < Plan.Rooms.Num(); ++Index)
	{
		const FBuildingRoom& Room = Plan.Rooms[Index];

		// Somewhere in it: its middle may be a table.
		const bool bReached = Room.Areas.ContainsByPredicate([&](const FBox2f& Area)
		{
			for (const FVector2f& Part : { FVector2f(0.5f, 0.5f), FVector2f(0.25f, 0.25f), FVector2f(0.75f, 0.25f), FVector2f(0.25f, 0.75f), FVector2f(0.75f, 0.75f) })
			{
				if (Reaches(Start, FVector(FMath::Lerp(Area.Min.X, Area.Max.X, Part.X), FMath::Lerp(Area.Min.Y, Area.Max.Y, Part.Y), Room.Floor * StoreyHeight), FVector(70.0, 70.0, 100.0)))
				{
					return true;
				}
			}

			return false;
		});

		if (bReached == Room.bShut)
		{
			Faults.Add(FString::Printf(TEXT("room %d (%s) %s"), Index, *Room.Kind.ToString(), bReached ? TEXT("should be shut") : TEXT("has no path to it")));
		}
	}

	FCollisionQueryParams Ignoring(NAME_None, false);

	for (const FBuildingDoor& Door : Plan.Doors)
	{
		if (const AActor* Actor = Find(Door.Name))
		{
			Ignoring.AddIgnoredActor(Actor);
		}
		else
		{
			Faults.Add(FString::Printf(TEXT("%s is not there"), *Door.Name.ToString()));
		}
	}

	for (const FBuildingDoor& Door : Plan.Doors)
	{
		const FVector Along = FRotator(0.0, Door.Yaw, 0.0).Vector();
		const FVector At = ToWorld(Door.At);

		for (const double Side : { -110.0, 110.0 })
		{
			if (!(Door.bExit && Side > 0.0) && !Reaches(Start, At + Along * Side, FVector(45.0, 45.0, 150.0)))
			{
				Faults.Add(FString::Printf(TEXT("no path to %s at %s, side %.0f"), *Door.Name.ToString(), *Door.At.ToCompactString(), Side));
				break;
			}
		}

		// A body, in the opening itself. The way out is never walked through.
		if (!Door.bExit)
		{
			FHitResult Hit;

			if (World.SweepSingleByObjectType(Hit, At + Along * -50.0 + FVector(0.0, 0.0, BodyHalfHeight + 6.0), At + Along * 50.0 + FVector(0.0, 0.0, BodyHalfHeight + 6.0), FQuat::Identity,
				FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeCapsule(BodyRadius, BodyHalfHeight), Ignoring))
			{
				Faults.Add(FString::Printf(TEXT("%s does not let a body through: %s"), *Door.Name.ToString(), *GetNameSafe(Hit.GetComponent() ? Cast<UStaticMeshComponent>(Hit.GetComponent()) ? static_cast<const UObject*>(Cast<UStaticMeshComponent>(Hit.GetComponent())->GetStaticMesh()) : Hit.GetComponent() : nullptr)));
			}
		}
	}

	return Faults;
}

// ---------------------------------------------------------------------------
// Who is in it
// ---------------------------------------------------------------------------

void UBuildingSubsystem::Welcome(AActor& Body) const
{
	const UBuildingConfig* Config = bBuilt ? UBuildingConfig::Get() : nullptr;

	if (!Config)
	{
		return;
	}

	int32 Skill = 0;

	// Without a campaign nobody has an attribute, and the locks would never open.
	if (UExplorationModeComponent* Mode = FParse::Value(FCommandLine::Get(), TEXT("BuildingSkill="), Skill) && !CycleExcursionLink::IsOut(this)
		? Body.FindComponentByClass<UExplorationModeComponent>() : nullptr)
	{
		FExcursionAptitude Aptitude = UExplorationModeComponent::GetAptitudeOf(&Body);
		Aptitude.Skill = Skill;
		Mode->SetAptitude(Aptitude);
	}

	TInlineComponentArray<USpotLightComponent*> Lights(&Body);

	for (USpotLightComponent* Light : Lights)
	{
		// As strong as it was, it burnt whoever it was pointed at white. Even over
		// the distance, like the one of the night.
		Light->SetIntensityUnits(ELightUnits::Unitless);
		Light->SetUseInverseSquaredFalloff(false);
		Light->SetLightFalloffExponent(2.0f);
		Light->SetAttenuationRadius(2200.0f);
		Light->SetIntensity(Config->Torch);
	}

	UE_LOG(LogNevergone, Log, TEXT("[BuildingSubsystem] %s comes in, with %d lights"), *GetNameSafe(&Body), Lights.Num());
}

void UBuildingSubsystem::PutAir(const UBuildingConfig& Config)
{
	if (USoundBase* Wind = Config.Sounds.FindRef(TEXT("Wind")).LoadSynchronous())
	{
		Air.Add(UGameplayStatics::SpawnSound2D(this, Wind, 0.35f));
	}

	USoundBase* Drip = Config.Sounds.FindRef(TEXT("Drip")).LoadSynchronous();

	for (int32 Index = 0; Drip && Index < Plan.Rooms.Num(); ++Index)
	{
		const FBuildingRoom& Room = Plan.Rooms[Index];

		// Not two drops at once, from one room to the next.
		if (Config.Wet.Contains(Room.Kind) && Index % 2 == Plan.DrawnSeed % 2)
		{
			const FVector2f Middle = Room.Areas[0].GetCenter();

			Air.Add(UGameplayStatics::SpawnSoundAtLocation(this, Drip, FVector(Middle.X, Middle.Y, Room.Floor * StoreyHeight + 40.0), FRotator::ZeroRotator, 0.6f, 1.0f, Index * 1.7f));
		}
	}

	GetWorld()->GetTimerManager().SetTimer(CreakTimer, this, &UBuildingSubsystem::Creak, FMath::FRandRange(15.0f, 40.0f), false);
}

void UBuildingSubsystem::Creak()
{
	const UBuildingConfig* Config = UBuildingConfig::Get();
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const APawn* Body = Player ? Player->GetPawn() : nullptr;

	if (USoundBase* Sound = Body && Config ? Config->Sounds.FindRef(*FString::Printf(TEXT("Creak%d"), FMath::RandRange(1, 3))).LoadSynchronous() : nullptr)
	{
		// Of the building, and not of a step: overhead, and never very near.
		const FVector There = Body->GetActorLocation() + FRotator(0.0, FMath::FRandRange(0.0, 360.0), 0.0).Vector() * FMath::FRandRange(500.0, 1100.0) + FVector(0.0, 0.0, 180.0);

		UGameplayStatics::PlaySoundAtLocation(this, Sound, There, 0.5f, FMath::FRandRange(0.85f, 1.1f));
	}

	GetWorld()->GetTimerManager().SetTimer(CreakTimer, this, &UBuildingSubsystem::Creak, FMath::FRandRange(15.0f, 40.0f), false);
}

void UBuildingSubsystem::PutPeople()
{
	const UBuildingConfig* Config = UBuildingConfig::Get();

	PutAir(*Config);

	for (int32 Index = 0; Index < Plan.Marks.Num(); ++Index)
	{
		const FBuildingMark& Mark = Plan.Marks[Index];

		if (Mark.Kind == TEXT("Survivor"))
		{
			UClass* Kind = Config->Survivor.LoadSynchronous();

			const AExcursionSurvivorNPC* Body = Kind ? Kind->GetDefaultObject<AExcursionSurvivorNPC>() : nullptr;

			Spawn(Kind, GetMarkName(Plan, Index),
				ToWorld(Mark.At) + FVector(0.0, 0.0, Body ? Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 4.0 : 0.0), FRotator(0.0, Mark.Yaw, 0.0));
		}
	}

	for (const FBuildingZombie& Each : Plan.Zombies)
	{
		PutZombie(Each);
	}
}

AExplorationEnemyCharacter* UBuildingSubsystem::AddZombie(const FBuildingZombie& Each)
{
	Plan.Zombies.Add(Each);

	return PutZombie(Each);
}

ABuildingBody* UBuildingSubsystem::AddBody(FName Name, int32 Look, const FText& Called, const FVector& At, float Yaw)
{
	ABuildingBody* Body = Cast<ABuildingBody>(Spawn(ABuildingBody::StaticClass(), Name, At, FRotator(0.0, Yaw, 0.0)));

	if (Body)
	{
		Body->SetUp(*UBuildingConfig::Get(), Look, Called, At, Yaw);
	}

	return Body;
}

UClass* UBuildingSubsystem::FindZombieClass(const FBuildingZombie& Each) const
{
	const UBuildingConfig* Config = UBuildingConfig::Get();
	const TArray<TSoftClassPtr<AExplorationEnemyCharacter>>& Kinds = Each.Duty == EBuildingDuty::Patrol ? Config->Walkers : Config->Guards;

	// From the text of its name, like its looks.
	return Kinds.IsEmpty() ? nullptr : Kinds[FCrc::StrCrc32(*Each.Name.ToString()) % Kinds.Num()].LoadSynchronous();
}

AExplorationEnemyCharacter* UBuildingSubsystem::PutZombie(const FBuildingZombie& Each)
{
	UClass* Kind = FindZombieClass(Each);

	const AExplorationEnemyCharacter* Body = Kind ? Kind->GetDefaultObject<AExplorationEnemyCharacter>() : nullptr;

	const double Up = Body ? Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 4.0 : 0.0;

	AExplorationEnemyCharacter* Zombie = Cast<AExplorationEnemyCharacter>(Spawn(Kind, Each.Name, ToWorld(Each.At) + FVector(0.0, 0.0, Up), FRotator(0.0, Each.Yaw, 0.0)));

	if (!Zombie)
	{
		return nullptr;
	}

	if (Each.bDead)
	{
		Zombie->SetCorpse(UBuildingConfig::Get()->Surprises.Lying);

		return Zombie;
	}

	TArray<FExplorationRoundStop> Round;

	for (int32 Index = 0; Index < Each.Round.Num(); ++Index)
	{
		Round.Add({ ToWorld(Each.Round[Index]), Each.Pauses.IsValidIndex(Index) ? Each.Pauses[Index] : 0.0f });
	}

	Zombie->SetRound(Round);

	if (Each.Duty == EBuildingDuty::Lying)
	{
		Zombie->SetLying(UBuildingConfig::Get()->Surprises.Lying);
	}

	if (!Zombie->GetController())
	{
		Zombie->SpawnDefaultController();
	}

	return Zombie;
}
