// Copyright Xyzto Works

#include "Building/BuildingGround.h"

namespace
{
	// Lower is stepped over, higher is walked under.
	constexpr double StepHeight = 45.0;
	constexpr double BodyHeight = 192.0;
	constexpr double EyeHeight = 150.0;

	const FIntPoint Sides[] = { FIntPoint(1, 0), FIntPoint(0, 1), FIntPoint(-1, 0), FIntPoint(0, -1) };
}

FBuildingGround::FBuildingGround(const FBox2f& Bounds, double InHalfPassage)
	: Origin(FMath::FloorToInt32(Bounds.Min.X / Step) - 2, FMath::FloorToInt32(Bounds.Min.Y / Step) - 2)
	, HalfPassage(InHalfPassage)
{
	Size = FIntPoint(FMath::CeilToInt32(Bounds.Max.X / Step) + 3, FMath::CeilToInt32(Bounds.Max.Y / Step) + 3) - Origin;

	const int32 Count = Size.X * Size.Y;

	Crowd.SetNumZeroed(Count);
	Tall.SetNumZeroed(Count);
	Rooms.Init(INDEX_NONE, Count);
	DoorAt.Init(INDEX_NONE, Count);

	// Nobody goes over the edge: whoever is on a free point has one on every side.
	for (int32 Index = 0; Index < Count; ++Index)
	{
		if (Index < Size.X || Index >= Count - Size.X || Index % Size.X == 0 || Index % Size.X == Size.X - 1)
		{
			Crowd[Index] = 1;
		}
	}
}

int32 FBuildingGround::At(const FVector2f& Point) const
{
	const FIntPoint Cell(FMath::RoundToInt32(Point.X / Step) - Origin.X, FMath::RoundToInt32(Point.Y / Step) - Origin.Y);

	return Cell.X >= 0 && Cell.Y >= 0 && Cell.X < Size.X && Cell.Y < Size.Y ? Cell.Y * Size.X + Cell.X : INDEX_NONE;
}

FVector2f FBuildingGround::Where(int32 Index) const
{
	return FVector2f((Index % Size.X + Origin.X) * Step, (Index / Size.X + Origin.Y) * Step);
}

void FBuildingGround::Block(const FBox& Box, int32 Times, double Room)
{
	const auto Fill = [this, &Box](TArray<uint8>& Layer, double Margin, int32 Value)
	{
		// Touching the edge is still free.
		const int32 X0 = FMath::Max(0, FMath::FloorToInt32((Box.Min.X - Margin + 0.1) / Step) + 1 - Origin.X);
		const int32 Y0 = FMath::Max(0, FMath::FloorToInt32((Box.Min.Y - Margin + 0.1) / Step) + 1 - Origin.Y);
		const int32 X1 = FMath::Min(Size.X - 1, FMath::CeilToInt32((Box.Max.X + Margin - 0.1) / Step) - 1 - Origin.X);
		const int32 Y1 = FMath::Min(Size.Y - 1, FMath::CeilToInt32((Box.Max.Y + Margin - 0.1) / Step) - 1 - Origin.Y);

		for (int32 Y = Y0; Y <= Y1; ++Y)
		{
			for (int32 X = X0; X <= X1; ++X)
			{
				Layer[Y * Size.X + X] += Value;
			}
		}
	};

	if (Box.Min.Z < BodyHeight && Box.Max.Z > StepHeight)
	{
		Fill(Crowd, Room < 0.0 ? HalfPassage : Room, Times);
	}

	if (Box.Min.Z < EyeHeight && Box.Max.Z > EyeHeight)
	{
		Fill(Tall, 1.0, Times);
	}
}

void FBuildingGround::PutRoom(const FBox2f& Area, int32 Room)
{
	// On the line between two modules too: of one room it is the same floor, and
	// between two there is a wall.
	for (float Y = Area.Min.Y; Y <= Area.Max.Y; Y += Step)
	{
		for (float X = Area.Min.X; X <= Area.Max.X; X += Step)
		{
			Rooms[At(FVector2f(X, Y))] = Room;
		}
	}
}

void FBuildingGround::PutDoor(int32 Door, const FVector2f& Middle, const FVector2f& Along, int32 Latch)
{
	Doors.SetNum(FMath::Max(Doors.Num(), Door + 1));
	Doors[Door] = { Middle, Along, Latch };

	for (int32 Side = -6; Side <= 6; ++Side)
	{
		const int32 Index = At(Middle + FVector2f(-Along.Y, Along.X) * (Side * Step));

		if (Index != INDEX_NONE)
		{
			DoorAt[Index] = Door;
		}
	}
}

int32 FBuildingGround::FindFree(const FVector2f& Point, double Reach) const
{
	int32 Best = INDEX_NONE;
	double BestSquare = FMath::Square(Reach) + 1.0;

	const int32 Cells = FMath::CeilToInt32(Reach / Step);

	for (int32 Y = -Cells; Y <= Cells; ++Y)
	{
		for (int32 X = -Cells; X <= Cells; ++X)
		{
			const int32 Index = At(Point + FVector2f(X * Step, Y * Step));

			if (IsFree(Index))
			{
				const double Square = FVector2f::DistSquared(Where(Index), Point);

				if (Square < BestSquare)
				{
					Best = Index;
					BestSquare = Square;
				}
			}
		}
	}

	return Best;
}

