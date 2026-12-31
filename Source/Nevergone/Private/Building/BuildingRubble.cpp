// Copyright Xyzto Works

#include "Building/BuildingRubble.h"

#include "Building/BuildingConfig.h"
#include "EngineTools/DoorLeafNav.h"
#include "Nevergone.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

namespace
{
	const FName RubblePiece = TEXT("Collapse_300");

	// Along the passage, and up, for a piece of 300 across.
	constexpr double DeepLeast = -137.0;
	constexpr double DeepMost = 132.0;
	constexpr double RubbleTop = 237.0;
	constexpr double RubbleWidth = 300.0;

	constexpr double FallHeight = 260.0;
	constexpr float FallSeconds = 0.35f;
}

ABuildingRubble::ABuildingRubble()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Paths = CreateDefaultSubobject<UDoorLeafNavComponent>(TEXT("Paths"));
	Paths->SetArea(UNavArea_Collapse::StaticClass());
}

void ABuildingRubble::SetUp(const UBuildingConfig& Config, const FBuildingCollapse& Plan)
{
	Kit = &Config;
	Width = Plan.Width;

	FDoorLeafFootprint Floor;
	Floor.Center = FVector((DeepLeast + DeepMost) * 0.5, Width * 0.5, 0.0);
	Floor.Extent = FVector((DeepMost - DeepLeast) * 0.5, Width * 0.5, 60.0);

	Paths->SetFootprints({ Floor });
}

FBox ABuildingRubble::GetSpace() const
{
	return FBox(FVector(DeepLeast, 0.0, 0.0), FVector(DeepMost, Width, RubbleTop)).TransformBy(GetActorTransform());
}

void ABuildingRubble::Warn() const
{
	if (USoundBase* Sound = Kit ? Kit->Sounds.FindRef(TEXT("CollapseWarn")).LoadSynchronous() : nullptr)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, GetSpace().GetCenter());
	}
}

void ABuildingRubble::Fall(bool bAtOnce)
{
	const FBuildingPieceInfo* Info = Kit ? Kit->Pieces.Find(RubblePiece) : nullptr;
	UStaticMesh* Mesh = Info ? Info->Mesh.LoadSynchronous() : nullptr;

	if (bFallen || !Mesh)
	{
		UE_CLOG(!Mesh, LogNevergone, Error, TEXT("[BuildingRubble] %s has nothing to fall"), *GetNameSafe(this));
		return;
	}

	bFallen = true;

	// Wider than one, two of them, one into the other.
	const int32 Pieces = FMath::Max(FMath::CeilToInt32(Width / RubbleWidth), 1);

	for (int32 Index = 0; Index < Pieces; ++Index)
	{
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetCanEverAffectNavigation(false);
		Part->SetStaticMesh(Mesh);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetupAttachment(Root);
		Part->SetRelativeLocation(FVector(0.0, Pieces > 1 ? Index * (Width - RubbleWidth) / (Pieces - 1) : 0.0, FallHeight));
		Part->RegisterComponent();

		Rubble.Add(Part);
	}

	// Nobody sets out for it from now on.
	Paths->BlockFootprint(0);

	if (bAtOnce)
	{
		Settle();
		return;
	}

	Falling = FallSeconds;
	SetActorTickEnabled(true);

	if (USoundBase* Sound = Kit->Sounds.FindRef(TEXT("Collapse")).LoadSynchronous())
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, GetSpace().GetCenter());
	}

	UE_LOG(LogNevergone, Log, TEXT("[BuildingRubble] %s fell in"), *GetNameSafe(this));
}

void ABuildingRubble::Settle()
{
	for (UStaticMeshComponent* Part : Rubble)
	{
		FVector At = Part->GetRelativeLocation();
		At.Z = 0.0;

		Part->SetRelativeLocation(At);
		Part->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}

	SetActorTickEnabled(false);
}

void ABuildingRubble::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	Falling -= DeltaSeconds;

	if (Falling <= 0.0f)
	{
		Settle();
		return;
	}

	// Faster and faster.
	const double Done = 1.0 - Falling / FallSeconds;

	for (UStaticMeshComponent* Part : Rubble)
	{
		FVector At = Part->GetRelativeLocation();
		At.Z = FallHeight * (1.0 - Done * Done);

		Part->SetRelativeLocation(At);
	}
}
