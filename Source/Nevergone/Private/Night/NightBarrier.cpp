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

namespace
{
	constexpr int32 BoardRows = 4;

	constexpr int32 BoardColumns = 3;

	constexpr int32 StakeCount = 4;

	// The boards are 150 long with nails 64 from the middle: columns this far
	// apart put every nail on a stake, in an opening this wide.
	constexpr float ColumnStep = 128.0f;

	constexpr float MadeForWidth = 400.0f;

	constexpr float NailAt = ColumnStep * 0.5f;

	constexpr float StakeHeight = 136.0f;

	// How far a hit throws a board, and how far out one hangs by its last nail.
	constexpr float ShakeReach = 5.0f;

	constexpr float HangingAt = 21.0f;

	// The rows the sheet is nailed across.
	constexpr int32 SheetRow = 1;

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

	auto MakePart = [&](const FString& Name)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(*Name);

		Part->SetupAttachment(Blocker);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);

		return Part;
	};

	for (int32 Index = 0; Index < BoardRows * BoardColumns; ++Index)
	{
		Boards.Add(MakePart(FString::Printf(TEXT("Board%d"), Index)));
		Stubs.Add(MakePart(FString::Printf(TEXT("Stub%d"), Index)));
	}

	for (int32 Index = 0; Index < StakeCount; ++Index)
	{
		Stakes.Add(MakePart(FString::Printf(TEXT("Stake%d"), Index)));
	}

	Sheet = MakePart(TEXT("Sheet"));
}

void ANightBarrier::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// In the editor nobody calls Setup.
	if (!Config)
	{
		Config = UNightConfig::DefaultAsset().LoadSynchronous();
	}

	Layout();

	RefreshBoards();
}

void ANightBarrier::Layout()
{
	Blocker->SetBoxExtent(FVector(Thickness, Width * 0.5f, BlockerHeight * 0.5f));

	// The actor's origin is the middle of the blocker; the ground is below it.
	const float Ground = -BlockerHeight * 0.5f;

	if (!Config)
	{
		return;
	}

	// Same boards every time for the same barrier: by its name's text, because
	// the number behind an FName changes from run to run.
	FRandomStream Random(int32(FCrc::StrCrc32(*GetName())));

	static const FName BoardMesh[] = { TEXT("Barricade_Board_A"), TEXT("Barricade_Board_B"), TEXT("Barricade_Board_C"), TEXT("Barricade_Board_D") };

	// How tall each one is.
	constexpr float BoardTall[] = { 24.0f, 20.0f, 23.5f, 22.0f };

	WholePose.Reset();
	FallenPose.Reset();
	StubStake.Reset();

	const float Row = Height / BoardRows;

	const float Stretch = Width / MadeForWidth;

	for (int32 Index = 0; Index < Boards.Num(); ++Index)
	{
		const int32 Column = Index % BoardColumns;

		const float Y = ColumnStep * Stretch * (Column - (BoardColumns - 1) * 0.5f);
		const float Z = Ground + Row * (Index / BoardColumns + 0.5f);

		const int32 Variant = Random.RandHelper(UE_ARRAY_COUNT(BoardMesh));

		// Half a turn shows the same face with the ends swapped.
		const bool bFlipped = Random.FRand() < 0.5f;

		const float Turn = bFlipped ? 180.0f : 0.0f;

		// The gaps between rows stay open enough to shoot through.
		const FVector Scale(1.0f, Stretch, FMath::Clamp(Row * Random.FRandRange(0.76f, 0.84f) / BoardTall[Variant], 1.0f, 1.25f));

		WholePose.Add(FTransform(FRotator(0.0f, Random.FRandRange(-1.0f, 1.0f), Turn + Random.FRandRange(-3.0f, 3.0f)),
			FVector((Index % 2 ? 8.0f : 12.5f), Y, Z), Scale));

		FallenPose.Add(FTransform(FRotator(Random.FRandRange(84.0f, 90.0f), Random.FRandRange(-60.0f, 60.0f), Turn),
			FVector(Random.FRandRange(-90.0f, 60.0f), Y + Random.FRandRange(-30.0f, 30.0f), Ground + 4.0f + Index * 0.4f), Scale));

		Boards[Index]->SetStaticMesh(Config->Mesh(BoardMesh[Variant]));

		// A and C are the brown ones, B and D the grey ones. One stub keeps the
		// nails at +Y and the other those at -Y.
		const bool bBrown = Variant % 2 == 0;

		Stubs[Index]->SetStaticMesh(Config->Mesh(bBrown ? TEXT("Barricade_Stub_A") : TEXT("Barricade_Stub_B")));

		StubStake.Add(Random.FRand() < 0.55f ? Column + (bBrown != bFlipped ? 1 : 0) : INDEX_NONE);
	}

	for (int32 Index = 0; Index < Stakes.Num(); ++Index)
	{
		const float Y = ColumnStep * Stretch * (Index - (StakeCount - 1) * 0.5f);

		Stakes[Index]->SetStaticMesh(Config->Mesh(TEXT("Barricade_Stake")));
		Stakes[Index]->SetRelativeTransform(FTransform(FRotator::ZeroRotator, FVector(0.0f, Y, Ground), FVector(1.0f, 1.0f, (Height + 18.0f) / StakeHeight)));
	}

	// The draws are made for everyone, so that the boards do not depend on it.
	const bool bSheet = Random.FRand() < 0.6f;

	const int32 Column = Random.RandHelper(BoardColumns);

	const float Y = ColumnStep * Stretch * (Column - (BoardColumns - 1) * 0.5f);

	SheetWhole = FTransform(FRotator(0.0f, 0.0f, Random.FRandRange(-4.0f, 4.0f)), FVector(16.5f, Y, Ground + Row * (SheetRow + 1)));

	SheetFallen = FTransform(FRotator(88.0f, Random.FRandRange(-40.0f, 40.0f), 0.0f), FVector(Random.FRandRange(45.0f, 75.0f), Y, Ground + 10.0f));

	SheetColumn = bSheet && Kind == ENightBarrierKind::Post ? Column : INDEX_NONE;

	Sheet->SetStaticMesh(Config->Mesh(TEXT("Barricade_Sheet")));
	Sheet->SetVisibility(SheetColumn != INDEX_NONE);
}

