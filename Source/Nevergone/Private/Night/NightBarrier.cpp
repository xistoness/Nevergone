// Copyright Xyzto Works

#include "Night/NightBarrier.h"

#include "Night/NightAudio.h"
#include "Night/NightConfig.h"
#include "Night/NightGameMode.h"
#include "Night/NightNav.h"
#include "Night/NightZombie.h"
#include "Nevergone.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr int32 BoardRows = 4;

	constexpr int32 BoardColumns = 3;

	constexpr int32 StakeCount = 4;

	constexpr float Thickness = 14.0f;

	// Tall enough that nobody jumps it.
	constexpr float BlockerHeight = 260.0f;
}

ANightBarrier::ANightBarrier()
{
	PrimaryActorTick.bCanEverTick = true;

	Blocker = CreateDefaultSubobject<UBoxComponent>(TEXT("Blocker"));
	Blocker->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Blocker->SetCollisionObjectType(ECC_WorldDynamic);
	Blocker->SetCollisionResponseToAllChannels(ECR_Ignore);
	Blocker->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	Blocker->SetCanEverAffectNavigation(true);
	Blocker->bDynamicObstacle = true;
	Blocker->SetAreaClassOverride(UNightNavArea_Barrier::StaticClass());

	SetRootComponent(Blocker);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));

	auto MakePart = [&](const FString& Name)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(*Name);

		Part->SetupAttachment(Blocker);
		Part->SetStaticMesh(Cube.Object);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);

		return Part;
	};

	for (int32 Index = 0; Index < BoardRows * BoardColumns; ++Index)
	{
		Boards.Add(MakePart(FString::Printf(TEXT("Board%d"), Index)));
	}

	for (int32 Index = 0; Index < StakeCount; ++Index)
	{
		Stakes.Add(MakePart(FString::Printf(TEXT("Stake%d"), Index)));
	}
}

void ANightBarrier::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	Layout();

	RefreshBoards();
}

void ANightBarrier::Layout()
{
	Blocker->SetBoxExtent(FVector(Thickness, Width * 0.5f, BlockerHeight * 0.5f));

	// The actor's origin is the middle of the blocker; the ground is below it.
	const float Ground = -BlockerHeight * 0.5f;

	// Same boards every time for the same barrier.
	FRandomStream Random(GetTypeHash(GetFName()));

	WholePose.Reset();
	FallenPose.Reset();

	const float Row = Height / BoardRows;
	const float Column = Width / BoardColumns;

	for (int32 Index = 0; Index < Boards.Num(); ++Index)
	{
		const float Y = -Width * 0.5f + Column * (Index % BoardColumns + 0.5f);
		const float Z = Ground + Row * (Index / BoardColumns + 0.5f);

		const FVector Scale(0.05f, (Column + 26.0f) / 100.0f, Row * Random.FRandRange(0.62f, 0.8f) / 100.0f);

		WholePose.Add(FTransform(FRotator(0.0f, Random.FRandRange(-2.0f, 2.0f), Random.FRandRange(-5.0f, 5.0f)),
			FVector((Index % 2 ? 7.0f : 12.0f), Y, Z), Scale));

		FallenPose.Add(FTransform(FRotator(Random.FRandRange(80.0f, 95.0f), Random.FRandRange(-60.0f, 60.0f), 0.0f),
			FVector(Random.FRandRange(-90.0f, 60.0f), Y + Random.FRandRange(-30.0f, 30.0f), Ground + 4.0f + Index * 0.4f), Scale));
	}

	for (int32 Index = 0; Index < Stakes.Num(); ++Index)
	{
		const float Y = FMath::Lerp(-Width * 0.5f + 8.0f, Width * 0.5f - 8.0f, Index / float(StakeCount - 1));

		const float Tall = Height + 18.0f;

		Stakes[Index]->SetRelativeTransform(FTransform(FRotator::ZeroRotator, FVector(0.0f, Y, Ground + Tall * 0.5f),
			FVector(0.09f, 0.09f, Tall / 100.0f)));
	}
}