bool FBuildingGround::Sees(const FVector2f& From, const FVector2f& To) const
{
	const int32 Count = FMath::Max(1, FMath::CeilToInt32(FVector2f::Distance(From, To) / (Step * 0.7f)));

	for (int32 Index = 0; Index <= Count; ++Index)
	{
		const int32 Cell = At(FMath::Lerp(From, To, static_cast<float>(Index) / Count));

		if (Cell == INDEX_NONE || Tall[Cell] || DoorAt[Cell] != INDEX_NONE)
		{
			return false;
		}
	}

	return true;
}

bool FBuildingGround::MayStep(int32 Here, int32 There, const FFlood& How) const
{
	const int32 Door = DoorAt[There];

	if (Door == INDEX_NONE || DoorAt[Here] == Door)
	{
		return true;
	}

	const FDoor& Each = Doors[Door];

	return Door != How.ShutDoor && !(How.bLatchesShut && Each.Latch != 0) && !(Each.Latch != 0 && FVector2f::DotProduct(Where(Here) - Each.Middle, Each.Along) * Each.Latch < 0.0f);
}

TArray<int32> FBuildingGround::Flood(int32 From, const FFlood& How) const
{
	TArray<int32> Steps;

	Flood(From, How, Steps);

	// It is the caller's now, and may be gone the next time.
	Kept = nullptr;

	return Steps;
}

void FBuildingGround::Flood(int32 From, const FFlood& How, TArray<int32>& Steps) const
{
	if (Kept && Kept == Steps.GetData() && Steps.Num() == Crowd.Num())
	{
		// Of the last one, only where it got: a room is a small part of the building.
		for (const int32 Each : Queue)
		{
			Steps[Each] = INDEX_NONE;
		}
	}
	else
	{
		Steps.SetNumUninitialized(Crowd.Num(), EAllowShrinking::No);
		FMemory::Memset(Steps.GetData(), 0xFF, Steps.Num() * sizeof(int32));
	}

	Kept = Steps.GetData();
	Queue.Reset();

	if (!IsFree(From))
	{
		return;
	}

	Queue.Add(From);
	Steps[From] = 0;

	// A plan asks for this hundreds of times, over hundreds of thousands of points.
	const int32 Offsets[] = { 1, Size.X, -1, -Size.X };

	int32* const Step0 = Steps.GetData();
	const uint8* const Crowd0 = Crowd.GetData();
	const int16* const Rooms0 = Rooms.GetData();
	const int16* const DoorAt0 = DoorAt.GetData();

	for (int32 Next = 0; Next < Queue.Num(); ++Next)
	{
		const int32 Here = Queue[Next];

		for (const int32 Offset : Offsets)
		{
			const int32 There = Here + Offset;

			if (Step0[There] != INDEX_NONE || Crowd0[There] || (How.Room != INDEX_NONE && Rooms0[There] != How.Room) || (How.ShutRoom != INDEX_NONE && Rooms0[There] == How.ShutRoom) || (DoorAt0[There] != INDEX_NONE && !MayStep(Here, There, How)))
			{
				continue;
			}

			if (How.AvoidRadius > 0.0)
			{
				const FVector2f Point = Where(There);

				if (How.Avoid.ContainsByPredicate([&](const FVector2f& Each) { return FVector2f::DistSquared(Each, Point) < FMath::Square(How.AvoidRadius); }))
				{
					continue;
				}
			}

			Step0[There] = Step0[Here] + 1;
			Queue.Add(There);
		}
	}
}

TArray<int32> FBuildingGround::Way(const TArray<int32>& Steps, int32 To) const
{
	TArray<int32> Found;

	for (int32 Here = To; Here != INDEX_NONE && Steps[Here] > 0;)
	{
		Found.Add(Here);

		int32 Back = INDEX_NONE;

		for (const FIntPoint& Side : Sides)
		{
			const int32 There = Here + Side.Y * Size.X + Side.X;

			if (Steps.IsValidIndex(There) && Steps[There] == Steps[Here] - 1)
			{
				Back = There;
				break;
			}
		}

		Here = Back;
	}

	return Found;
}

TArray<TArray<FVector2f>> FBuildingGround::WaysInto(int32 Room, const TArray<int32>& Steps) const
{
	TArray<TArray<FVector2f>> Found;

	for (int32 Here = Size.X; Here < Crowd.Num() - Size.X; ++Here)
	{
		if (Rooms[Here] != Room || Crowd[Here])
		{
			continue;
		}

		for (const FIntPoint& Side : Sides)
		{
			const int32 There = Here + Side.Y * Size.X + Side.X;

			if (Rooms[There] == Room || Steps[There] == INDEX_NONE || !MayStep(Here, There, FFlood()))
			{
				continue;
			}

			const FVector2f Point = Where(Here);

			TArray<FVector2f>* Way = Found.FindByPredicate([&Point](const TArray<FVector2f>& Each) { return Each.ContainsByPredicate([&Point](const FVector2f& Other) { return FVector2f::Distance(Other, Point) < Step * 1.5f; }); });

			(Way ? *Way : Found.AddDefaulted_GetRef()).Add(Point);
			break;
		}
	}

	return Found;
}

TArray<int32> FBuildingGround::DoorsOnWay(const TArray<int32>& Steps, int32 To) const
{
	TArray<int32> Found;

	for (const int32 Here : Way(Steps, To))
	{
		if (DoorAt[Here] != INDEX_NONE)
		{
			Found.AddUnique(DoorAt[Here]);
		}
	}

	return Found;
}
