// Copyright Xyzto Works

#include "Night/NightShelter.h"

#include "Night/NightBarrier.h"
#include "Night/NightGameMode.h"
#include "Night/NightNav.h"
#include "Night/NightConfig.h"
#include "Night/NightRules.h"
#include "Night/NightSurvivorComponent.h"
#include "Weapons/WeaponDefinition.h"

#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Character.h"

namespace
{
	// The door's actor stands at the middle of its opening; its pieces stand on the floor.
	constexpr float FloorBelow = 130.0f;

	constexpr float LeafTravel = 206.0f;

	constexpr float LeafHalfWidth = 105.0f;

	// The leaf's face towards the inside, and half the opening it covers.
	constexpr float LeafInner = -32.0f;

	constexpr float OpeningHalfWidth = 100.0f;

	constexpr float StepOutSpeed = 250.0f;

	constexpr float RollPerCm = 11.5f;

	// The bar's slide, done in this share of the opening.
	constexpr float BarTravel = 16.0f;

	constexpr float BarShare = 0.15f;

	UStaticMeshComponent* MakePiece(AActor* Owner, const TCHAR* Name, USceneComponent* Parent, FName Socket)
	{
		UStaticMeshComponent* Piece = Owner->CreateDefaultSubobject<UStaticMeshComponent>(Name);

		Piece->SetupAttachment(Parent, Socket);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetCanEverAffectNavigation(false);

		return Piece;
	}
}

ANightShelter::ANightShelter()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void ANightShelter::BeginPlay()
{
	Super::BeginPlay();

	ANightNavBounds::Spawn(*GetWorld(), NavExtent, NavCell);
}

ENightZone ANightShelter::GetZone(const FVector& Point) const
{
	auto Inside = [&](const FBox& Box)
	{
		return Point.X > Box.Min.X && Point.X < Box.Max.X && Point.Y > Box.Min.Y && Point.Y < Box.Max.Y;
	};

	for (const FBox& Room : Rooms)
	{
		if (Inside(Room))
		{
			return ENightZone::Interior;
		}
	}

	return Inside(Perimeter) ? ENightZone::Yard : ENightZone::Outside;
}

ANightArrival::ANightArrival()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

ANightPost::ANightPost()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	Lamp = CreateDefaultSubobject<UPointLightComponent>(TEXT("Lamp"));
	Lamp->SetupAttachment(GetRootComponent());
	Lamp->SetRelativeLocation(FVector(-40.0f, 0.0f, 290.0f));

	// No inverse square: it hangs right over the heads at the boards.
	Lamp->SetIntensityUnits(ELightUnits::Unitless);
	Lamp->SetUseInverseSquaredFalloff(false);
	Lamp->SetLightFalloffExponent(2.0f);
	Lamp->SetIntensity(1.1f);
	Lamp->SetAttenuationRadius(700.0f);
	Lamp->SetLightColor(FLinearColor(1.0f, 0.62f, 0.3f));
	Lamp->SetCastShadows(false);
}

bool ANightPost::Contains(const FVector& Point) const
{
	return FVector::DistSquared2D(Point, GetActorLocation()) < FMath::Square(Radius);
}

bool ANightPost::IsStanding() const
{
	return Barrier && Barrier->IsStanding();
}

ANightDepot::ANightDepot()
{
	PrimaryActorTick.bCanEverTick = true;

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	Bench = MakePiece(this, TEXT("Bench"), GetRootComponent(), NAME_None);

	Block = CreateDefaultSubobject<UBoxComponent>(TEXT("Block"));
	Block->SetupAttachment(GetRootComponent());
	Block->SetRelativeLocation(FVector(0.0f, 0.0f, 40.0f));
	Block->SetBoxExtent(FVector(28.0f, 88.0f, 40.0f));
	Block->SetCollisionProfileName(TEXT("BlockAll"));
	Block->SetCanEverAffectNavigation(true);

	auto Fill = [this](TArray<TObjectPtr<UStaticMeshComponent>>& Out, const TCHAR* Name, const TCHAR* Socket, int32 Count)
	{
		for (int32 Index = 0; Index < Count; ++Index)
		{
			Out.Add(MakePiece(this, *FString::Printf(TEXT("%s%d"), Name, Index), Bench, *FString::Printf(TEXT("%s%d"), Socket, Index)));
		}
	};

	Fill(Boxes, TEXT("Box"), TEXT("Shell"), 12);
	Fill(Planks, TEXT("Board"), TEXT("Plank"), 15);
	Fill(Bars, TEXT("Crowbar"), TEXT("Bar"), 4);

	for (UStaticMeshComponent* Crowbar : Bars)
	{
		// Flat against the panel, over its painted outline.
		Crowbar->SetRelativeRotation(FRotator(90.0f, 0.0f, 90.0f));
	}

	OpenBox = MakePiece(this, TEXT("OpenBox"), Bench, TEXT("ShellOpen"));
}