void ANightBarrier::Setup(const UNightConfig* InConfig)
{
	Config = InConfig;

	MaxHealth = Kind == ENightBarrierKind::Perimeter ? Config->PerimeterHealth : Config->PostHealth;

	Health = MaxHealth;

	// A placed actor runs no construction when the game loads the level.
	Layout();

	if (UMaterialInterface* Wood = Config->Material(TEXT("Wood")))
	{
		for (UStaticMeshComponent* Board : Boards)
		{
			Board->SetMaterial(0, Wood);
		}
	}

	if (UMaterialInterface* Metal = Config->Material(TEXT("Metal")))
	{
		for (UStaticMeshComponent* Stake : Stakes)
		{
			Stake->SetMaterial(0, Metal);
		}
	}

	RefreshBoards();
}

bool ANightBarrier::CanBeRepaired() const
{
	return Health < MaxHealth && (IsStanding() || Kind == ENightBarrierKind::Post);
}

bool ANightBarrier::IsAboutToFall() const
{
	return Config && IsStanding() && GetHealthShare() < Config->CreakFraction;
}

float ANightBarrier::GetRepairSeconds() const
{
	return IsStanding() ? Config->RepairSeconds : Config->RaiseSeconds;
}

int32 ANightBarrier::GetRepairMaterial() const
{
	return IsStanding() ? 1 : Config->RaiseMaterial;
}

void ANightBarrier::TakeHit(float Damage, const AActor* From)
{
	if (!IsStanding())
	{
		return;
	}

	Health = FMath::Max(0.0f, Health - Damage);

	Shake = 1.0f;

	NightAudio::Play(this, Config, TEXT("BarrierHit"), GetActorLocation(), 0.8f, FMath::FRandRange(0.85f, 1.15f));

	if (!IsStanding())
	{
		++TimesLost;

		SetBlocking(false);

		NightAudio::Play(this, Config, TEXT("BarrierBreak"), GetActorLocation(), 1.5f);

		UE_LOG(LogNevergone, Log, TEXT("[NightBarrier] %s fell to %s"), *GetNameSafe(this), *GetNameSafe(From));

		OnFell.Broadcast(this);
	}

	RefreshBoards();
}

bool ANightBarrier::Repair()
{
	if (!CanBeRepaired())
	{
		return false;
	}

	if (IsStanding())
	{
		Health = FMath::Min(MaxHealth, Health + MaxHealth * Config->RepairFraction);
	}
	else
	{
		Health = MaxHealth * Config->RaiseFraction;

		PushOut();

		SetBlocking(true);

		UE_LOG(LogNevergone, Log, TEXT("[NightBarrier] %s raised again"), *GetNameSafe(this));
	}

	RefreshBoards();

	return true;
}

void ANightBarrier::PushOut() const
{
	const ANightGameMode* Mode = ANightGameMode::Get(this);

	if (!Mode)
	{
		return;
	}

	for (ANightZombie* Zombie : Mode->GetZombies())
	{
		const float Room = Thickness + Zombie->GetSimpleCollisionRadius() + 4.0f;

		if (Zombie->IsAlive() && DistanceTo(Zombie->GetActorLocation()) < Room)
		{
			const FVector Local = GetActorTransform().InverseTransformPositionNoScale(Zombie->GetActorLocation());

			Zombie->SetActorLocation(Zombie->GetActorLocation() + GetActorForwardVector() * (Room - Local.X));
		}
	}
}

void ANightBarrier::SetBlocking(bool bBlocking)
{
	Blocker->SetCollisionEnabled(bBlocking ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);

	// Off the navmesh the ground under it is walkable again.
	Blocker->SetCanEverAffectNavigation(bBlocking);
}