void ANightBarrier::Setup(const UNightConfig* InConfig, float Share)
{
	Config = InConfig;

	MaxHealth = Kind == ENightBarrierKind::Perimeter ? Config->PerimeterHealth : Config->PostHealth;

	Health = MaxHealth * FMath::Clamp(Share, 0.0f, 1.0f);

	SetBlocking(IsStanding());

	// A placed actor runs no construction when the game loads the level.
	Layout();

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

		OnRaised.Broadcast(this);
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

float ANightBarrier::GetLean(int32 Stake) const
{
	// Leans inwards as it weakens, and lies flat once down.
	if (!IsStanding())
	{
		return Stake % 2 ? 78.0f : 64.0f;
	}

	return (1.0f - GetHealthShare()) * 16.0f;
}

FTransform ANightBarrier::OnStake(const FTransform& Whole, float Lean) const
{
	// Around the foot of the stakes.
	const FVector Foot(0.0f, 0.0f, -BlockerHeight * 0.5f);

	const FQuat Turn = FRotator(Lean, 0.0f, 0.0f).Quaternion();

	return FTransform(Turn * Whole.GetRotation(), Foot + Turn.RotateVector(Whole.GetLocation() - Foot), Whole.GetScale3D());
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

	const int32 Up = IsStanding() ? FMath::Max(2, FMath::CeilToInt(Share * Total)) : 0;

	// The next one to go already hangs by a nail.
	const int32 Hanging = Share < 1.0f && FMath::CeilToInt(Share * Total) == Up ? Up - 1 : INDEX_NONE;

	Pose.Reset();

	for (int32 Index = 0; Index < Total; ++Index)
	{
		const bool bOn = Index < Up;

		FTransform Where = WholePose[Index];

		if (bOn && Index == Hanging)
		{
			const FVector Nail(0.0f, -NailAt * Where.GetScale3D().Y, 0.0f);

			const FQuat Drop = FRotator(0.0f, 0.0f, 24.0f).Quaternion();

			FVector At = Where.GetLocation() + Nail - Drop.RotateVector(Nail);

			// It swings down in front of everything else.
			At.X = HangingAt;

			Where.SetLocation(At);
			Where.SetRotation(Drop * Where.GetRotation());
		}

		Pose.Add(bOn ? OnStake(Where, GetLean(0)) : FallenPose[Index]);

		Boards[Index]->SetRelativeTransform(Pose[Index]);

		const bool bStub = !bOn && StubStake[Index] != INDEX_NONE;

		Stubs[Index]->SetVisibility(bStub);

		if (bStub)
		{
			Stubs[Index]->SetRelativeTransform(OnStake(WholePose[Index], GetLean(StubStake[Index])));
		}
	}

	for (int32 Index = 0; Index < Stakes.Num(); ++Index)
	{
		Stakes[Index]->SetRelativeRotation(FRotator(GetLean(Index), 0.0f, 0.0f));
	}

	if (SheetColumn != INDEX_NONE)
	{
		// Goes with the first of the boards that hold it.
		const int32 Holder = (SheetRow + 1) * BoardColumns + SheetColumn;

		bSheetOn = Holder < Up && Holder != Hanging;

		Sheet->SetRelativeTransform(bSheetOn ? OnStake(SheetWhole, GetLean(0)) : SheetFallen);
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

		FVector Location = Pose[Index].GetLocation();

		if (Index < FMath::CeilToInt(GetHealthShare() * Boards.Num()) - 1)
		{
			Location.X += Wave * ShakeReach;

			Boards[Index]->SetRelativeLocation(Location);
		}
	}

	if (SheetColumn != INDEX_NONE && bSheetOn)
	{
		// Pushed out by the boards behind it, never through them.
		FVector Location = OnStake(SheetWhole, GetLean(0)).GetLocation();

		Location.X += Shake * ShakeReach;

		Sheet->SetRelativeLocation(Location);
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

bool ANightBarrier::IsBetween(const FVector& A, const FVector& B) const
{
	const FVector From = GetActorTransform().InverseTransformPositionNoScale(A);
	const FVector To = GetActorTransform().InverseTransformPositionNoScale(B);

	if ((From.X > 0.0) == (To.X > 0.0))
	{
		return false;
	}

	return FMath::Abs(FMath::Lerp(From.Y, To.Y, From.X / (From.X - To.X))) < Width * 0.5f + 30.0f;
}

float ANightBarrier::DistanceTo(const FVector& Point) const
{
	const FVector Local = GetActorTransform().InverseTransformPositionNoScale(Point);

	const float Side = FMath::Max(0.0f, FMath::Abs(Local.Y) - Width * 0.5f);

	return FMath::Sqrt(FMath::Square(Local.X) + FMath::Square(Side));
}