void ANightDepot::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// In the editor there is no stock: it shows what a night starts with.
	if (const UNightConfig* Default = UNightConfig::DefaultAsset().LoadSynchronous())
	{
		Dress(*Default);

		const UWeaponDefinition* Weapon = Default->FindWeapon(Default->StartWeapon);

		Show(Weapon ? Default->CountAmmoBoxes({ { Weapon->Ammo, Weapon->StartAmmo } }) : 0, Default->StartMaterial, Default->StartSafeguards);
	}
}

void ANightDepot::BeginPlay()
{
	Super::BeginPlay();

	const ANightGameMode* Mode = ANightGameMode::Get(this);

	if (Mode && Mode->GetConfig())
	{
		Dress(*Mode->GetConfig());
	}
}

void ANightDepot::Dress(const UNightConfig& From)
{
	Bench->SetStaticMesh(From.Mesh(TEXT("Depot_Bench")));
	OpenBox->SetStaticMesh(From.Mesh(TEXT("Depot_ShellBox_Open")));

	for (UStaticMeshComponent* Box : Boxes)
	{
		Box->SetStaticMesh(From.Mesh(TEXT("Depot_ShellBox")));
	}

	for (int32 Index = 0; Index < Planks.Num(); ++Index)
	{
		Planks[Index]->SetStaticMesh(From.Mesh(Index % 2 ? TEXT("Depot_Plank_B") : TEXT("Depot_Plank_A")));
	}

	for (UStaticMeshComponent* Crowbar : Bars)
	{
		Crowbar->SetStaticMesh(From.Mesh(TEXT("Crowbar")));
	}
}

void ANightDepot::Show(int32 AmmoBoxes, int32 Material, int32 Safeguards)
{
	// Filled from the first socket on, so it empties from the last. More than
	// there is room for shows as full.
	auto Fill = [](TArray<TObjectPtr<UStaticMeshComponent>>& Pieces, int32 Count)
	{
		const int32 Shown = FMath::Clamp(Count, 0, Pieces.Num());

		for (int32 Index = 0; Index < Pieces.Num(); ++Index)
		{
			Pieces[Index]->SetVisibility(Index < Shown);
		}

		return Shown;
	};

	ShownBoxes = Fill(Boxes, AmmoBoxes);
	ShownPlanks = Fill(Planks, Material);
	ShownBars = Fill(Bars, Safeguards);

	OpenBox->SetVisibility(AmmoBoxes > 0);
}

void ANightDepot::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (const ANightGameMode* Mode = ANightGameMode::Get(this); Mode && Mode->GetConfig())
	{
		Show(Mode->GetConfig()->CountAmmoBoxes(Mode->GetAmmo()), Mode->GetMaterial(), Mode->GetSafeguards());
	}
}

ANightDoor::ANightDoor()
{
	PrimaryActorTick.bCanEverTick = true;

	NavBox = CreateDefaultSubobject<UBoxComponent>(TEXT("NavBox"));
	NavBox->SetBoxExtent(FVector(20.0f, 100.0f, 130.0f));
	NavBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	NavBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	NavBox->SetCanEverAffectNavigation(true);
	NavBox->bDynamicObstacle = true;
	NavBox->SetAreaClassOverride(UNightNavArea_Door::StaticClass());

	SetRootComponent(NavBox);

	Frame = MakePiece(this, TEXT("Frame"), NavBox, NAME_None);
	Frame->SetRelativeLocation(FVector(0.0f, 0.0f, -FloorBelow));

	// Its collision is the one that came with the mesh.
	Leaf = MakePiece(this, TEXT("Leaf"), NavBox, NAME_None);
	Leaf->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Leaf->SetMobility(EComponentMobility::Movable);

	for (int32 Index = 0; Index < 2; ++Index)
	{
		Rollers.Add(MakePiece(this, *FString::Printf(TEXT("Roller%d"), Index), Leaf, *FString::Printf(TEXT("Roller%d"), Index)));
	}

	Bar = MakePiece(this, TEXT("Bar"), Leaf, TEXT("Bar"));

	Pose();
}

