// Copyright Xyzto Works

#include "Night/NightShelter.h"

#include "Night/NightBarrier.h"
#include "Night/NightGameMode.h"
#include "Night/NightNav.h"
#include "Night/NightSurvivorComponent.h"

#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

ANightShelter::ANightShelter()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void ANightShelter::BeginPlay()
{
	Super::BeginPlay();

	ANightNavBounds::Spawn(*GetWorld(), NavExtent);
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

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));

	Leaf = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Leaf"));
	Leaf->SetupAttachment(NavBox);
	Leaf->SetStaticMesh(Cube.Object);
	Leaf->SetRelativeScale3D(FVector(0.1f, 2.05f, 2.6f));
	Leaf->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Leaf->SetCanEverAffectNavigation(false);
	Leaf->SetMobility(EComponentMobility::Movable);
}

void ANightDoor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	bool bWanted = false;

	if (const ANightGameMode* Mode = ANightGameMode::Get(this))
	{
		for (const UNightSurvivorComponent* Person : Mode->GetSurvivors())
		{
			bWanted |= Person->IsAlive() && FVector::DistSquared2D(Person->GetFeet(), GetActorLocation()) < FMath::Square(OpenDistance);
		}
	}

	const float Target = bWanted ? 1.0f : 0.0f;

	if (FMath::IsNearlyEqual(Open, Target))
	{
		return;
	}

	Open = FMath::FInterpConstantTo(Open, Target, DeltaSeconds, 4.0f);

	Leaf->SetRelativeLocation(FVector(0.0f, 0.0f, Open * 245.0f));
}