void ANightBarrier::RefreshBoards()
{
	if (WholePose.Num() != Boards.Num())
	{
		return;
	}

	const float Share = GetHealthShare();

	// Top boards go first; the last two only with the barrier itself.
	const int32 Total = Boards.Num();

	const float Whole = Share * Total;

	for (int32 Index = 0; Index < Total; ++Index)
	{
		const bool bOn = IsStanding() && (Index < FMath::CeilToInt(Whole) || Index < 2);

		FTransform Pose = bOn ? WholePose[Index] : FallenPose[Index];

		// The next one to go already hangs by a nail.
		if (bOn && Index == FMath::CeilToInt(Whole) - 1 && Share < 1.0f)
		{
			Pose.ConcatenateRotation(FRotator(0.0f, 0.0f, 24.0f).Quaternion());
			Pose.AddToTranslation(FVector(6.0f, 0.0f, -10.0f));
		}

		Boards[Index]->SetRelativeTransform(Pose);
	}

	for (int32 Index = 0; Index < Stakes.Num(); ++Index)
	{
		FRotator Lean = FRotator::ZeroRotator;

		// Leans inwards as it weakens, and lies flat once down.
		if (!IsStanding())
		{
			Lean.Pitch = Index % 2 ? 78.0f : 64.0f;
		}
		else
		{
			Lean.Pitch = (1.0f - Share) * 16.0f;
		}

		Stakes[Index]->SetRelativeRotation(Lean);
	}
}

void ANightBarrier::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!Config || !IsStanding())
	{
		return;
	}

	const bool bCreaking = IsAboutToFall() && Attackers > 0;

	if (bCreaking)
	{
		Shake = FMath::Max(Shake, 0.35f);

		NextCreak -= DeltaSeconds;

		if (NextCreak <= 0.0f)
		{
			NextCreak = 1.6f;

			NightAudio::Play(this, Config, TEXT("BarrierCreak"), GetActorLocation(), 1.4f);
		}
	}

	if (Shake <= 0.0f)
	{
		return;
	}

	Shake = FMath::Max(0.0f, Shake - DeltaSeconds * 3.0f);

	const float Time = GetWorld()->GetTimeSeconds();

	for (int32 Index = 0; Index < Boards.Num(); ++Index)
	{
		const float Wave = FMath::Sin(Time * 55.0f + Index * 1.7f) * Shake;

		FVector Location = WholePose[Index].GetLocation();

		if (Index < FMath::CeilToInt(GetHealthShare() * Boards.Num()) - 1)
		{
			Location.X += Wave * 5.0f;

			Boards[Index]->SetRelativeLocation(Location);
		}
	}
}

FVector ANightBarrier::GetAttackPoint(int32 Slot, float BodyRadius) const
{
	// 0 in the middle, then alternating outwards.
	const float Side = Slot % 2 ? 1.0f : -1.0f;

	const float Step = FMath::Min(80.0f, (Width - 60.0f) * 0.25f);

	const float Offset = FMath::Clamp(Side * ((Slot + 1) / 2) * Step, -Width * 0.5f + 40.0f, Width * 0.5f - 40.0f);

	FVector Point = GetActorLocation() + GetActorForwardVector() * (Thickness + BodyRadius + 22.0f) + GetActorRightVector() * Offset;

	Point.Z -= BlockerHeight * 0.5f;

	return Point;
}

FVector ANightBarrier::GetInnerPoint() const
{
	FVector Point = GetActorLocation() - GetActorForwardVector() * 190.0f;

	Point.Z -= BlockerHeight * 0.5f;

	return Point;
}

float ANightBarrier::DistanceTo(const FVector& Point) const
{
	const FVector Local = GetActorTransform().InverseTransformPositionNoScale(Point);

	const float Side = FMath::Max(0.0f, FMath::Abs(Local.Y) - Width * 0.5f);

	return FMath::Sqrt(FMath::Square(Local.X) + FMath::Square(Side));
}