void ANightDoor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	if (const UNightConfig* Default = UNightConfig::DefaultAsset().LoadSynchronous())
	{
		Dress(*Default);
	}
}

void ANightDoor::BeginPlay()
{
	Super::BeginPlay();

	const ANightGameMode* Mode = ANightGameMode::Get(this);

	if (Mode && Mode->GetConfig())
	{
		Dress(*Mode->GetConfig());
	}
}

void ANightDoor::Dress(const UNightConfig& From)
{
	Frame->SetStaticMesh(From.Mesh(TEXT("Door_Frame")));
	Leaf->SetStaticMesh(From.Mesh(TEXT("Door_Leaf")));
	Bar->SetStaticMesh(From.Mesh(TEXT("Door_Bar")));

	for (UStaticMeshComponent* Roller : Rollers)
	{
		Roller->SetStaticMesh(From.Mesh(TEXT("Door_Roller")));
	}

	Pose();
}

void ANightDoor::Pose()
{
	const float Travel = Open * LeafTravel;

	Leaf->SetRelativeLocation(FVector(0.0f, Travel, -FloorBelow));

	for (UStaticMeshComponent* Roller : Rollers)
	{
		Roller->SetRelativeRotation(FRotator(0.0f, 0.0f, Travel * RollPerCm));
	}

	// Out of its catch before the leaf has gone far, and back in only when shut.
	if (Bar->GetAttachParent())
	{
		Bar->SetRelativeLocation(FVector(0.0f, FMath::Min(1.0f, Open / BarShare) * BarTravel, 0.0f));
	}
}

void ANightDoor::Hold(float InOpen)
{
	Held = InOpen;

	if (Held >= 0.0f)
	{
		Open = Held;

		Pose();
	}
}

void ANightDoor::ClearTheWay(float DeltaSeconds)
{
	const ANightGameMode* Mode = ANightGameMode::Get(this);

	const float Edge = Open * LeafTravel + LeafHalfWidth;

	for (const UNightSurvivorComponent* Person : Mode->GetSurvivors())
	{
		ACharacter* Body = Cast<ACharacter>(Person->GetOwner());

		if (!Body || !Person->IsAlive())
		{
			continue;
		}

		const float Radius = Body->GetCapsuleComponent()->GetScaledCapsuleRadius();

		const FVector Local = GetActorTransform().InverseTransformPositionNoScale(Body->GetActorLocation());

		// Behind the wall beside the opening, on the side the leaf runs to.
		const float Clear = LeafInner - Radius;

		if (Local.Y > OpeningHalfWidth && Local.Y < Edge + Radius && Local.X > Clear && Local.X < 0.0f)
		{
			const float Step = FMath::Min(Local.X - Clear, StepOutSpeed * DeltaSeconds);

			Body->AddActorWorldOffset(GetActorForwardVector() * -Step, true);
		}
	}
}

void ANightDoor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const ANightGameMode* Mode = ANightGameMode::Get(this);

	if (!Mode)
	{
		return;
	}

	bool bWanted = false;

	for (const UNightSurvivorComponent* Person : Mode->GetSurvivors())
	{
		bWanted |= Person->IsAlive() && FVector::DistSquared2D(Person->GetFeet(), GetActorLocation()) < FMath::Square(OpenDistance);
	}

	const float Target = Held >= 0.0f ? Held : bWanted ? 1.0f : 0.0f;

	if (!FMath::IsNearlyEqual(Open, Target))
	{
		Open = FMath::FInterpConstantTo(Open, Target, DeltaSeconds, 4.0f);

		Pose();
	}

	if (Open > 0.0f)
	{
		ClearTheWay(DeltaSeconds);
	}
}
