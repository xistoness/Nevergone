// Copyright Xyzto Works

#include "Building/BuildingPlanner.h"

#include "Building/BuildingConfig.h"
#include "Building/BuildingGround.h"
#include "Nevergone.h"

#include "Algo/AnyOf.h"
#include "Algo/Count.h"
#include "Algo/MaxElement.h"
#include "Algo/MinElement.h"
#include "Algo/Reverse.h"

namespace
{
	constexpr float Module = 300.0f;

	// Half of a wall.
	constexpr float WallHalf = 9.0f;

	// From the floor to the top of the slab over it.
	constexpr float Storey = 320.0f;
	constexpr float CeilingHeight = 272.0f;

	// In front of a door, on both sides, nothing stands.
	constexpr float DoorDepth = 130.0f;
	constexpr float DoorHalf = 75.0f;

	constexpr float LeafLength = 120.0f;

	// What an open leaf takes from the paths to each side of it: their agent and a cell.
	constexpr double LeafRoom = 47.0;

	// Neither a room nor a cut of one is narrower than this.
	constexpr float Narrowest = 900.0f;

	// Keys of UBuildingConfig::Sets: what is between a refuge and its door, and its key on a box.
	const FName Barricade(TEXT("Barricade"));
	const FName RoomKey(TEXT("RoomKey"));

	// Of the gaps of one hall.
	constexpr int32 MostAsks = 24;

	// Along the paths, from the way in.
	constexpr double ZombieFar = 1000.0;
	constexpr double ZombieFarSeen = 1500.0;

	FVector2f Turned(const FVector2f& V, float Yaw)
	{
		const float Radians = FMath::DegreesToRadians(Yaw);
		const float Sin = FMath::Sin(Radians), Cos = FMath::Cos(Radians);

		return FVector2f(V.X * Cos - V.Y * Sin, V.X * Sin + V.Y * Cos);
	}

	FVector3f Lift(const FVector2f& V, float Z = 0.0f)
	{
		return FVector3f(V.X, V.Y, Z);
	}

	FVector2f Flat(const FVector3f& V)
	{
		return FVector2f(V.X, V.Y);
	}

	FBox Moved(const FBox& Box, const FVector3f& At, const FRotator3f& Turn)
	{
		return Box.TransformBy(FTransform(FRotator(Turn), FVector(At)));
	}

	bool Touches(const FBox2f& A, const FBox2f& B)
	{
		return A.Min.X < B.Max.X - 0.5f && B.Min.X < A.Max.X - 0.5f && A.Min.Y < B.Max.Y - 0.5f && B.Min.Y < A.Max.Y - 0.5f;
	}

	FBox2f FlatBox(const FBox& Box)
	{
		return FBox2f(FVector2f(Box.Min.X, Box.Min.Y), FVector2f(Box.Max.X, Box.Max.Y));
	}

	// How near the open leaves of two doors can come, each to either side.
	double LeafDistance(const FBuildingDoor& A, const FBuildingDoor& B)
	{
		const auto Reach = [](const FBuildingDoor& Each, FVector& OutFrom, FVector& OutTo)
		{
			const FVector2f Along = Turned(FVector2f(1.0f, 0.0f), Each.Yaw);
			const FVector2f Hinge = Flat(Each.At) + Turned(FVector2f(0.0f, -LeafLength * 0.5f), Each.Yaw);

			OutFrom = FVector(Lift(Hinge - Along * LeafLength));
			OutTo = FVector(Lift(Hinge + Along * LeafLength));
		};

		FVector A0, A1, B0, B1, PA, PB;

		Reach(A, A0, A1);
		Reach(B, B0, B1);
		FMath::SegmentDistToSegmentSafe(A0, A1, B0, B1, PA, PB);

		return FVector::Dist(PA, PB);
	}

	// The leaf of a door, open to one side or to the other. As thin as a line.
	FBox LeafBox(const FBuildingDoor& Door, float Side)
	{
		const FVector2f Hinge = Flat(Door.At) + Turned(FVector2f(0.0f, -LeafLength * 0.5f), Door.Yaw);
		const FVector2f Tip = Hinge + Turned(FVector2f(LeafLength * Side, 0.0f), Door.Yaw);

		FBox Box(ForceInit);

		Box += FVector(Lift(Hinge));
		Box += FVector(Lift(Tip, 180.0f));

		return Box;
	}

	// All the doors open into a room. With none, everywhere, each as whoever comes
	// from the way in leaves it: a leaf swings away from who opens it.
	void BlockLeaves(FBuildingGround& Ground, const FBuildingPlan& Plan, int32 Room, int32 Times, const TArray<int32>* FromStart = nullptr)
	{
		const auto StepsTo = [FromStart, &Ground](const FBuildingDoor& Door, float Side)
		{
			const int32 Cell = Ground.At(Flat(Door.At) + Turned(FVector2f(80.0f * Side, 0.0f), Door.Yaw));

			return !FromStart || Cell == INDEX_NONE || (*FromStart)[Cell] == INDEX_NONE ? MAX_int32 : (*FromStart)[Cell];
		};

		for (const FBuildingDoor& Door : Plan.Doors)
		{
			// The ways out are left through, and never stay open.
			if (Door.bExit)
			{
				continue;
			}

			for (const float Side : { 1.0f, -1.0f })
			{
				if (Room == INDEX_NONE ? StepsTo(Door, Side) >= StepsTo(Door, -Side) : (Side > 0.0f ? Door.Front : Door.Back) == Room)
				{
					Ground.Block(LeafBox(Door, Side), Times, LeafRoom);
				}
			}
		}
	}

	template <typename T>
	void Shuffle(TArray<T>& Items, FRandomStream& Random)
	{
		for (int32 Index = Items.Num() - 1; Index > 0; --Index)
		{
			Items.Swap(Index, Random.RandRange(0, Index));
		}
	}

	int32 Digit(const FString& Digits, int32 Index, int32 Otherwise)
	{
		return Digits.IsValidIndex(Index) && FChar::IsDigit(Digits[Index]) ? Digits[Index] - TEXT('0') : Otherwise;
	}

	const UBuildingKeyRoom* FindKeyRoom(const FBuildingVersion& Version, const FSoftObjectPath& Level)
	{
		for (const UBuildingKeyRoom* Each : Version.KeyRooms)
		{
			if (Each && Each->Level == Level)
			{
				return Each;
			}
		}

		return nullptr;
	}

	// The widest of them, and what makes it fall: whoever takes the middle of what
	// is left beside it does not touch it (the bump trigger, in build_actors.py).
	constexpr float KnockHalf = 42.0f;

	// Whatever it is, turned as it may be: it stands in the way until it falls,
	// and zombies go round it.
	FBox BoxOfKnock(const FVector2f& At, float Floor)
	{
		return FBox(FVector(At.X - KnockHalf, At.Y - KnockHalf, Floor), FVector(At.X + KnockHalf, At.Y + KnockHalf, Floor + 80.0));
	}

	FBox BoxOf(const FBuildingCollapse& Collapse)
	{
		return Moved(FBox(FVector(-137.0, 0.0, 0.0), FVector(132.0, Collapse.Width, 237.0)), Collapse.At, FRotator3f(0.0f, Collapse.Yaw, 0.0f));
	}

	// Behind it a crouched body is not seen: UExcursionCoverComponent asks for no more.
	bool IsCover(const FBox& Box)
	{
		return Box.Min.Z < 20.0 && Box.Max.Z >= 60.0;
	}

	// And here nor is it by whoever looks over it from a door.
	bool IsHiding(const FBox& Box)
	{
		return Box.Min.Z < 60.0 && Box.Max.Z >= 94.0;
	}

	// Those of the boxes, in the world, that are like that. What is stacked is as tall as the stack.
	TArray<FBox2f> FlatOnes(TArray<FBox> Boxes, TFunctionRef<bool(const FBox&)> Is)
	{
		Boxes.StableSort([](const FBox& A, const FBox& B) { return A.Min.Z < B.Min.Z; });

		constexpr double OnFloor = 20.0;

		const int32 Low = Algo::CountIf(Boxes, [](const FBox& Each) { return Each.Min.Z < OnFloor; });

		for (int32 Index = Low; Index < Boxes.Num(); ++Index)
		{
			for (int32 Under = 0; Under < Low; ++Under)
			{
				FBox& Base = Boxes[Under];
				const FBox Both = Base.IntersectXY(Boxes[Index]) && Boxes[Index].Min.Z < Base.Max.Z + 6.0 && Boxes[Index].Max.Z > Base.Max.Z ? Base.ExpandBy(FVector(0.0, 0.0, 1000.0)).Overlap(Boxes[Index]) : FBox(ForceInit);

				if (Both.IsValid && Both.GetSize().X * Both.GetSize().Y > Base.GetSize().X * Base.GetSize().Y * 0.4)
				{
					Base.Max.Z = Boxes[Index].Max.Z;
				}
			}
		}

		TArray<FBox2f> Found;

		for (const FBox& Each : Boxes)
		{
			if (Is(Each))
			{
				Found.Add(FlatBox(Each));
			}
		}

		return Found;
	}

	// Something between the two. What Sees asks for is as tall as a person.
	bool IsBehind(const TArray<FBox2f>& Things, const FVector2f& From, const FVector2f& At)
	{
		return Things.ContainsByPredicate([&](const FBox2f& Each)
		{
			return FMath::LineBoxIntersection(FBox(FVector(Each.Min.X, Each.Min.Y, -1.0), FVector(Each.Max.X, Each.Max.Y, 1.0)), FVector(From.X, From.Y, 0.0), FVector(At.X, At.Y, 0.0), FVector(At.X - From.X, At.Y - From.Y, 0.0));
		});
	}

	// Furniture, and not what holds the building up.
	bool IsLowWall(FName Piece)
	{
		return Piece.ToString().StartsWith(TEXT("Wall_Half"));
	}

	// The furniture of a passage leaves a lane all along it. For the passages
	// inside: the yards and the halls of the key rooms are open, and have ways round.
	class FLanes
	{
	public:

		FLanes(const UBuildingConfig& Config, const FBuildingVersion& Version, const FBuildingPlan& Plan)
			: Ground(Plan.Bounds, Config.Lane * 0.5)
		{
			Ends.SetNum(Plan.Rooms.Num());
			Bare.SetNum(Plan.Rooms.Num());

			for (int32 Index = 0; Index < Plan.Rooms.Num(); ++Index)
			{
				const FBuildingRoom& Room = Plan.Rooms[Index];

				// With no wall to a passage, it is a part of it: the way past somebody may go through there.
				const FBuildingLink* Open = Version.Links.FindByPredicate([&Room](const FBuildingLink& Each) { return Each.Kind == EBuildingOpening::Open && Each.To.Equals(Room.Zone, ESearchCase::CaseSensitive); });
				const int32 Whole = Open ? Plan.Rooms.IndexOfByPredicate([Open](const FBuildingRoom& Each) { return Each.Zone.Equals(Open->From, ESearchCase::CaseSensitive); }) : INDEX_NONE;

				Wholes.Add(Whole == INDEX_NONE ? Index : Whole);

				for (const FBox2f& Area : Room.Areas)
				{
					Ground.PutRoom(Area, Wholes.Last());
				}

				const FBuildingZone* Zone = Version.Zones.FindByPredicate([&Room](const FBuildingZone& Each) { return Each.Letter.Equals(Room.Zone, ESearchCase::CaseSensitive); });

				if (Zone && Zone->bPassage && !Zone->bSky && Zone->Letter != TEXT("K"))
				{
					Lanes.Add(Index);
				}
			}

			for (const FBuildingPiece& Piece : Plan.Pieces)
			{
				const FBuildingPieceInfo* Info = Piece.bGhost || !Piece.Piece.ToString().StartsWith(TEXT("Wall_")) || IsLowWall(Piece.Piece) ? nullptr : Config.Pieces.Find(Piece.Piece);

				for (const FBox& Box : Info ? Info->Blocks : TArray<FBox>())
				{
					Ground.Block(Moved(Box, Piece.At, Piece.Turn));
				}
			}

			// It stands there whatever else does: a way is as long as it leaves it.
			for (const FBuildingKeyPlace& Place : Plan.KeyPlaces)
			{
				const UBuildingKeyRoom* Key = FindKeyRoom(Version, Place.Level);

				for (const FBox& Box : Key ? Key->Blocks : TArray<FBox>())
				{
					Ground.Block(Moved(Box, Place.At, FRotator3f(0.0f, Place.Yaw, 0.0f)));
				}
			}

			for (const int32 Room : Lanes)
			{
				for (const FBuildingDoor& Door : Plan.Doors)
				{
					if (Door.Back != Room && (Door.bExit || Door.Front != Room))
					{
						continue;
					}

					const FVector2f In = Turned(FVector2f(Door.Back == Room ? -1.0f : 1.0f, 0.0f), Door.Yaw);
					const int32 Cell = Ground.FindFree(Flat(Door.At) + In * (Config.Lane * 0.5f + 15.0f), 70.0);

					// Walls nearer than that leave no lane to keep.
					if (Cell != INDEX_NONE && Ground.RoomAt(Cell) == Room)
					{
						Ends[Room].AddUnique(Cell);
					}
				}

				for (const int32 End : Ends[Room])
				{
					Walk(End, Room, Bare[Room].AddDefaulted_GetRef());
				}
			}
		}

		void Block(const FBox& Box, int32 Times = 1) { Ground.Block(Box, Times); }

		bool Has(int32 Room) const { return Lanes.Contains(Room); }

		// The room it is a part of, or itself.
		int32 Of(int32 Room) const { return Wholes[Room]; }

		// From every end to every other no way got longer. With a point, only from the ends nearest to it: round a
		// ring, the ways from one of them may all go to the other side.
		bool IsKept(int32 Room, const FVector2f* Near = nullptr) const
		{
			TArray<int32> Order;

			for (int32 Index = 0; Index < Ends[Room].Num(); ++Index)
			{
				Order.Add(Index);
			}

			if (Near)
			{
				Order.StableSort([&](int32 A, int32 B) { return FVector2f::DistSquared(Ground.Where(Ends[Room][A]), *Near) < FVector2f::DistSquared(Ground.Where(Ends[Room][B]), *Near); });
				Order.SetNum(FMath::Min(Order.Num(), 3));
			}

			for (const int32 From : Order)
			{
				const int32 Start = Ground.FindFree(Ground.Where(Ends[Room][From]), 130.0);

				if (Start == INDEX_NONE)
				{
					return false;
				}

				Walk(Start, Room, Scratch);

				for (int32 To = 0; To < Ends[Room].Num(); ++To)
				{
					const int32 Before = Bare[Room][From][Ends[Room][To]];

					if (Before == INDEX_NONE || To == From)
					{
						continue;
					}

					const int32 Cell = Ground.FindFree(Ground.Where(Ends[Room][To]), 130.0);

					// 6 m more is round something, and not past it.
					if (Cell == INDEX_NONE || Scratch[Cell] == INDEX_NONE || Scratch[Cell] > Before + 600 / FBuildingGround::Step)
					{
						return false;
					}
				}
			}

			return true;
		}

	private:

		void Walk(int32 From, int32 Room, TArray<int32>& Steps) const
		{
			FBuildingGround::FFlood Inside;
			Inside.Room = Room;

			Ground.Flood(From, Inside, Steps);
		}

		mutable TArray<int32> Scratch;

		FBuildingGround Ground;
		TArray<int32> Lanes, Wholes;
		TArray<TArray<int32>> Ends;
		TArray<TArray<TArray<int32>>> Bare;
	};

	// Whether whatever there was a way to still has one, to where people came in.
	// Asked with the latches shut and with them drawn: somebody may be on the
	// wrong side of one, and one may be the only way to somewhere.
	bool IsCollapseSafe(const FBuildingPlan& Plan, FBuildingGround& Ground, const FBuildingCollapse& Collapse, int32 Start)
	{
		const FBox There = BoxOf(Collapse);

		if (!Ground.IsFree(Start))
		{
			return false;
		}

		for (const bool bLatchesShut : { true, false })
		{
			FBuildingGround::FFlood How;
			How.bLatchesShut = bLatchesShut;

			const TArray<int32> Before = Ground.Flood(Start, How);

			Ground.Block(There);

			const TArray<int32> After = Ground.Flood(Start, How);

			const auto IsLost = [&](int32 Cell) { return Cell != INDEX_NONE && Before[Cell] != INDEX_NONE && After[Cell] == INDEX_NONE; };

			bool bLost = Plan.Containers.ContainsByPredicate([&](const FBuildingContainer& Each) { return IsLost(Ground.At(Flat(Each.Stand))); });

			// All of the floor, but for what is under it.
			for (const FBuildingRoom& Room : Plan.Rooms)
			{
				for (const FBox2f& Area : Room.Areas)
				{
					bLost |= !Area.IsInside(Flat(FVector3f(There.GetCenter()))) && IsLost(Ground.FindFree(Area.GetCenter(), 60.0));
				}
			}

			Ground.Block(There, -1);

			if (bLost)
			{
				return false;
			}
		}

		return true;
	}

	// Out of the room by two ways, that meet somewhere else, and not side by side:
	// whoever comes in by one would be at the other.
	bool HasTwoDoors(const FBuildingGround& Ground, int32 Start, int32 Room)
	{
		FBuildingGround::FFlood Around;
		Around.ShutRoom = Room;

		constexpr float Apart = 450.0f;

		const TArray<TArray<FVector2f>> Ways = Ground.WaysInto(Room, Ground.Flood(Start, Around));

		return Ways.ContainsByPredicate([&Ways](const TArray<FVector2f>& One) { return Ways.ContainsByPredicate([&One](const TArray<FVector2f>& Other) { return FVector2f::Distance(One[0], Other[0]) > Apart; }); });
	}

	// Whoever switches a device on has somewhere near to hide from it, and a way
	// out other than the one the zombies come by: out of a room through another
	// door, or along a passage and round by somewhere else.
	bool HasWaysFrom(const FBuildingGround& Ground, int32 Start, const FVector2f& Device, int32 Stand, bool bPassage)
	{
		constexpr float HideWithin = 1000.0f;
		constexpr float HideFar = 250.0f;

		// Nobody goes by one that zombies stand around.
		constexpr double DeviceRoom = 400.0;

		const TArray<int32> From = Ground.Flood(Stand);

		bool bHides = false;

		for (int32 Cell = 0; Cell < Ground.Num() && !bHides; Cell += 3)
		{
			const FVector2f Where = Ground.Where(Cell);

			bHides = From[Cell] != INDEX_NONE && From[Cell] * FBuildingGround::Step < HideWithin && FVector2f::Distance(Where, Device) > HideFar && !Ground.Sees(Device, Where);
		}

		if (!bHides)
		{
			return false;
		}

		if (!bPassage)
		{
			return HasTwoDoors(Ground, Start, Ground.RoomAt(Stand));
		}

		FBuildingGround::FFlood Around;
		Around.Avoid.Add(Device);
		Around.AvoidRadius = DeviceRoom;

		const TArray<int32> Steps = Ground.Flood(Start, Around);

		// On one side of it and on the other, a few steps past where they stand.
		TArray<FVector2f> Ends;

		for (int32 Cell = 0; Cell < Ground.Num(); Cell += 3)
		{
			const int32 Away = From[Cell] * FBuildingGround::Step;

			if (Steps[Cell] != INDEX_NONE && Away > 600 && Away < 750)
			{
				Ends.Add((Ground.Where(Cell) - Device).GetSafeNormal());
			}
		}

		return Ends.ContainsByPredicate([&Ends](const FVector2f& One) { return Ends.ContainsByPredicate([&One](const FVector2f& Other) { return FVector2f::DotProduct(One, Other) < -0.4f; }); });
	}

	// One try: everything decided so far.
	class FDraw
	{
	public:

		FDraw(const UBuildingConfig& InConfig, const FBuildingVersion& InVersion, const FBuildingOrder& InOrder, int32 Seed, FBuildingPlan& OutPlan)
			: Config(InConfig), Version(InVersion), Order(InOrder), Random(Seed), Plan(OutPlan)
		{
		}

		bool Draw(FString& OutWhy)
		{
			const auto Do = [&](bool (FDraw::*Part)(), const TCHAR* Name)
			{
				if ((this->*Part)())
				{
					return true;
				}

				OutWhy = FString::Printf(TEXT("%s: %s"), Name, *Why);
				return false;
			};

			return Do(&FDraw::DrawCells, TEXT("cells")) && Do(&FDraw::DrawRooms, TEXT("rooms")) && Do(&FDraw::DrawLinks, TEXT("links"))
				&& Do(&FDraw::PutKeyRoom, TEXT("key room")) && Do(&FDraw::ChooseRefuge, TEXT("refuge")) && Do(&FDraw::PutShell, TEXT("shell")) && Do(&FDraw::PutFurniture, TEXT("furniture"))
				&& Do(&FDraw::PutContainers, TEXT("containers")) && Do(&FDraw::PutZombies, TEXT("zombies")) && Do(&FDraw::PutMarks, TEXT("marks")) && Do(&FDraw::Finish, TEXT("finish"));
		}

	private:

		// A wall between two modules, or between one and the outside.
		struct FEdge
		{
			FVector2f From, To;
			bool bAlongY = false;

			// The rooms with the lower and the higher coordinate across it.
			int32 Low = INDEX_NONE, High = INDEX_NONE;

			EBuildingOpening Kind = EBuildingOpening::None;
			int32 Door = INDEX_NONE;
			FName Piece;

			float Length() const { return FVector2f::Distance(From, To); }
			FVector2f Middle() const { return (From + To) * 0.5f; }
			// Towards High.
			FVector2f Across() const { return bAlongY ? FVector2f(1.0f, 0.0f) : FVector2f(0.0f, 1.0f); }
			int32 Other(int32 Room) const { return Room == Low ? High : Low; }
			bool Has(int32 Room) const { return Low == Room || High == Room; }
		};

		struct FRoom
		{
			const FBuildingZone* Zone = nullptr;
			TArray<FIntPoint> Cells;
			// Which piece of its letter.
			int32 Part = 0;
			float Area = 0.0f;
		};

		// Something put against a wall or in the middle.
		struct FPut
		{
			FName Set;
			int32 Room = INDEX_NONE;
			FVector2f At;
			float Yaw = 0.0f;
			FName Look;
			FVector3f LookAt;
			float LookYaw = 0.0f;
			int32 Stand = INDEX_NONE;
			bool bChosen = false;
		};

		bool Fail(const FString& Reason) { Why = Reason; return false; }

		TCHAR LetterAt(int32 X, int32 Y) const { return Xs.IsValidIndex(X + 1) && X >= 0 && Ys.IsValidIndex(Y + 1) && Y >= 0 ? Letters[Y][X] : TEXT(' '); }
		int32 RoomAt(int32 X, int32 Y) const { return LetterAt(X, Y) == TEXT(' ') ? INDEX_NONE : CellRooms[Y * (Xs.Num() - 1) + X]; }
		FBox2f CellBox(const FIntPoint& Cell) const { return FBox2f(FVector2f(Xs[Cell.X], Ys[Cell.Y]), FVector2f(Xs[Cell.X + 1], Ys[Cell.Y + 1])); }
		const FBuildingZone* FindZone(TCHAR Letter) const { return Version.Zones.FindByPredicate([Letter](const FBuildingZone& Each) { return Each.Letter.Len() == 1 && Each.Letter[0] == Letter; }); }
		bool IsIn(int32 Room, const FString& Zones) const { return Zones.IsEmpty() || Zones.Contains(Rooms[Room].Zone->Letter, ESearchCase::CaseSensitive); }
		bool IsPassage(int32 Room) const { return Rooms[Room].Zone->bPassage; }
		bool Roll(int32 InTen) { return Random.RandRange(1, 10) <= InTen; }

		// --- The grid of modules ---

		bool DrawCells()
		{
			if (Version.Sketches.IsEmpty())
			{
				return Fail(TEXT("no sketch"));
			}

			const FBuildingSketch& Sketch = Version.Sketches[Random.RandRange(0, Version.Sketches.Num() - 1)];
			const int32 Width = Sketch.Rows.IsEmpty() ? 0 : Sketch.Rows[0].Len();

			TArray<int32> Columns, Lines;

			const auto Repeat = [this](TArray<int32>& Out, int32 Count, const FString& Repeats)
			{
				for (int32 Index = 0; Index < Count; ++Index)
				{
					const int32 Most = Digit(Repeats, Index, 1);

					for (int32 Times = Most > 1 ? Random.RandRange(1, Most) : Most == 0 ? Random.RandRange(0, 1) : 1; Times > 0; --Times)
					{
						Out.Add(Index);
					}
				}
			};

			Repeat(Columns, Width, Sketch.ColumnRepeats);
			Repeat(Lines, Sketch.Rows.Num(), Sketch.RowRepeats);

			if (Random.RandRange(0, 1))
			{
				Algo::Reverse(Columns);
			}

			Xs = { 0.0f };
			Ys = { 0.0f };

			for (const int32 Each : Columns) { Xs.Add(Xs.Last() + (Digit(Sketch.ColumnSizes, Each, 3) == 1 ? Module * 0.5f : Module)); }
			for (const int32 Each : Lines) { Ys.Add(Ys.Last() + (Digit(Sketch.RowSizes, Each, 3) == 1 ? Module * 0.5f : Module)); }

			for (const int32 Line : Lines)
			{
				FString& Row = Letters.AddDefaulted_GetRef();

				for (const int32 Column : Columns)
				{
					Row.AppendChar(Sketch.Rows[Line].IsValidIndex(Column) ? Sketch.Rows[Line][Column] : TEXT(' '));

					if (Row[Row.Len() - 1] != TEXT(' ') && !FindZone(Row[Row.Len() - 1]))
					{
						return Fail(FString::Printf(TEXT("no zone %c"), Row[Row.Len() - 1]));
					}
				}
			}

			CellRooms.Init(INDEX_NONE, Columns.Num() * Lines.Num());

			return true;
		}

		// --- The rooms ---

		float AreaOf(const TArray<FIntPoint>& Cells) const
		{
			float Area = 0.0f;

			for (const FIntPoint& Each : Cells)
			{
				Area += CellBox(Each).GetArea() / FMath::Square(Module);
			}

			return Area;
		}

		// Whether rooms of a zone each need to touch another one: then a cut may not
		// leave one of them behind.
		bool TouchesItsLinks(const TArray<FIntPoint>& Cells, const FBuildingZone& Zone) const
		{
			for (const FBuildingLink& Link : Version.Links)
			{
				if (Link.From != Zone.Letter || Link.To == Zone.Letter || Link.To == TEXT(" ") || Link.bOnce || Link.InTen < 10 || Link.Kind == EBuildingOpening::Broken)
				{
					continue;
				}

				const bool bTouches = Cells.ContainsByPredicate([&](const FIntPoint& Cell)
				{
					for (const FIntPoint& Side : { FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1) })
					{
						if (LetterAt(Cell.X + Side.X, Cell.Y + Side.Y) == Link.To[0])
						{
							return true;
						}
					}

					return false;
				});

				if (!bTouches)
				{
					return false;
				}
			}

			return true;
		}

		// Three modules at least, both ways.
		bool IsWideEnough(const TArray<FIntPoint>& Cells) const
		{
			FBox2f Area(ForceInit);

			for (const FIntPoint& Each : Cells)
			{
				Area += CellBox(Each);
			}

			return Area.GetSize().GetMin() > Narrowest - 1.0f;
		}

		void Split(const TArray<FIntPoint>& Cells, const FBuildingZone& Zone, int32 Part)
		{
			const float Area = AreaOf(Cells);

			if (Zone.Most > 0 && Area >= Zone.Least * 2.0f - 0.01f && (Area > Zone.Most + 0.01f || Roll(4)))
			{
				struct FCut { bool bColumn; int32 After; };
				TArray<FCut> Cuts;

				FIntRect Bounds(Cells[0], Cells[0]);

				for (const FIntPoint& Each : Cells)
				{
					Bounds.Include(Each);
				}

				for (int32 X = Bounds.Min.X; X < Bounds.Max.X; ++X) { Cuts.Add({ true, X }); }
				for (int32 Y = Bounds.Min.Y; Y < Bounds.Max.Y; ++Y) { Cuts.Add({ false, Y }); }

				Shuffle(Cuts, Random);

				// The long way first.
				const bool bWide = Bounds.Width() >= Bounds.Height();
				Cuts.StableSort([bWide](const FCut& A, const FCut& B) { return (A.bColumn == bWide) && (B.bColumn != bWide); });

				for (const FCut& Cut : Cuts)
				{
					TArray<FIntPoint> Halves[2];

					for (const FIntPoint& Each : Cells)
					{
						Halves[(Cut.bColumn ? Each.X : Each.Y) > Cut.After].Add(Each);
					}

					if (AreaOf(Halves[0]) >= Zone.Least - 0.01f && AreaOf(Halves[1]) >= Zone.Least - 0.01f
						&& IsWideEnough(Halves[0]) && IsWideEnough(Halves[1]) && TouchesItsLinks(Halves[0], Zone) && TouchesItsLinks(Halves[1], Zone))
					{
						Split(Halves[0], Zone, Part);
						Split(Halves[1], Zone, Part);
						return;
					}
				}
			}

			FRoom& Room = Rooms.AddDefaulted_GetRef();
			Room.Zone = &Zone;
			Room.Cells = Cells;
			Room.Part = Part;
			Room.Area = Area;
		}

		bool DrawRooms()
		{
			const int32 Wide = Xs.Num() - 1;

			TArray<bool> Seen;
			Seen.SetNumZeroed(CellRooms.Num());

			int32 Parts = 0;

			for (int32 Start = 0; Start < CellRooms.Num(); ++Start)
			{
				const TCHAR Letter = LetterAt(Start % Wide, Start / Wide);

				if (Seen[Start] || Letter == TEXT(' '))
				{
					continue;
				}

				TArray<FIntPoint> Cells = { FIntPoint(Start % Wide, Start / Wide) };
				Seen[Start] = true;

				for (int32 Next = 0; Next < Cells.Num(); ++Next)
				{
					for (const FIntPoint& Side : { FIntPoint(1, 0), FIntPoint(0, 1), FIntPoint(-1, 0), FIntPoint(0, -1) })
					{
						const FIntPoint There = Cells[Next] + Side;

						if (LetterAt(There.X, There.Y) == Letter && !Seen[There.Y * Wide + There.X])
						{
							Seen[There.Y * Wide + There.X] = true;
							Cells.Add(There);
						}
					}
				}

				Split(Cells, *FindZone(Letter), Parts++);
			}

			// --- What each one is: a different kind while there are, the small ones where they fit best ---

			for (const FBuildingZone& Zone : Version.Zones)
			{
				TArray<int32> Mine;

				for (int32 Index = 0; Index < Rooms.Num(); ++Index)
				{
					if (Rooms[Index].Zone == &Zone)
					{
						Mine.Add(Index);
					}
				}

				if (Mine.IsEmpty())
				{
					continue;
				}

				if (Zone.Kinds.IsEmpty())
				{
					return Fail(FString::Printf(TEXT("zone %s has no kinds"), *Zone.Letter));
				}

				TArray<FName> Kinds;

				while (Kinds.Num() < Mine.Num())
				{
					TArray<FName> More = Zone.Kinds;
					Shuffle(More, Random);
					Kinds.Append(More);
				}

				Kinds.SetNum(Mine.Num());

				const auto IsSmall = [this](FName Kind) { const FBuildingKind* Found = Config.Kinds.Find(Kind); return Found && Found->bSmall; };

				Kinds.StableSort([&](const FName& A, const FName& B) { return IsSmall(A) && !IsSmall(B); });
				Mine.StableSort([this](int32 A, int32 B) { return Rooms[A].Area < Rooms[B].Area; });

				for (int32 Index = 0; Index < Mine.Num(); ++Index)
				{
					Rooms[Mine[Index]].Zone = &Zone;
					RoomKinds.Add(Mine[Index], Kinds[Index]);
				}
			}

			for (int32 Index = 0; Index < Rooms.Num(); ++Index)
			{
				const FRoom& Room = Rooms[Index];

				FBuildingRoom& New = Plan.Rooms.AddDefaulted_GetRef();
				New.Kind = RoomKinds[Index];
				New.Zone = Room.Zone->Letter;
				New.bSky = Room.Zone->bSky;

				if (!Config.Kinds.Contains(New.Kind))
				{
					return Fail(FString::Printf(TEXT("no kind %s"), *New.Kind.ToString()));
				}

				for (const FIntPoint& Cell : Room.Cells)
				{
					CellRooms[Cell.Y * Wide + Cell.X] = Index;
					New.Areas.Add(CellBox(Cell));
				}
			}

			// --- The ones nobody gets in ---

			const bool bNeedsOne = Version.Posts.ContainsByPredicate([](const FBuildingPost& Each) { return Each.Duty == EBuildingDuty::Behind; });

			TArray<int32> May;

			for (int32 Index = 0; Index < Rooms.Num(); ++Index)
			{
				if (Rooms[Index].Zone->ShutInTen > 0)
				{
					May.Add(Index);
					Plan.Rooms[Index].bShut = Roll(Rooms[Index].Zone->ShutInTen);
				}
			}

			if (bNeedsOne && !May.IsEmpty() && !May.ContainsByPredicate([this](int32 Each) { return Plan.Rooms[Each].bShut; }))
			{
				Plan.Rooms[May[Random.RandRange(0, May.Num() - 1)]].bShut = true;
			}

			// --- The walls between them ---

			const int32 Deep = Ys.Num() - 1;

			for (int32 Y = 0; Y < Deep; ++Y)
			{
				for (int32 X = 0; X <= Wide; ++X)
				{
					AddEdge(FVector2f(Xs[X], Ys[Y]), FVector2f(Xs[X], Ys[Y + 1]), true, RoomAt(X - 1, Y), RoomAt(X, Y));
				}
			}

			for (int32 Y = 0; Y <= Deep; ++Y)
			{
				for (int32 X = 0; X < Wide; ++X)
				{
					AddEdge(FVector2f(Xs[X], Ys[Y]), FVector2f(Xs[X + 1], Ys[Y]), false, RoomAt(X, Y - 1), RoomAt(X, Y));
				}
			}

			return true;
		}

		void AddEdge(const FVector2f& From, const FVector2f& To, bool bAlongY, int32 Low, int32 High)
		{
			if (Low != High)
			{
				FEdge& Edge = Edges.AddDefaulted_GetRef();
				Edge.From = From;
				Edge.To = To;
				Edge.bAlongY = bAlongY;
				Edge.Low = Low;
				Edge.High = High;
			}
		}

		// --- What opens where ---

		bool KeyRoomOpens(const FEdge& Edge) const
		{
			const int32 Key = Rooms.IndexOfByPredicate([](const FRoom& Each) { return Each.Zone->Letter == TEXT("K"); });

			if (Key == INDEX_NONE || !Edge.Has(Key) || !KeyRoom || KeyRoom->Openings.IsEmpty())
			{
				return true;
			}

			// Into its own axes.
			const FVector2f Local = Turned(Edge.Middle() - KeyAt, -KeyYaw);
			const FVector2f Size(KeyRoom->Size.X * Module, KeyRoom->Size.Y * Module);

			const int32 Side = Local.X < 1.0f ? 0 : Local.X > Size.X - 1.0f ? 1 : Local.Y < 1.0f ? 2 : 3;

			return KeyRoom->Openings.Contains(FIntPoint(Side, FMath::FloorToInt32((Side < 2 ? Local.Y : Local.X) / Module)));
		}

		// A door there, hung on either side, if its leaf stays clear of the others.
		bool TryDoor(int32 EdgeIndex, EBuildingOpening Kind, int32 LatchRoom)
		{
			FEdge& Edge = Edges[EdgeIndex];

			FBuildingDoor Door;
			Door.At = Lift(Edge.Middle());
			Door.Kind = Kind == EBuildingOpening::Exit ? Version.Exit : Version.Door;
			Door.bExit = Kind == EBuildingOpening::Exit;

			const bool bFlip = Random.RandRange(0, 1) != 0;

			for (int32 Way = 0; Way < 2; ++Way)
			{
				// A way out looks out.
				const bool bToHigh = Door.bExit ? Edge.High == INDEX_NONE : (Way == 0) != bFlip;

				Door.Yaw = (Edge.bAlongY ? 0.0f : 90.0f) + (bToHigh ? 0.0f : 180.0f);
				Door.Back = bToHigh ? Edge.Low : Edge.High;
				Door.Front = bToHigh ? Edge.High : Edge.Low;
				Door.Latch = LatchRoom == INDEX_NONE ? 0 : LatchRoom == Door.Front ? 1 : -1;

				const bool bClear = Kind == EBuildingOpening::Barred || !Plan.Doors.ContainsByPredicate([&](const FBuildingDoor& Each) { return LeafDistance(Each, Door) < Config.LeafGap; });

				if (bClear)
				{
					Edge.Kind = Kind;

					if (Kind != EBuildingOpening::Barred)
					{
						Edge.Door = Plan.Doors.Add(Door);
					}

					return true;
				}
			}

			return false;
		}

		bool Open(const FBuildingLink& Link, TArray<int32> Candidates, int32 Least, int32 Most, int32 FromRoom)
		{
			// Whatever is left of them after the ones before.
			Candidates.RemoveAll([&](int32 Each)
			{
				const FEdge& Edge = Edges[Each];
				const bool bLong = Edge.Length() > Module - 1.0f;
				const bool bWall = Link.Kind == EBuildingOpening::Wide || Link.Kind == EBuildingOpening::Broken || Link.Kind == EBuildingOpening::Window || Link.Kind == EBuildingOpening::Exit;

				return Edge.Kind != EBuildingOpening::None || (bWall && !bLong) || (Link.Kind != EBuildingOpening::Window && Link.Kind != EBuildingOpening::Open && !KeyRoomOpens(Edge));
			});

			Shuffle(Candidates, Random);

			const int32 Count = Most <= 0 ? Candidates.Num() : Random.RandRange(Least, Most);

			TArray<FVector2f> Made;

			if (Link.bFar)
			{
				for (const FEdge& Edge : Edges)
				{
					if (Edge.Door != INDEX_NONE && AreZones(Edge, Link))
					{
						Made.Add(Edge.Middle());
					}
				}
			}

			int32 Done = 0;

			while (Done < Count && !Candidates.IsEmpty())
			{
				int32 Best = 0;

				if (Link.bFar && !Made.IsEmpty())
				{
					double Farthest = -1.0;

					for (int32 Index = 0; Index < Candidates.Num(); ++Index)
					{
						double Nearest = UE_BIG_NUMBER;

						for (const FVector2f& Each : Made)
						{
							Nearest = FMath::Min<double>(Nearest, FVector2f::Distance(Each, Edges[Candidates[Index]].Middle()));
						}

						if (Nearest > Farthest + 1.0)
						{
							Farthest = Nearest;
							Best = Index;
						}
					}
				}

				const int32 Chosen = Candidates[Best];
				Candidates.RemoveAt(Best);

				FEdge& Edge = Edges[Chosen];

				const auto IsShut = [this](int32 Room) { return Room != INDEX_NONE && Plan.Rooms[Room].bShut; };
				const bool bShut = IsShut(Edge.Low) || IsShut(Edge.High);

				if (Link.Kind == EBuildingOpening::Door || Link.Kind == EBuildingOpening::Exit)
				{
					const int32 Latch = !Link.bLatched ? INDEX_NONE : FromRoom != INDEX_NONE ? FromRoom : IsRoomOf(Edge.Low, Link.From) ? Edge.Low : Edge.High;

					if (!TryDoor(Chosen, bShut ? EBuildingOpening::Barred : Link.Kind, Latch))
					{
						continue;
					}
				}
				else if (!bShut)
				{
					Edge.Kind = Link.Kind;
				}

				Made.Add(Edge.Middle());
				++Done;
			}

			return Done >= FMath::Min(Least, Count);
		}

		bool IsRoomOf(int32 Room, const FString& Letter) const
		{
			return Room == INDEX_NONE ? Letter == TEXT(" ") : Rooms[Room].Zone->Letter.Equals(Letter, ESearchCase::CaseSensitive);
		}

		bool AreZones(const FEdge& Edge, const FBuildingLink& Link) const
		{
			return (IsRoomOf(Edge.Low, Link.From) && IsRoomOf(Edge.High, Link.To)) || (IsRoomOf(Edge.High, Link.From) && IsRoomOf(Edge.Low, Link.To));
		}

		bool DrawLinks()
		{
			if (!ChooseKeyRoom())
			{
				return false;
			}

			for (const FBuildingLink& Link : Version.Links)
			{
				const auto Between = [&](TFunctionRef<bool(const FEdge&)> Fits)
				{
					TArray<int32> Found;

					for (int32 Index = 0; Index < Edges.Num(); ++Index)
					{
						// The way in is on the street, and any other way out is not.
						if (AreZones(Edges[Index], Link) && Fits(Edges[Index]))
						{
							Found.Add(Index);
						}
					}

					return Found;
				};

				// --- Between the rooms of one zone: all of them joined, and then some ---

				if (Link.From == Link.To)
				{
					if (Link.Kind != EBuildingOpening::Door)
					{
						if (Roll(Link.InTen))
						{
							Open(Link, Between([](const FEdge&) { return true; }), 0, Link.Most, INDEX_NONE);
						}

						continue;
					}

					TArray<int32> Group;

					for (int32 Index = 0; Index < Rooms.Num(); ++Index)
					{
						Group.Add(Index);
					}

					TArray<int32> Candidates = Between([](const FEdge&) { return true; });
					Shuffle(Candidates, Random);

					const auto Joined = [&Group](int32 Room) { while (Group[Room] != Room) { Room = Group[Room]; } return Room; };

					for (const int32 Each : Candidates)
					{
						const int32 A = Joined(Edges[Each].Low), B = Joined(Edges[Each].High);

						if (A != B && Edges[Each].Kind == EBuildingOpening::None && TryDoor(Each, EBuildingOpening::Door, INDEX_NONE))
						{
							Group[A] = B;
						}
					}

					// Another door between two rooms that already have one is no other way.
					Open(Link, Between([this](const FEdge& Edge) { return !AreJoined(Edge.Low, Edge.High); }), 0, Random.RandRange(Link.Least, FMath::Max(Link.Least, Link.Most)), INDEX_NONE);
					continue;
				}

				const auto Street = [&Link, this](const FEdge& Edge)
				{
					// The first way out is on the street; the others are anywhere else.
					const bool bFront = !Edge.bAlongY && Edge.From.Y < 1.0f;

					return Link.Kind != EBuildingOpening::Exit || Plan.Doors.ContainsByPredicate([](const FBuildingDoor& Each) { return Each.bExit; }) != bFront;
				};

				// --- For a whole zone, or for each of its rooms ---

				TSet<int32> Done;

				for (int32 Room = 0; Room < Rooms.Num(); ++Room)
				{
					if (!IsRoomOf(Room, Link.From) || Done.Contains(Link.bOnce ? Rooms[Room].Part : Room) || !Roll(Link.InTen))
					{
						continue;
					}

					Done.Add(Link.bOnce ? Rooms[Room].Part : Room);

					const TArray<int32> Candidates = Between([&](const FEdge& Edge)
					{
						const int32 Mine = IsRoomOf(Edge.Low, Link.From) ? Edge.Low : Edge.High;

						return Street(Edge) && (Link.bOnce ? Rooms[Mine].Part == Rooms[Room].Part : Mine == Room);
					});

					if (!Open(Link, Candidates, Link.Least, Link.Most, Link.bOnce ? INDEX_NONE : Room) && Link.InTen >= 10)
					{
						return Fail(FString::Printf(TEXT("no %s from %s to '%s'"), *UEnum::GetValueAsString(Link.Kind), *Link.From, *Link.To));
					}
				}
			}

			return true;
		}

		bool AreJoined(int32 A, int32 B) const
		{
			return Edges.ContainsByPredicate([A, B](const FEdge& Each) { return Each.Has(A) && Each.Has(B) && Each.Kind != EBuildingOpening::None; });
		}

		// --- The key room ---

		bool ChooseKeyRoom()
		{
			const int32 Room = Rooms.IndexOfByPredicate([](const FRoom& Each) { return Each.Zone->Letter == TEXT("K"); });

			if (Room == INDEX_NONE)
			{
				return Version.KeyRooms.IsEmpty() || Fail(TEXT("no place for a key room"));
			}

			FBox2f Area(ForceInit);

			for (const FBox2f& Each : Plan.Rooms[Room].Areas)
			{
				Area += Each;
			}

			const FVector2f Size = Area.GetSize();

			struct FWay { const UBuildingKeyRoom* Room; int32 Turns; };
			TArray<FWay> Ways;

			for (const UBuildingKeyRoom* Each : Version.KeyRooms)
			{
				for (int32 Turns = 0; Each && Turns < 4; ++Turns)
				{
					const FVector2f Its(Each->Size.X * Module, Each->Size.Y * Module);

					if (Size.Equals(Turns % 2 ? FVector2f(Its.Y, Its.X) : Its, 1.0f))
					{
						Ways.Add({ Each, Turns });
					}
				}
			}

			if (Ways.IsEmpty())
			{
				return Fail(TEXT("no key room of that size"));
			}

			Shuffle(Ways, Random);

			// The first one that opens to all it is linked to.
			for (const FWay& Way : Ways)
			{
				KeyRoom = Way.Room;
				KeyYaw = Way.Turns * 90.0f;

				// Its corner, so that it fills the area once turned.
				const FVector2f Its(KeyRoom->Size.X * Module, KeyRoom->Size.Y * Module);
				const FVector2f Far = Turned(Its, KeyYaw);

				KeyAt = Area.Min - FVector2f(FMath::Min(0.0f, Far.X), FMath::Min(0.0f, Far.Y));

				const bool bOpens = !Version.Links.ContainsByPredicate([&](const FBuildingLink& Link)
				{
					return Link.Kind == EBuildingOpening::Door && (Link.From == TEXT("K") || Link.To == TEXT("K"))
						&& !Edges.ContainsByPredicate([&](const FEdge& Each) { return Each.Has(Room) && AreZones(Each, Link) && KeyRoomOpens(Each); });
				});

				if (bOpens)
				{
					return true;
				}
			}

			return Fail(TEXT("the key room does not open to all its links"));
		}

		bool PutKeyRoom()
		{
			Ground = MakeUnique<FBuildingGround>(FBox2f(FVector2f::ZeroVector, FVector2f(Xs.Last(), Ys.Last())), Config.Passage * 0.5);

			for (int32 Index = 0; Index < Plan.Rooms.Num(); ++Index)
			{
				for (const FBox2f& Area : Plan.Rooms[Index].Areas)
				{
					Ground->PutRoom(Area, Index);
				}
			}

			if (!KeyRoom)
			{
				return true;
			}

			const int32 Room = Rooms.IndexOfByPredicate([](const FRoom& Each) { return Each.Zone->Letter == TEXT("K"); });

			FBuildingKeyPlace& Place = Plan.KeyPlaces.AddDefaulted_GetRef();
			Place.Level = KeyRoom->Level;
			Place.At = Lift(KeyAt);
			Place.Yaw = KeyYaw;

			for (const FBox& Box : KeyRoom->Blocks)
			{
				const FBox There = Moved(Box, Place.At, FRotator3f(0.0f, KeyYaw, 0.0f));

				Ground->Block(There);
				Taken.Add(FlatBox(There));
			}

			for (const FBuildingMark& Mark : KeyRoom->Marks)
			{
				const FVector2f At = KeyAt + Turned(Flat(Mark.At), KeyYaw);
				const float Yaw = FRotator3f::NormalizeAxis(Mark.Yaw + KeyYaw);

				if (Mark.Kind == TEXT("Search"))
				{
					const FBuildingSet* Look = Config.Emptied.Find(Mark.What);

					if (!Look)
					{
						return Fail(FString::Printf(TEXT("no look %s"), *Mark.What.ToString()));
					}

					for (const FBox& Box : Look->Blocks)
					{
						const FBox There = Moved(Box, Lift(At, Mark.At.Z), FRotator3f(0.0f, Yaw, 0.0f));

						Ground->Block(There);
						Taken.Add(FlatBox(There));
					}

					FPut& Put = Puts.AddDefaulted_GetRef();
					Put.Room = Room;
					Put.At = At;
					Put.Yaw = Yaw;
					Put.Look = Mark.What;
					Put.LookAt = Lift(At, Mark.At.Z);
					Put.LookYaw = Yaw;
				}
				else
				{
					FBuildingMark& New = Plan.Marks.Add_GetRef(Mark);
					New.At = Lift(At, Mark.At.Z);
					New.Yaw = Yaw;
					New.Room = Room;
				}
			}

			return true;
		}

		// --- Where somebody shut themselves in ---

		// A room with one way in, that they can hold: two buildings in three have one, and in half of those the
		// door is locked and the key lies somewhere else. In the others, somebody hides behind what there is.
		bool ChooseRefuge()
		{
			const int32 Kind = Random.RandRange(0, 2);

			const FBuildingDoor* Way = Plan.Doors.FindByPredicate([](const FBuildingDoor& Each) { return Each.bExit; });

			if (Kind == 0 || !Way || !Config.Sets.Contains(Barricade))
			{
				return true;
			}

			const int32 First = Way->Back;

			TArray<int32> May;
			TMap<int32, int32> DoorOf;

			for (int32 Room = 0; Room < Rooms.Num(); ++Room)
			{
				if (IsPassage(Room) || Plan.Rooms[Room].bShut || Plan.Rooms[Room].bSky || Room == First || Rooms[Room].Zone->Letter == TEXT("K"))
				{
					continue;
				}

				int32 Ways = 0, Door = INDEX_NONE;

				for (int32 Index = 0; Index < Edges.Num(); ++Index)
				{
					const FEdge& Edge = Edges[Index];

					if (Edge.Has(Room) && Edge.Kind != EBuildingOpening::None && Edge.Kind != EBuildingOpening::Window && Edge.Kind != EBuildingOpening::Barred)
					{
						++Ways;
						Door = Edge.Kind == EBuildingOpening::Door && Edge.Door != INDEX_NONE && Plan.Doors[Edge.Door].Latch == 0 ? Index : INDEX_NONE;
					}
				}

				// What the building is worth coming for is somewhere else.
				const bool bMainLeft = !Rooms[Room].Zone->bMain || Algo::CountIf(Rooms, [&](const FRoom& Each) { return Each.Zone->bMain && !Plan.Rooms[&Each - Rooms.GetData()].bShut; }) > 2;

				if (Ways == 1 && Door != INDEX_NONE && bMainLeft)
				{
					May.Add(Room);
					DoorOf.Add(Room, Door);
				}
			}

			if (May.IsEmpty())
			{
				return true;
			}

			Shuffle(May, Random);

			// Not beside the way in, nor where the main container could be, when there is another one.
			const auto Worse = [&](int32 Room) { return 2 * (Edges[DoorOf[Room]].Other(Room) == First) + Rooms[Room].Zone->bMain; };

			May.StableSort([&](int32 A, int32 B) { return Worse(A) < Worse(B); });

			Refuge = May[0];
			RefugeDoor = DoorOf[Refuge];

			Plan.Rooms[Refuge].bRefuge = true;
			Plan.Rooms[Refuge].bEmpty = true;
			Plan.Doors[Edges[RefugeDoor].Door].bLocked = Kind == 2;

			// Painted beside the door, on the side people come from.
			const FEdge& Edge = Edges[RefugeDoor];
			const FVector2f Out = Edge.Across() * (Edge.High == Refuge ? -1.0f : 1.0f);
			const FVector2f Along = FVector2f(-Out.Y, Out.X) * ((Edge.Length() * 0.25f + DoorHalf * 0.5f) * (Random.RandRange(0, 1) ? 1.0f : -1.0f));

			if (Edge.Length() > Module - 1.0f)
			{
				const FVector2f At = Edge.Middle() + Out * WallHalf + Along;

				AddMark(TEXT("Sign"), TEXT("House"), Lift(At, 150.0f), FMath::RadiansToDegrees(FMath::Atan2(-Out.Y, -Out.X)), Edge.Other(Refuge));

				const FVector2f Half(42.0f, 42.0f);
				Keep.Add(FBox2f(At - Half, At + Half));
			}

			return true;
		}

		// What they put between the door and themselves, and where they sleep.
		bool FurnishRefuge(TArray<int32>& Stands)
		{
			const FEdge& Edge = Edges[RefugeDoor];
			const FVector2f In = Edge.Across() * (Edge.High == Refuge ? 1.0f : -1.0f);
			const FVector2f Side(-In.Y, In.X);
			const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(-In.Y, -In.X));

			const TArray<int32> Anchors = AnchorsOf(Refuge);

			bool bPut = false;

			for (float Away = 260.0f; Away < 420.0f && !bPut; Away += 20.0f)
			{
				for (const float Aside : { 0.0f, 40.0f, -40.0f, 90.0f, -90.0f, 140.0f, -140.0f })
				{
					bPut = bPut || TryPut(Refuge, Barricade, Config.Sets[Barricade], Edge.Middle() + In * Away + Side * Aside, Yaw, Anchors, Stands);
				}
			}

			return bPut || Fail(TEXT("no barricade"));
		}

		// --- Walls, floors and roofs ---

		FBuildingPiece& AddPiece(FName Piece, const FVector3f& At, float Yaw, TArray<FName> Wear = {}, bool bGhost = false)
		{
			FBuildingPiece& New = Plan.Pieces.AddDefaulted_GetRef();
			New.Piece = Piece;
			New.At = At;
			New.Turn = FRotator3f(0.0f, Yaw, 0.0f);
			New.Wear = MoveTemp(Wear);
			New.bGhost = bGhost;
			return New;
		}

		FName WallOf(int32 Room) const
		{
			return Room == INDEX_NONE || Plan.Rooms[Room].bSky ? Version.Outside : Config.Kinds[Plan.Rooms[Room].Kind].Wall;
		}

		bool PutShell()
		{
			static const FName Core(TEXT("Brick"));

			for (FEdge& Edge : Edges)
			{
				if (Edge.Kind == EBuildingOpening::None)
				{
					DrawWindow(Edge);
				}

				if (Edge.Kind == EBuildingOpening::Open)
				{
					continue;
				}

				const bool bLong = Edge.Length() > Module - 1.0f;

				FName Piece = bLong ? TEXT("Wall_300") : TEXT("Wall_150");

				switch (Edge.Kind)
				{
				case EBuildingOpening::Door:
				case EBuildingOpening::Doorway:
				case EBuildingOpening::Barred:
				case EBuildingOpening::Exit: Piece = bLong ? TEXT("Wall_Door") : TEXT("Wall_150_Door"); break;
				case EBuildingOpening::Wide: Piece = TEXT("Wall_Wide"); break;
				case EBuildingOpening::Broken: Piece = TEXT("Wall_Broken"); break;
				case EBuildingOpening::Window: Piece = Edge.Piece.IsNone() ? FName(TEXT("Wall_WindowPair")) : Edge.Piece; break;
				default: break;
				}

				// Its +X is the outside of the building, or the higher side.
				const bool bToHigh = Edge.High == INDEX_NONE || (Edge.Low != INDEX_NONE && !Plan.Rooms[Edge.Low].bSky);
				const float Yaw = (Edge.bAlongY ? 0.0f : 90.0f) + (bToHigh ? 0.0f : 180.0f);
				const FVector2f Out = Edge.Across() * (bToHigh ? 1.0f : -1.0f);
				const FVector2f Run = Turned(FVector2f(0.0f, 1.0f), Yaw);
				const FVector2f Start = Edge.Middle() - Run * (Edge.Length() * 0.5f);

				const int32 Front = bToHigh ? Edge.High : Edge.Low;
				const int32 Back = bToHigh ? Edge.Low : Edge.High;

				FBuildingPiece& Wall = AddPiece(Piece, Lift(Start), Yaw, { WallOf(Front), WallOf(Back), Core });
				Wall.Shift = FVector2f(Random.RandRange(0, 5) / 6.0f, Random.RandRange(1, 9) * 0.1f);

				// The band painted along it has to meet the next one's.
				if (Wall.Wear.Contains(TEXT("Institution")))
				{
					Wall.Shift.Y = 0.0f;
				}

				const auto In = [&](FName What, float Along, float Up, bool bGhost) { AddPiece(What, Lift(Start + Run * Along, Up), Yaw, {}, bGhost); };

				const float Middle = Edge.Length() * 0.5f;

				if (Edge.Kind == EBuildingOpening::Door || Edge.Kind == EBuildingOpening::Doorway || Edge.Kind == EBuildingOpening::Barred || Edge.Kind == EBuildingOpening::Exit)
				{
					In(TEXT("RoomDoor_Frame"), Middle, 0.0f, true);

					if (Edge.Kind == EBuildingOpening::Barred)
					{
						// A leaf that is only a wall, and the planks on the side people come from.
						const bool bShutFront = Front != INDEX_NONE && Plan.Rooms[Front].bShut;

						AddPiece(*FString::Printf(TEXT("RoomDoor_%s"), *Version.Door.ToString()), Lift(Start + Run * (Middle - LeafLength * 0.5f)), Yaw);
						AddPiece(TEXT("RoomDoor_Planks"), Lift(Edge.Middle()), Yaw + (bShutFront ? 180.0f : 0.0f), {}, true);
					}
				}

				if (Edge.Kind == EBuildingOpening::Window)
				{
					const bool bOutside = Edge.Low == INDEX_NONE || Edge.High == INDEX_NONE;
					const bool bBoarded = (bOutside && Roll(Version.BoardedInTen)) || (Refuge != INDEX_NONE && Edge.Has(Refuge));
					const int32 Glass = Random.RandRange(0, 2);

					const auto Window = [&](const TCHAR* Kind, float Along, float Up)
					{
						In(*FString::Printf(TEXT("%s_Frame"), Kind), Along, Up, true);

						if (Glass < 2)
						{
							In(*FString::Printf(TEXT("%s_Glass%s"), Kind, Glass ? TEXT("Broken") : TEXT("")), Along, Up, Glass != 0);
						}

						if (bBoarded && Config.Pieces.Contains(*FString::Printf(TEXT("%s_Planks"), Kind)))
						{
							In(*FString::Printf(TEXT("%s_Planks"), Kind), Along, Up, true);
						}
					};

					if (Piece == TEXT("Wall_WindowPair")) { Window(TEXT("Window"), 79.0f, 95.0f); Window(TEXT("Window"), 221.0f, 95.0f); }
					else if (Piece == TEXT("Wall_WindowHigh")) { Window(TEXT("HighWindow"), 150.0f, 200.0f); }
					else if (Piece == TEXT("Wall_Shopfront")) { Window(TEXT("ShopWindow"), 150.0f, 40.0f); }
					else { Window(TEXT("Window"), 150.0f, 95.0f); }
				}
			}

			PutPosts();
			PutSlabs();

			// --- In the way ---

			for (const FBuildingPiece& Piece : Plan.Pieces)
			{
				if (!BlockPiece(*Ground, Piece))
				{
					return Fail(FString::Printf(TEXT("no piece %s"), *Piece.Piece.ToString()));
				}
			}

			for (int32 Index = 0; Index < Plan.Doors.Num(); ++Index)
			{
				const FBuildingDoor& Door = Plan.Doors[Index];
				const FVector2f Along = Turned(FVector2f(1.0f, 0.0f), Door.Yaw);

				if (Door.bExit)
				{
					// It never opens: whoever uses it is gone.
					Ground->Block(FBox(FVector(-3.0, -60.0, 0.0), FVector(3.0, 60.0, 199.0)).TransformBy(FTransform(FRotator(0.0, Door.Yaw, 0.0), FVector(Door.At))));
				}
				else
				{
					Ground->PutDoor(Index, Flat(Door.At), Along, Door.Latch);
				}
			}

			for (const FEdge& Edge : Edges)
			{
				if (Edge.Kind != EBuildingOpening::None && Edge.Kind != EBuildingOpening::Window && Edge.Kind != EBuildingOpening::Open)
				{
					const FVector2f Half = Edge.bAlongY ? FVector2f(DoorDepth + WallHalf, 0.0f) : FVector2f(0.0f, DoorDepth + WallHalf);
					const float Side = Edge.Kind == EBuildingOpening::Wide ? 130.0f : DoorHalf;
					const FVector2f Along = Edge.bAlongY ? FVector2f(0.0f, Side) : FVector2f(Side, 0.0f);

					Keep.Add(FBox2f(Edge.Middle() - Half - Along, Edge.Middle() + Half + Along));
				}
			}

			// --- The way in ---

			const FBuildingDoor* Way = Plan.Doors.FindByPredicate([](const FBuildingDoor& Each) { return Each.bExit; });

			if (!Way)
			{
				return Fail(TEXT("no way in"));
			}

			Plan.Start = Way->At - Lift(Turned(FVector2f(110.0f, 0.0f), Way->Yaw));
			Plan.StartYaw = FRotator3f::NormalizeAxis(Way->Yaw + 180.0f);
			StartCell = Ground->FindFree(Flat(Plan.Start), 30.0);

			return StartCell != INDEX_NONE || Fail(TEXT("no room at the way in"));
		}

		bool BlockPiece(FBuildingGround& Into, const FBuildingPiece& Piece) const
		{
			const FBuildingPieceInfo* Info = Config.Pieces.Find(Piece.Piece);

			if (Info && !Piece.bGhost)
			{
				for (const FBox& Box : Info->Blocks)
				{
					Into.Block(Moved(Box, Piece.At, Piece.Turn));
				}
			}

			return Info != nullptr;
		}

		void DrawWindow(FEdge& Edge)
		{
			const int32 Room = Edge.Low == INDEX_NONE ? Edge.High : Edge.High == INDEX_NONE ? Edge.Low : INDEX_NONE;

			if (Room == INDEX_NONE || Plan.Rooms[Room].bSky || Edge.Length() < Module - 1.0f || Version.Windows.IsEmpty() || !Roll(Version.WindowsInTen))
			{
				return;
			}

			static const FName Shopfront(TEXT("Wall_Shopfront"));

			const bool bFront = !Edge.bAlongY && Edge.From.Y < 1.0f;

			TArray<FName> Kinds = Version.Windows;

			// Only the street has shop windows, and it has them wherever it can.
			if (bFront && Kinds.Contains(Shopfront))
			{
				Kinds = { Shopfront };
			}
			else
			{
				Kinds.Remove(Shopfront);
			}

			if (!Kinds.IsEmpty())
			{
				Edge.Kind = EBuildingOpening::Window;
				Edge.Piece = Kinds[Random.RandRange(0, Kinds.Num() - 1)];
			}
		}

		// A post hides where walls of different directions meet, or where one ends.
		void PutPosts()
		{
			struct FMeet { int32 AlongX = 0; int32 AlongY = 0; int32 Room = INDEX_NONE; bool bOutside = false; };
			TMap<FIntPoint, FMeet> Meets;

			for (const FEdge& Edge : Edges)
			{
				if (Edge.Kind == EBuildingOpening::Open)
				{
					continue;
				}

				for (const FVector2f& End : { Edge.From, Edge.To })
				{
					FMeet& Meet = Meets.FindOrAdd(FIntPoint(FMath::RoundToInt32(End.X), FMath::RoundToInt32(End.Y)));

					++(Edge.bAlongY ? Meet.AlongY : Meet.AlongX);
					Meet.bOutside |= Edge.Low == INDEX_NONE || Edge.High == INDEX_NONE;

					for (const int32 Room : { Edge.Low, Edge.High })
					{
						if (Room != INDEX_NONE && (Meet.Room == INDEX_NONE || IsPassage(Room)))
						{
							Meet.Room = Room;
						}
					}
				}
			}

			Meets.KeySort([](const FIntPoint& A, const FIntPoint& B) { return A.X != B.X ? A.X < B.X : A.Y < B.Y; });

			for (const TPair<FIntPoint, FMeet>& Each : Meets)
			{
				const FMeet& Meet = Each.Value;

				if ((Meet.AlongX && Meet.AlongY) || Meet.AlongX + Meet.AlongY == 1)
				{
					AddPiece(TEXT("Wall_Post"), FVector3f(Each.Key.X, Each.Key.Y, 0.0f), 0.0f, { Meet.bOutside ? FName(TEXT("Concrete")) : WallOf(Meet.Room) });
				}
			}
		}

		void PutSlabs()
		{
			TArray<FIntPoint> Roofed;

			const auto Slab = [this](const FBox2f& Area, float Z, const TArray<FName>& Wear, FName Whole)
			{
				const FVector2f Size = Area.GetSize();
				const bool bWide = Size.X > Module - 1.0f, bDeep = Size.Y > Module - 1.0f;

				if (bWide && bDeep) { AddPiece(Whole, Lift(Area.Min, Z), 0.0f, Wear); }
				else if (bWide) { AddPiece(TEXT("Floor_300x150"), Lift(Area.Min, Z), 0.0f, Wear); }
				else if (bDeep) { AddPiece(TEXT("Floor_300x150"), FVector3f(Area.Max.X, Area.Min.Y, Z), 90.0f, Wear); }
				else { AddPiece(TEXT("Floor_150"), Lift(Area.Min, Z), 0.0f, Wear); }
			};

			for (int32 Index = 0; Index < Rooms.Num(); ++Index)
			{
				const FBuildingRoom& Room = Plan.Rooms[Index];
				const FBuildingKind& Kind = Config.Kinds[Room.Kind];

				for (const FIntPoint& Cell : Rooms[Index].Cells)
				{
					Slab(CellBox(Cell), 0.0f, { Kind.Floor }, TEXT("Floor_300"));

					if (!Room.bSky && !Room.bShut && CellBox(Cell).GetArea() > FMath::Square(Module) - 1.0f)
					{
						Roofed.Add(Cell);
					}
				}
			}

			Shuffle(Roofed, Random);

			Holes = TArray<FIntPoint>(Roofed.GetData(), FMath::Min(Version.Holes, Roofed.Num()));
			const TArray<FIntPoint> Hanging = Roofed.Num() > Holes.Num() ? TArray<FIntPoint>(Roofed.GetData() + Holes.Num(), FMath::Min(Roofed.Num() / 8, Roofed.Num() - Holes.Num())) : TArray<FIntPoint>();

			for (int32 Index = 0; Index < Rooms.Num(); ++Index)
			{
				const FBuildingRoom& Room = Plan.Rooms[Index];

				if (Room.bSky)
				{
					continue;
				}

				// Only where all of it is whole modules: the ceiling has no smaller piece.
				const bool bCeiling = Config.Kinds[Room.Kind].bCeiling && !Room.bShut && !Room.Areas.ContainsByPredicate([](const FBox2f& Each) { return Each.GetArea() < FMath::Square(Module) - 1.0f; });

				for (const FIntPoint& Cell : Rooms[Index].Cells)
				{
					const bool bHole = Holes.Contains(Cell);

					Slab(CellBox(Cell), Storey, { TEXT("Concrete") }, bHole ? TEXT("Floor_Broken") : TEXT("Floor_300"));

					if (bCeiling && !bHole)
					{
						AddPiece(Hanging.Contains(Cell) ? TEXT("Ceiling_Broken") : TEXT("Ceiling_300"), Lift(CellBox(Cell).Min, CeilingHeight), 0.0f, {}, true);
					}
				}
			}
		}

		// --- Furniture ---

		// Everything in the room can be walked to, and also with all of its doors
		// open: a leaf at rest is a wall.
		bool IsRoomOpen(int32 Room, const TArray<int32>& Anchors, const TArray<int32>& Goals) const
		{
			if (Anchors.IsEmpty())
			{
				return true;
			}

			FBuildingGround::FFlood Inside;
			Inside.Room = Room;

			const auto Reaches = [&]
			{
				Ground->Flood(Anchors[0], Inside, Scratch);

				const auto IsLost = [&Steps = Scratch](int32 Cell) { return Steps[Cell] == INDEX_NONE; };

				return !Anchors.ContainsByPredicate(IsLost) && !Goals.ContainsByPredicate(IsLost);
			};

			if (!Reaches())
			{
				return false;
			}

			BlockLeaves(*Ground, Plan, Room, 1);

			const bool bOpen = Reaches();

			BlockLeaves(*Ground, Plan, Room, -1);

			return bOpen;
		}

		// Where the ways through a room begin: its doors and openings.
		TArray<int32> AnchorsOf(int32 Room) const
		{
			TArray<int32> Anchors;

			for (const FEdge& Edge : Edges)
			{
				if (!Edge.Has(Room) || Edge.Kind == EBuildingOpening::None || Edge.Kind == EBuildingOpening::Window || Edge.Kind == EBuildingOpening::Broken || Edge.Kind == EBuildingOpening::Barred)
				{
					continue;
				}

				const FVector2f Point = Edge.Middle() + Edge.Across() * (Edge.High == Room ? 70.0f : -70.0f);
				const int32 Cell = Ground->FindFree(Point, Edge.Kind == EBuildingOpening::Open ? 100.0 : 25.0);

				if (Cell != INDEX_NONE && Ground->RoomAt(Cell) == Room)
				{
					Anchors.AddUnique(Cell);
				}
			}

			return Anchors;
		}

		bool TryPut(int32 Room, FName SetName, const FBuildingSet& Set, const FVector2f& At, float Yaw, const TArray<int32>& Anchors, TArray<int32>& Stands)
		{
			const FBox2f Space = FlatBox(Moved(Set.Space, Lift(At), FRotator3f(0.0f, Yaw, 0.0f)));

			for (float X = Space.Min.X + 1.0f; ; X = FMath::Min(X + 40.0f, Space.Max.X - 1.0f))
			{
				for (float Y = Space.Min.Y + 1.0f; ; Y = FMath::Min(Y + 40.0f, Space.Max.Y - 1.0f))
				{
					const int32 Cell = Ground->At(FVector2f(X, Y));

					if (Cell == INDEX_NONE || (Ground->RoomAt(Cell) != Room && Plan.FindRoom(FVector2f(X, Y)) != Room))
					{
						return false;
					}

					if (Y >= Space.Max.Y - 1.5f) { break; }
				}

				if (X >= Space.Max.X - 1.5f) { break; }
			}

			const auto Hits = [&Space](const FBox2f& Each) { return Touches(Space, Each); };

			if (Taken.ContainsByPredicate(Hits) || Keep.ContainsByPredicate(Hits))
			{
				return false;
			}

			TArray<FBox, TInlineAllocator<12>> There;

			for (const FBox& Box : Set.Blocks)
			{
				There.Add(Moved(Box, Lift(At), FRotator3f(0.0f, Yaw, 0.0f)));
				Ground->Block(There.Last());
				Lanes->Block(There.Last());
			}

			FPut Put;
			Put.Set = SetName;
			Put.Room = Room;
			Put.At = At;
			Put.Yaw = Yaw;
			Put.Look = Set.Look;

			bool bGood = true;

			if (!Set.Look.IsNone())
			{
				Put.LookAt = Lift(At + Turned(FVector2f(Set.LookAt.X, Set.LookAt.Y), Yaw), Set.LookAt.Z);
				Put.LookYaw = FRotator3f::NormalizeAxis(Yaw + Set.LookTurn.Yaw);
				Put.Stand = FindStand(Put);
				bGood = Put.Stand != INDEX_NONE;
			}

			if (!Set.Device.IsNone())
			{
				Put.Stand = FindFront(At, Yaw, Set.Space.Max.X, Room);
				bGood = Put.Stand != INDEX_NONE && (Config.Loose.Contains(Set.Device)
					|| HasWaysFrom(*Ground, StartCell, At + Turned(FVector2f(Set.DeviceAt.X, Set.DeviceAt.Y), Yaw), Put.Stand, IsPassage(Room)));
			}

			if (bGood && !There.IsEmpty())
			{
				TArray<int32> Goals = Stands;

				if (Put.Stand != INDEX_NONE)
				{
					Goals.Add(Put.Stand);
				}

				bGood = IsRoomOpen(Room, Anchors, Goals);
			}

			bGood = bGood && (There.IsEmpty() || !Lanes->Has(Lanes->Of(Room)) || Lanes->IsKept(Lanes->Of(Room), &At));

			if (!bGood)
			{
				for (const FBox& Box : There)
				{
					Ground->Block(Box, -1);
					Lanes->Block(Box, -1);
				}

				return false;
			}

			if (Put.Stand != INDEX_NONE)
			{
				Stands.Add(Put.Stand);
			}

			Taken.Add(Space);
			Puts.Add(Put);

			// Nothing comes to stand in front of whoever uses it, either.
			if (!Set.View.IsZero())
			{
				const FVector2f Way = Turned(FVector2f(Set.View), Yaw);
				const FVector2f Side = FVector2f(-Way.Y, Way.X) * 40.0f;
				const FVector2f Edge = Space.GetCenter() + Way * FMath::Abs(FVector2f::DotProduct(Space.GetExtent(), Way.GetAbs()));

				FBox2f Ahead(ForceInit);
				Ahead += Edge + Way * 5.0f - Side;
				Ahead += Edge + Way * 60.0f + Side;
				Keep.Add(Ahead);
			}

			return true;
		}

		// In front of it, as near as a body gets.
		int32 FindStand(const FPut& Put) const
		{
			const FBuildingSet* Look = Config.Emptied.Find(Put.Look);

			if (!Look)
			{
				return INDEX_NONE;
			}

			// Its drawers and doors, open, are not in the way; its body is.
			float Depth = 0.0f;

			for (const FBox& Box : Look->Blocks)
			{
				Depth = FMath::Max<float>(Depth, Box.Max.X);
			}

			return FindFront(Flat(Put.LookAt), Put.LookYaw, Depth, Put.Room);
		}

		int32 FindFront(const FVector2f& At, float Yaw, float Depth, int32 Room) const
		{
			const FVector2f Front = Turned(FVector2f(1.0f, 0.0f), Yaw);

			for (float Away = Depth + Config.Passage * 0.5f + 5.0f; Away < Depth + 115.0f; Away += 10.0f)
			{
				const int32 Cell = Ground->FindFree(At + Front * Away, 11.0);

				if (Cell != INDEX_NONE && Ground->RoomAt(Cell) == Room)
				{
					return Cell;
				}
			}

			return INDEX_NONE;
		}

		bool PutOne(int32 Room, FName SetName, const TArray<int32>& Anchors, TArray<int32>& Stands)
		{
			const FBuildingSet* Set = Config.Sets.Find(SetName);

			if (!Set)
			{
				UE_LOG(LogNevergone, Error, TEXT("[BuildingPlanner] No set %s"), *SetName.ToString());
				return false;
			}

			if (!Set->bWall)
			{
				const FBuildingRoom& There = Plan.Rooms[Room];

				const FPut* Faced = Set->Faces.IsNone() ? nullptr : Puts.FindByPredicate([&](const FPut& Each) { return Each.Room == Room && Each.Set == Set->Faces; });

				// Fewer places are good for these.
				const int32 Tries = !Lanes->Has(Room) && (Set->bMiddle || !Set->View.IsZero()) ? 30 : 14;

				for (int32 Try = 0; Try < Tries; ++Try)
				{
					const FBox2f& Area = There.Areas[Random.RandRange(0, There.Areas.Num() - 1)];
					// One draw a line: the order of two in a call is the compiler's.
					const float Y = FMath::GridSnap(Random.FRandRange(Area.Min.Y, Area.Max.Y), 10.0f);
					const float X = FMath::GridSnap(Random.FRandRange(Area.Min.X, Area.Max.X), 10.0f);
					FVector2f At(X, Y);
					float Yaw = Random.RandRange(0, 3) * 90.0f;

					if (Faced)
					{
						// In rows, and looking the other way to what they look at.
						const FVector2f Front = Turned(FVector2f(1.0f, 0.0f), Faced->Yaw);
						const FVector2f Side(-Front.Y, Front.X);
						const float Along = FMath::GridSnap(FVector2f::DotProduct(At - Faced->At, Front), 50.0f);

						At = Faced->At + Front * Along + Side * FMath::GridSnap(FVector2f::DotProduct(At - Faced->At, Side), 50.0f);
						Yaw = FRotator3f::NormalizeAxis(Faced->Yaw + 180.0f - FMath::RadiansToDegrees(FMath::Atan2(Set->View.Y, Set->View.X)));

						if (Along < 0.0f)
						{
							continue;
						}
					}

					if (HasView(Room, *Set, At, Yaw) && HasWayRound(Room, *Set, At, Yaw) && TryPut(Room, SetName, *Set, At, Yaw, Anchors, Stands))
					{
						return true;
					}
				}

				return false;
			}

			// Along the walls of the room.
			TArray<const FEdge*> Walls;

			for (const FEdge& Edge : Edges)
			{
				if (Edge.Has(Room) && Edge.Kind != EBuildingOpening::Open && Edge.Kind != EBuildingOpening::Wide)
				{
					Walls.Add(&Edge);
				}
			}

			for (int32 Try = 0; Try < 16 && !Walls.IsEmpty(); ++Try)
			{
				const FEdge& Edge = *Walls[Random.RandRange(0, Walls.Num() - 1)];
				const FVector2f In = Edge.Across() * (Edge.High == Room ? 1.0f : -1.0f);
				const float Yaw = Edge.bAlongY ? (In.X > 0.0f ? 0.0f : 180.0f) : (In.Y > 0.0f ? 90.0f : -90.0f);
				const FVector2f Run = Turned(FVector2f(0.0f, 1.0f), Yaw);

				const FVector2f At = Edge.Middle() + Run * FMath::GridSnap(Random.FRandRange(-Edge.Length() * 0.5f, Edge.Length() * 0.5f), 10.0f) + In * (WallHalf + 0.5f);

				if (HasWallBehind(Room, *Set, At, Run, In) && TryPut(Room, SetName, *Set, At, Yaw, Anchors, Stands))
				{
					return true;
				}
			}

			return false;
		}

		// Floor ahead of whoever uses it, and nothing in their face.
		bool HasView(int32 Room, const FBuildingSet& Set, const FVector2f& At, float Yaw) const
		{
			if (Set.View.IsZero())
			{
				return true;
			}

			const FBox2f Space = FlatBox(Moved(Set.Space, Lift(At), FRotator3f(0.0f, Yaw, 0.0f)));
			const FVector2f Way = Turned(FVector2f(Set.View), Yaw);
			const FVector2f Across(-Way.Y, Way.X);
			const FVector2f Edge = Space.GetCenter() + Way * FMath::Abs(FVector2f::DotProduct(Space.GetExtent(), Way.GetAbs()));

			for (const float Side : { -40.0f, 0.0f, 40.0f })
			{
				for (float Away = 20.0f; Away < 220.0f; Away += 30.0f)
				{
					const FVector2f Point = Edge + Way * Away + Across * Side;
					const int32 Cell = Ground->At(Point);

					if (Cell == INDEX_NONE || Ground->RoomAt(Cell) != Room || (Away < 60.0f && Taken.ContainsByPredicate([&Point](const FBox2f& Each) { return Each.IsInside(Point); })))
					{
						return false;
					}
				}
			}

			return true;
		}

		// For what goes in the middle: a body passes on every side of it.
		bool HasWayRound(int32 Room, const FBuildingSet& Set, const FVector2f& At, float Yaw) const
		{
			if (!Set.bMiddle)
			{
				return true;
			}

			const FBox2f Space = FlatBox(Moved(Set.Space, Lift(At), FRotator3f(0.0f, Yaw, 0.0f))).ExpandBy(Config.Passage + WallHalf);

			for (float X = Space.Min.X; X <= Space.Max.X; X += 30.0f)
			{
				for (float Y = Space.Min.Y; Y <= Space.Max.Y; Y += 30.0f)
				{
					const int32 Cell = Ground->At(FVector2f(X, Y));

					if (Cell == INDEX_NONE || Ground->RoomAt(Cell) != Room)
					{
						return false;
					}
				}
			}

			return !Taken.ContainsByPredicate([&Space](const FBox2f& Each) { return Touches(Space, Each); });
		}

		// All along its back, and not over a window it would cover.
		bool HasWallBehind(int32 Room, const FBuildingSet& Set, const FVector2f& At, const FVector2f& Run, const FVector2f& In) const
		{
			for (double Along = Set.Space.Min.Y + 1.0; ; Along = FMath::Min(Along + 60.0, Set.Space.Max.Y - 1.0))
			{
				const FVector2f Point = At + Run * static_cast<float>(Along) - In * (WallHalf + 0.5f);

				const FEdge* Edge = Edges.FindByPredicate([&](const FEdge& Each)
				{
					return Each.Has(Room) && Each.bAlongY == (FMath::Abs(In.X) > 0.5f) && FVector2f::Distance(Each.Middle(), Point) <= Each.Length() * 0.5f + 0.5f
						&& FMath::Abs(FVector2f::DotProduct(Each.Middle() - Point, In)) < 1.0f;
				});

				if (!Edge || Edge->Kind == EBuildingOpening::Open || Edge->Kind == EBuildingOpening::Wide
					|| (Edge->Kind == EBuildingOpening::Window && Set.Space.Max.Z > (Edge->Piece == TEXT("Wall_WindowHigh") ? 200.0 : Edge->Piece == TEXT("Wall_Shopfront") ? 60.0 : 100.0)))
				{
					return false;
				}

				if (Along >= Set.Space.Max.Y - 1.5)
				{
					return true;
				}
			}
		}

		bool PutFurniture()
		{
			// Finish moves it, with everything else.
			Plan.Bounds = FBox2f(FVector2f::ZeroVector, FVector2f(Xs.Last(), Ys.Last()));
			Lanes = MakeUnique<FLanes>(Config, Version, Plan);

			// Open to a passage, what is to be searched in the key room narrows it.
			for (const FPut& Put : Puts)
			{
				const FBuildingSet* Look = Config.Emptied.Find(Put.Look);

				for (const FBox& Box : Look ? Look->Blocks : TArray<FBox>())
				{
					Lanes->Block(Moved(Box, Put.LookAt, FRotator3f(0.0f, Put.LookYaw, 0.0f)));
				}
			}

			// The devices first, wherever one can be left running (HasWaysFrom), but
			// for where the player comes in.
			TArray<int32> May;

			for (int32 Index = 0; Index < Rooms.Num(); ++Index)
			{
				if (!Plan.Rooms[Index].bShut && Index != Refuge && Index != Ground->RoomAt(StartCell) && (IsPassage(Index) || HasTwoDoors(*Ground, StartCell, Index)))
				{
					May.Add(Index);
				}
			}

			Shuffle(May, Random);

			TMap<int32, TArray<int32>> Stands;

			for (const FName Device : Version.Devices)
			{
				const int32 At = May.IndexOfByPredicate([&](int32 Room) { return PutOne(Room, Device, AnchorsOf(Room), Stands.FindOrAdd(Room)); });

				if (At == INDEX_NONE)
				{
					return Fail(FString::Printf(TEXT("no place for the %s"), *Device.ToString()));
				}

				// The next one in another room.
				const int32 Room = May[At];
				May.RemoveAt(At);
				May.Add(Room);
			}

			// What the key room has to search, reachable from where it opens.
			for (FPut& Put : Puts)
			{
				if (Put.Set.IsNone())
				{
					Put.Stand = FindStand(Put);

					if (Put.Stand == INDEX_NONE)
					{
						return Fail(FString::Printf(TEXT("nobody reaches the %s of the key room"), *Put.Look.ToString()));
					}

					Stands.FindOrAdd(Put.Room).Add(Put.Stand);
				}
			}

			if ((Refuge != INDEX_NONE && !FurnishRefuge(Stands.FindOrAdd(Refuge))) || !PutLoose(Stands))
			{
				return false;
			}

			const FBuildingKind* RefugeKind = Config.Kinds.Find(TEXT("Refuge"));

			for (int32 Room = 0; Room < Rooms.Num(); ++Room)
			{
				const FBuildingKind& Kind = Room == Refuge && RefugeKind ? *RefugeKind : Config.Kinds[Plan.Rooms[Room].Kind];

				if (Plan.Rooms[Room].bShut || Kind.Sets.IsEmpty())
				{
					continue;
				}

				const TArray<int32> Anchors = AnchorsOf(Room);
				TArray<int32>& Mine = Stands.FindOrAdd(Room);

				int32 Left = FMath::RoundToInt32(Kind.Fill * Rooms[Room].Area + Random.FRandRange(-0.5f, 0.5f));

				TArray<int32> Used;
				Used.SetNumZeroed(Kind.Sets.Num());

				for (int32 Index = 0; Index < Kind.Sets.Num(); ++Index)
				{
					if (Kind.Sets[Index].bFirst && PutOne(Room, Kind.Sets[Index].Set, Anchors, Mine))
					{
						++Used[Index];
						--Left;
					}
				}

				for (int32 Misses = 0; Left > 0 && Misses < 10;)
				{
					float Total = 0.0f;

					for (int32 Index = 0; Index < Kind.Sets.Num(); ++Index)
					{
						Total += Used[Index] < Kind.Sets[Index].Most ? Kind.Sets[Index].Odds : 0.0f;
					}

					float Drawn = Random.FRand() * Total;
					int32 Chosen = INDEX_NONE;

					for (int32 Index = 0; Index < Kind.Sets.Num() && Chosen == INDEX_NONE; ++Index)
					{
						Drawn -= Used[Index] < Kind.Sets[Index].Most ? Kind.Sets[Index].Odds : 0.0f;
						Chosen = Drawn <= 0.0f && Used[Index] < Kind.Sets[Index].Most ? Index : INDEX_NONE;
					}

					if (Chosen == INDEX_NONE)
					{
						break;
					}

					if (PutOne(Room, Kind.Sets[Chosen].Set, Anchors, Mine))
					{
						++Used[Chosen];
						--Left;
					}
					else
					{
						++Misses;
					}
				}

				FillGaps(Room, Kind, Anchors, Mine);
			}

			FromStart = Ground->Flood(StartCell);

			return true;
		}

		// In a hall, whoever crouches is never far from the next thing to hide behind: what the draw left open
		// gets something in the middle of it, the widest first.
		void FillGaps(int32 Room, const FBuildingKind& Kind, const TArray<int32>& Anchors, TArray<int32>& Stands)
		{
			if (Rooms[Room].Area < Config.HallModules || Config.CoverGap <= 0.0f)
			{
				return;
			}

			TArray<FName> Middle;

			for (const FBuildingSetOdds& Each : Kind.Sets)
			{
				const FBuildingSet* Set = Config.Sets.Find(Each.Set);

				if (Set && Set->bMiddle && Set->Look.IsNone() && Set->Device.IsNone() && !FlatOnes(Set->Blocks, IsCover).IsEmpty())
				{
					Middle.AddUnique(Each.Set);
				}
			}

			if (Middle.IsEmpty())
			{
				return;
			}

			struct FSpot { FVector2f At; float Away; };
			TArray<FSpot> Open;

			for (const FBox2f& Area : Plan.Rooms[Room].Areas)
			{
				Open.Add({ Area.GetCenter(), UE_BIG_NUMBER });
			}

			const auto Near = [&Open](const TArray<FBox2f>& Things)
			{
				for (FSpot& Each : Open)
				{
					for (const FBox2f& Thing : Things)
					{
						Each.Away = FMath::Min(Each.Away, FMath::Sqrt(Thing.ComputeSquaredDistanceToPoint(Each.At)));
					}
				}
			};

			Near(GetThings(IsCover));

			// What costs is asking whether the room still works with it.
			for (int32 Asks = 0; Asks < MostAsks; )
			{
				const FSpot* Widest = Algo::MaxElementBy(Open, &FSpot::Away);

				if (!Widest || Widest->Away <= Config.CoverGap)
				{
					break;
				}

				const FVector2f There = Widest->At;
				const int32 Before = Puts.Num();

				for (int32 Try = 0; Try < 10 && Puts.Num() == Before; ++Try)
				{
					const FName Name = Middle[Random.RandRange(0, Middle.Num() - 1)];
					const FBuildingSet& Set = Config.Sets[Name];
					const float Y = FMath::GridSnap(Random.FRandRange(-120.0f, 120.0f), 10.0f);
					const float X = FMath::GridSnap(Random.FRandRange(-120.0f, 120.0f), 10.0f);
					const float Yaw = Random.RandRange(0, 3) * 90.0f;
					const FVector2f At = There + FVector2f(X, Y);

					if (HasWayRound(Room, Set, At, Yaw))
					{
						TryPut(Room, Name, Set, At, Yaw, Anchors, Stands);
						++Asks;
					}
				}

				// Asked once: with no place for anything, it stays as it is.
				Open.RemoveAll([&There](const FSpot& Each) { return Each.At.Equals(There, 1.0f); });

				if (Puts.Num() > Before)
				{
					TArray<FBox> New;
					AddBlocks(Puts.Last(), New);
					Near(FlatOnes(New, IsCover));
				}
			}
		}

		void AddBlocks(const FPut& Put, TArray<FBox>& Out) const
		{
			if (const FBuildingSet* Set = Config.Sets.Find(Put.Set))
			{
				for (const FBox& Box : Set->Blocks)
				{
					Out.Add(Moved(Box, Lift(Put.At), FRotator3f(0.0f, Put.Yaw, 0.0f)));
				}
			}
		}

		// The furniture that is like that, on the floor of the whole building.
		TArray<FBox2f> GetThings(TFunctionRef<bool(const FBox&)> Is) const
		{
			TArray<FBox> Found;

			for (const FBox& Box : KeyRoom ? KeyRoom->Blocks : TArray<FBox>())
			{
				Found.Add(Moved(Box, Lift(KeyAt), FRotator3f(0.0f, KeyYaw, 0.0f)));
			}

			for (const FPut& Put : Puts)
			{
				AddBlocks(Put, Found);
			}

			return FlatOnes(MoveTemp(Found), Is);
		}

		// What there is to be taken, each on a box by a wall, in rooms near and far.
		bool PutLoose(TMap<int32, TArray<int32>>& Stands)
		{
			TArray<FName> Kinds, Left;
			Config.Loose.GetKeys(Kinds);
			Kinds.Sort(FNameLexicalLess());

			for (const FName Kind : Kinds)
			{
				for (int32 Count = 0; Count < Config.Loose[Kind].Count; ++Count)
				{
					Left.Add(Kind);
				}
			}

			Shuffle(Left, Random);

			// From the nearest room to the farthest.
			const TArray<int32> Steps = Ground->Flood(StartCell);

			TArray<int32> May;
			TMap<int32, int32> StepsTo;

			for (int32 Index = 0; Index < Rooms.Num(); ++Index)
			{
				if (Plan.Rooms[Index].bShut || Index == Refuge)
				{
					continue;
				}

				int32& Fewest = StepsTo.Add(Index, MAX_int32);

				for (const FBox2f& Area : Plan.Rooms[Index].Areas)
				{
					const int32 Cell = Ground->FindFree(Area.GetCenter(), 100.0);
					Fewest = Cell == INDEX_NONE || Steps[Cell] == INDEX_NONE ? Fewest : FMath::Min(Fewest, Steps[Cell]);
				}

				May.Add(Index);
			}

			// The key of who shut themselves in: anywhere but where the player comes in.
			if (Refuge != INDEX_NONE && Plan.Doors[Edges[RefugeDoor].Door].bLocked)
			{
				TArray<int32> Others = May.FilterByPredicate([this](int32 Each) { return Each != Ground->RoomAt(StartCell); });
				Shuffle(Others, Random);

				if (!Others.ContainsByPredicate([&](int32 Room) { return PutOne(Room, RoomKey, AnchorsOf(Room), Stands.FindOrAdd(Room)); }))
				{
					return Fail(TEXT("nowhere for the key"));
				}
			}

			May.StableSort([&](int32 A, int32 B) { return StepsTo[A] < StepsTo[B]; });

			for (int32 Index = 0; Index < Left.Num(); ++Index)
			{
				// Each in its part of them, or in the next one with a place for it.
				for (int32 Try = 0; Try < May.Num(); ++Try)
				{
					const int32 Room = May[(Index * May.Num() / Left.Num() + Try) % May.Num()];

					if (PutOne(Room, Left[Index], AnchorsOf(Room), Stands.FindOrAdd(Room)))
					{
						break;
					}
				}
			}

			return true;
		}

		// --- What there is to find ---

		bool PutContainers()
		{
			TArray<int32> May;

			for (int32 Index = 0; Index < Puts.Num(); ++Index)
			{
				if (!Puts[Index].Look.IsNone() && Puts[Index].Stand != INDEX_NONE && FromStart[Puts[Index].Stand] != INDEX_NONE)
				{
					May.Add(Index);
				}
			}

			// --- The main one: far, where the version keeps it ---

			TArray<int32> Main = May.FilterByPredicate([this](int32 Each) { return Rooms[Puts[Each].Room].Zone->bMain; });

			if (Main.IsEmpty())
			{
				return Fail(TEXT("nowhere for the main one"));
			}

			Main.StableSort([this](int32 A, int32 B) { return FromStart[Puts[A].Stand] > FromStart[Puts[B].Stand]; });

			// A device calls them away from it, and not to it.
			const TArray<int32> Away = Main.FilterByPredicate([this](int32 Each)
			{
				return !Puts.ContainsByPredicate([&](const FPut& Other)
				{
					const FBuildingSet* Set = Config.Sets.Find(Other.Set);

					return Set && !Set->Device.IsNone() && !Config.Loose.Contains(Set->Device) && (Other.Room == Puts[Each].Room || FVector2f::Distance(Other.At, Flat(Puts[Each].LookAt)) < 900.0f);
				});
			});

			Main = Away.IsEmpty() ? Main : Away;

			TArray<int32> Chosen = { Main[Random.RandRange(0, FMath::Min(3, Main.Num()) - 1)] };

			// --- A third of the rooms with nothing, on purpose ---

			TArray<int32> Quiet;

			int32 Others = 0;

			for (int32 Index = 0; Index < Rooms.Num(); ++Index)
			{
				if (!IsPassage(Index) && !Plan.Rooms[Index].bShut)
				{
					++Others;

					if (Index != Refuge)
					{
						Quiet.Add(Index);
					}
				}
			}

			Shuffle(Quiet, Random);

			const auto HasAny = [&](int32 Room) { return May.ContainsByPredicate([&](int32 Each) { return Puts[Each].Room == Room; }); };

			// The ones with nothing to search are empty already.
			Quiet.StableSort([&](int32 A, int32 B) { return !HasAny(A) && HasAny(B); });

			for (int32 Left = FMath::RoundToInt32(Others / 3.0f) - (Refuge != INDEX_NONE), Index = 0; Index < Quiet.Num() && Left > 0; ++Index)
			{
				if (Quiet[Index] != Puts[Chosen[0]].Room)
				{
					Plan.Rooms[Quiet[Index]].bEmpty = true;
					--Left;
				}
			}

			// --- The others, a room at a time ---

			May.RemoveAll([&](int32 Each) { return Each == Chosen[0] || Plan.Rooms[Puts[Each].Room].bEmpty; });
			Shuffle(May, Random);

			const int32 Wanted = FMath::Max(Order.Crates, Version.Containers);

			for (int32 Round = 1; Chosen.Num() < Wanted && Round < 6; ++Round)
			{
				for (const int32 Each : May)
				{
					if (Chosen.Num() < Wanted && !Chosen.Contains(Each) && Algo::CountIf(Chosen, [&](int32 Other) { return Puts[Other].Room == Puts[Each].Room; }) < Round)
					{
						Chosen.Add(Each);
					}
				}
			}

			if (Chosen.Num() < Order.Crates)
			{
				return Fail(FString::Printf(TEXT("%d containers"), Chosen.Num()));
			}

			// --- The last crates are the locked ones ---

			for (int32 Crate = Order.Crates - 1, Moved = 0; Crate > 0 && Moved < 2; --Crate, ++Moved)
			{
				const auto Locks = [&](int32 Index) { const FContainerLook* Look = Config.Looks.Find(Puts[Chosen[Index]].Look); return Look && Look->Padlock; };

				for (int32 Index = 1; Index < Chosen.Num() && !Locks(Crate); ++Index)
				{
					if ((Index < Crate || Index >= Order.Crates) && Locks(Index))
					{
						Chosen.Swap(Index, Crate);
					}
				}
			}

			for (int32 Index = 0; Index < Chosen.Num(); ++Index)
			{
				FPut& Put = Puts[Chosen[Index]];
				Put.bChosen = true;

				FBuildingContainer& New = Plan.Containers.AddDefaulted_GetRef();
				New.Name = *FString::Printf(TEXT("Container_%d"), Index + 1);
				New.Look = Put.Look;
				New.At = Put.LookAt;
				New.Turn = FRotator3f(0.0f, Put.LookYaw, 0.0f);
				New.Stand = Lift(Ground->Where(Put.Stand));
				New.Room = Put.Room;
				New.bMain = Index == 0;
				New.Crate = Index < Order.Crates ? Index : INDEX_NONE;
			}

			// --- All the furniture, and what was already emptied ---

			const auto Add = [this](const TArray<FBuildingItem>& Items, const FVector3f& At, float Yaw)
			{
				for (const FBuildingItem& Item : Items)
				{
					FBuildingPiece& New = AddPiece(Item.Piece, At + Lift(Turned(FVector2f(Item.At.X, Item.At.Y), Yaw), Item.At.Z), 0.0f);
					New.Turn = FRotator3f(Item.Turn.Pitch, FRotator3f::NormalizeAxis(Item.Turn.Yaw + Yaw), Item.Turn.Roll);
				}
			};

			for (const FPut& Put : Puts)
			{
				if (const FBuildingSet* Set = Config.Sets.Find(Put.Set))
				{
					Add(Set->Items, Lift(Put.At), Put.Yaw);

					if (!Set->Device.IsNone())
					{
						AddMark(Config.Loose.Contains(Set->Device) ? FName(TEXT("Item")) : FName(TEXT("Device")), Set->Device, Lift(Put.At + Turned(FVector2f(Set->DeviceAt.X, Set->DeviceAt.Y), Put.Yaw), Set->DeviceAt.Z), Put.Yaw, Put.Room);
					}
				}

				if (!Put.Look.IsNone() && !Put.bChosen)
				{
					Add(Config.Emptied[Put.Look].Items, Put.LookAt, Put.LookYaw);
				}
			}

			return true;
		}

		void AddMark(FName Kind, FName What, const FVector3f& At, float Yaw, int32 Room)
		{
			FBuildingMark& New = Plan.Marks.AddDefaulted_GetRef();
			New.Kind = Kind;
			New.What = What;
			New.At = At;
			New.Yaw = Yaw;
			New.Room = Room;
		}

		// --- Who is there ---

		int32 FreeCell(int32 Room, TFunctionRef<bool(int32)> Fits, int32 Tries = 60)
		{
			const TArray<FBox2f>& Areas = Plan.Rooms[Room].Areas;

			for (int32 Try = 0; Try < Tries; ++Try)
			{
				const FBox2f& Area = Areas[Random.RandRange(0, Areas.Num() - 1)];
				const float Y = Random.FRandRange(Area.Min.Y, Area.Max.Y);
				const float X = Random.FRandRange(Area.Min.X, Area.Max.X);
				const int32 Cell = Ground->At(FVector2f(X, Y));

				if (Ground->IsFree(Cell) && Ground->RoomAt(Cell) == Room && Fits(Cell))
				{
					return Cell;
				}
			}

			return INDEX_NONE;
		}

		bool IsFarFromStart(int32 Cell) const
		{
			// Nobody waits in the room of the way in; in an open hall, at the other end of it.
			return Ground->RoomAt(Cell) != Ground->RoomAt(StartCell)
				&& FromStart[Cell] * FBuildingGround::Step >= ZombieFar && !SeesStart(Cell);
		}

		// From near enough to matter.
		bool SeesStart(int32 Cell) const
		{
			return FromStart[Cell] * FBuildingGround::Step < ZombieFarSeen && Ground->Sees(Ground->Where(StartCell), Ground->Where(Cell));
		}

		bool IsNearDoor(const FVector2f& Point, double Distance) const
		{
			return Plan.Doors.ContainsByPredicate([&](const FBuildingDoor& Each) { return FVector2f::Distance(Flat(Each.At), Point) < Distance; });
		}

		FBuildingZombie& AddZombie(EBuildingDuty Duty, int32 Cell, int32 Room)
		{
			FBuildingZombie& New = Plan.Zombies.AddDefaulted_GetRef();
			New.Name = *FString::Printf(TEXT("Zombie_%d_%d"), FMath::Abs(Order.Seed), Plan.Zombies.Num());
			New.Duty = Duty;
			New.At = Lift(Ground->Where(Cell));
			New.Yaw = Random.RandRange(0, 7) * 45.0f - 180.0f;
			New.Room = Room;
			return New;
		}

		bool PutGuard(const FString& Zones)
		{
			TArray<int32> May;

			for (int32 Index = 0; Index < Plan.Containers.Num(); ++Index)
			{
				const FBuildingContainer& Each = Plan.Containers[Index];

				if (IsIn(Each.Room, Zones) && !Plan.Zombies.ContainsByPredicate([&](const FBuildingZombie& Other) { return Other.Guards == Each.Name || (Other.Duty == EBuildingDuty::Guard && Other.Room == Each.Room && FVector3f::Distance(Other.At, Each.At) < 900.0f); }))
				{
					May.Add(Index);
				}
			}

			Shuffle(May, Random);

			// What is worth most first.
			May.StableSort([this](int32 A, int32 B) { return Plan.Containers[A].bMain && !Plan.Containers[B].bMain; });

			for (const int32 Each : May)
			{
				const FBuildingContainer& Target = Plan.Containers[Each];
				const FVector2f Stand = Flat(Target.Stand);

				const int32 Cell = FreeCell(Target.Room, [&](int32 There)
				{
					const double Distance = FVector2f::Distance(Ground->Where(There), Stand);

					return Distance > 90.0 && Distance < 400.0 && !IsNearDoor(Ground->Where(There), 170.0) && FromStart[There] != INDEX_NONE && IsFarFromStart(There);
				});

				if (Cell != INDEX_NONE)
				{
					FBuildingZombie& New = AddZombie(EBuildingDuty::Guard, Cell, Target.Room);
					New.Guards = Target.Name;

					// Never straight at a door: somebody has to be able to look in.
					const FVector2f Here = Flat(New.At);

					for (int32 Turn = 0; Turn < 8; ++Turn, New.Yaw += 45.0f)
					{
						const FVector2f Ahead = Turned(FVector2f(1.0f, 0.0f), New.Yaw);

						const bool bAtDoor = Plan.Doors.ContainsByPredicate([&](const FBuildingDoor& Door)
						{
							return (Door.Back == New.Room || Door.Front == New.Room) && FVector2f::DotProduct((Flat(Door.At) - Here).GetSafeNormal(), Ahead) > 0.4f;
						});

						if (!bAtDoor)
						{
							break;
						}
					}

					New.Yaw = FRotator3f::NormalizeAxis(New.Yaw);
					return true;
				}
			}

			return false;
		}

		bool PutPatrol(const FString& Zones)
		{
			// One point in each module of those zones, and around their middle.
			TArray<int32> Points;
			FVector2f Middle(0.0f, 0.0f);

			for (int32 Room = 0; Room < Rooms.Num(); ++Room)
			{
				if (!IsIn(Room, Zones) || Plan.Rooms[Room].bShut || Room == Ground->RoomAt(StartCell))
				{
					continue;
				}

				for (const FBox2f& Area : Plan.Rooms[Room].Areas)
				{
					const int32 Cell = Ground->FindFree(Area.GetCenter(), 100.0);

					if (Cell != INDEX_NONE && FromStart[Cell] != INDEX_NONE && !SeesStart(Cell))
					{
						Points.AddUnique(Cell);
						Middle += Ground->Where(Cell);
					}
				}
			}

			if (Points.Num() < 2)
			{
				return false;
			}

			Middle /= Points.Num();

			// A slice of the way around for each stop, and in it one of the farthest: a
			// round that follows a ring or a hall instead of cutting it.
			const int32 Slices = FMath::Clamp(Points.Num() / 2, 3, 6);
			const float First = Random.FRandRange(0.0f, 360.0f);

			TArray<TArray<int32>> Around;
			Around.SetNum(Slices);

			for (const int32 Each : Points)
			{
				const FVector2f Arm = Ground->Where(Each) - Middle;

				Around[FMath::Clamp(FMath::FloorToInt32(FRotator3f::ClampAxis(FMath::RadiansToDegrees(FMath::Atan2(Arm.Y, Arm.X)) - First) / 360.0f * Slices), 0, Slices - 1)].Add(Each);
			}

			TArray<int32> Stops;

			for (TArray<int32>& Slice : Around)
			{
				if (!Slice.IsEmpty())
				{
					Slice.StableSort([&](int32 A, int32 B) { return FVector2f::DistSquared(Ground->Where(A), Middle) > FVector2f::DistSquared(Ground->Where(B), Middle); });
					Stops.Add(Slice[Random.RandRange(0, FMath::DivideAndRoundUp(Slice.Num(), 2) - 1)]);
				}
			}

			for (int32 Index = Stops.Num() - 1; Index >= 0 && Stops.Num() > 2; --Index)
			{
				if (FVector2f::Distance(Ground->Where(Stops[Index]), Ground->Where(Stops[(Index + 1) % Stops.Num()])) < 250.0f)
				{
					Stops.RemoveAt(Index);
				}
			}

			if (Stops.Num() < 2)
			{
				return false;
			}

			if (Random.RandRange(0, 1))
			{
				Algo::Reverse(Stops);
			}

			// From the stop farthest from the way in.
			int32 Farthest = 0;

			for (int32 Index = 1; Index < Stops.Num(); ++Index)
			{
				Farthest = FromStart[Stops[Index]] > FromStart[Stops[Farthest]] ? Index : Farthest;
			}

			if (!IsFarFromStart(Stops[Farthest]))
			{
				return false;
			}

			FBuildingZombie& New = AddZombie(EBuildingDuty::Patrol, Stops[Farthest], Ground->RoomAt(Stops[Farthest]));

			for (int32 Index = 0; Index < Stops.Num(); ++Index)
			{
				New.Round.Add(Lift(Ground->Where(Stops[(Farthest + Index) % Stops.Num()])));
				New.Pauses.Add(Random.RandRange(3, 12) * 0.5f);
			}

			const FVector2f Ahead = Flat(New.Round[1]) - Flat(New.Round[0]);
			New.Yaw = FMath::RadiansToDegrees(FMath::Atan2(Ahead.Y, Ahead.X));

			// What it is there for: the nearest thing worth taking.
			double Nearest = UE_BIG_NUMBER;

			for (const FBuildingContainer& Each : Plan.Containers)
			{
				for (const FVector3f& Stop : New.Round)
				{
					const double Distance = FVector3f::Distance(Stop, Each.Stand) - (Each.bMain ? 600.0 : 0.0);

					if (Distance < Nearest)
					{
						Nearest = Distance;
						New.Guards = Each.Name;
					}
				}
			}

			return true;
		}

		bool PutBehind()
		{
			TArray<int32> Shut;

			for (int32 Index = 0; Index < Edges.Num(); ++Index)
			{
				if (Edges[Index].Kind == EBuildingOpening::Barred)
				{
					Shut.Add(Index);
				}
			}

			Shuffle(Shut, Random);

			for (const int32 Each : Shut)
			{
				const FEdge& Edge = Edges[Each];
				const int32 Room = Edge.Low != INDEX_NONE && Plan.Rooms[Edge.Low].bShut ? Edge.Low : Edge.High;

				if (Plan.Zombies.ContainsByPredicate([Room](const FBuildingZombie& Other) { return Other.Room == Room; }))
				{
					continue;
				}

				const FVector2f In = Edge.Across() * (Edge.High == Room ? 1.0f : -1.0f);
				const int32 Cell = Ground->FindFree(Edge.Middle() + In * 120.0f, 40.0);

				if (Cell != INDEX_NONE && Ground->RoomAt(Cell) == Room)
				{
					FBuildingZombie& New = AddZombie(EBuildingDuty::Behind, Cell, Room);
					New.Yaw = FMath::RadiansToDegrees(FMath::Atan2(-In.Y, -In.X));
					return true;
				}
			}

			return false;
		}

		bool PutZombies()
		{
			const int32 Wanted = Order.bExact ? FMath::Max(0, Order.Zombies) : FMath::Clamp(Order.Zombies, Version.FewestZombies, Version.MostZombies);

			for (const FBuildingPost& Post : Version.Posts)
			{
				if (Plan.Zombies.Num() >= Wanted)
				{
					break;
				}

				if (Order.Zombies < Post.From)
				{
					continue;
				}

				switch (Post.Duty)
				{
				case EBuildingDuty::Guard: PutGuard(Post.Zones); break;
				case EBuildingDuty::Patrol: PutPatrol(Post.Zones); break;
				default: PutBehind(); break;
				}
			}

			while (Plan.Zombies.Num() < Wanted && PutGuard(FString())) {}

			return Plan.Zombies.Num() >= FMath::Min(Wanted, Version.FewestZombies) || Fail(FString::Printf(TEXT("%d zombies"), Plan.Zombies.Num()));
		}

		// --- Everything else ---

		bool PutMarks()
		{
			if (!PutSurvivor())
			{
				return Fail(TEXT("nowhere for the survivor"));
			}

			PutKnocks();
			PutBodies();
			PutDead();
			PutCollapses();
			PutCracks();

			return true;
		}

		// Somebody waiting to be found: in their refuge, or in a room with no zombie that is not the one the
		// player comes in by. Crouched, and out of sight of every way into it.
		bool PutSurvivor()
		{
			TArray<int32> May;

			for (int32 Index = 0; Index < Rooms.Num() && Refuge == INDEX_NONE; ++Index)
			{
				const bool bZombie = Plan.Zombies.ContainsByPredicate([Index](const FBuildingZombie& Each) { return Each.Room == Index; });

				if (!IsPassage(Index) && !Plan.Rooms[Index].bShut && !bZombie && Index != Ground->RoomAt(StartCell))
				{
					May.Add(Index);
				}
			}

			Shuffle(May, Random);

			if (Refuge != INDEX_NONE)
			{
				May = { Refuge };
			}

			const TArray<FBox2f> Things = GetThings(IsHiding);

			return May.ContainsByPredicate([&](int32 Room)
			{
				TArray<FVector2f> Ways;

				for (const FEdge& Edge : Edges)
				{
					if (Edge.Has(Room) && Edge.Kind != EBuildingOpening::None && Edge.Kind != EBuildingOpening::Window && Edge.Kind != EBuildingOpening::Barred)
					{
						Ways.Add(Edge.Middle());
					}
				}

				const auto Hides = [&](int32 There, float Near)
				{
					const FVector2f At = Ground->Where(There);

					return Things.ContainsByPredicate([&](const FBox2f& Each) { return Each.ComputeSquaredDistanceToPoint(At) < FMath::Square(Near); }) && FromStart[There] != INDEX_NONE && FromStart[There] * FBuildingGround::Step > 600.0 && !IsNearDoor(At, 200.0)
						&& !Ways.ContainsByPredicate([&](const FVector2f& Way) { return !IsBehind(Things, Way, At); })
						&& !Plan.Containers.ContainsByPredicate([&](const FBuildingContainer& Each) { return FVector2f::Distance(Flat(Each.Stand), At) < 100.0f; })
						&& IsOutOfTheWay(At);
				};

				// Against what hides them, if there is a place.
				int32 Cell = FreeCell(Room, [&](int32 There) { return Hides(There, 85.0f); }, 250);

				if (Cell == INDEX_NONE)
				{
					Cell = FreeCell(Room, [&](int32 There) { return Hides(There, 400.0f); }, 250);
				}

				if (Cell == INDEX_NONE)
				{
					return false;
				}

				// Listening to the way somebody would come.
				const FVector2f* Nearest = Algo::MinElementBy(Ways, [&](const FVector2f& Way) { return FVector2f::DistSquared(Way, Ground->Where(Cell)); });
				const FVector2f To = Nearest ? *Nearest - Ground->Where(Cell) : FVector2f(1.0f, 0.0f);

				AddMark(TEXT("Survivor"), NAME_None, Lift(Ground->Where(Cell)), FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X)), Room);

				return true;
			});
		}

		// The modules of floor somebody walks on.
		float GetOpenFloor() const
		{
			float Floor = 0.0f;

			for (int32 Index = 0; Index < Rooms.Num(); ++Index)
			{
				Floor += Plan.Rooms[Index].bShut ? 0.0f : Rooms[Index].Area;
			}

			return Floor;
		}

		// What is free from wall to wall there, across the narrowest way.
		float WidthAt(const FVector2f& Point) const
		{
			constexpr float Most = 400.0f;

			float Best = Most * 2.0f;

			for (const float Yaw : { 0.0f, 45.0f, 90.0f, 135.0f })
			{
				const FVector2f Way = Turned(FVector2f(1.0f, 0.0f), Yaw);

				float Width = 0.0f;

				for (const float Side : { 1.0f, -1.0f })
				{
					for (float Away = 10.0f; Away < Most && Ground->IsFree(Ground->At(Point + Way * (Away * Side))); Away += 10.0f)
					{
						Width += 10.0f;
					}
				}

				Best = FMath::Min(Best, Width);
			}

			return Best + Config.Passage;
		}

		// What falls when somebody walks into it: on the ways people take, where
		// they are narrow, and one within earshot of each zombie.
		void PutKnocks()
		{
			TArray<FName> Kinds = Version.Knocks;

			if (Kinds.IsEmpty())
			{
				return;
			}

			// The ways from where the player comes in to everything there is.
			TArray<bool> On;
			On.SetNumZeroed(Ground->Num());

			TArray<int32> Ways;

			const auto Follow = [&](int32 To)
			{
				for (const int32 Cell : To != INDEX_NONE && FromStart[To] != INDEX_NONE ? Ground->Way(FromStart, To) : TArray<int32>())
				{
					if (!On[Cell])
					{
						On[Cell] = true;
						Ways.Add(Cell);
					}
				}
			};

			for (const FBuildingContainer& Each : Plan.Containers)
			{
				Follow(Ground->At(Flat(Each.Stand)));
			}

			for (const FBuildingDoor& Each : Plan.Doors)
			{
				Follow(Ground->FindFree(Flat(Each.At) + Turned(FVector2f(80.0f, 0.0f), Each.Yaw), 40.0));
			}

			for (int32 Room = 0; Room < Rooms.Num(); ++Room)
			{
				if (!Plan.Rooms[Room].bShut)
				{
					Follow(Ground->FindFree(Plan.Rooms[Room].Areas.Last().GetCenter(), 100.0));
				}
			}

			if (Ways.IsEmpty())
			{
				return;
			}

			int32 Count = 0;

			const auto TryOne = [&](TFunctionRef<bool(const FVector2f&)> Fits)
			{
				struct FPlace { FVector2f At; float Worth; };
				TArray<FPlace> May;

				for (int32 Try = 0; Try < 80 && May.Num() < 24; ++Try)
				{
					const FVector2f Way = Ground->Where(Ways[Random.RandRange(0, Ways.Num() - 1)]);
					const float Y = Random.FRandRange(-45.0f, 45.0f);
					const float X = Random.FRandRange(-45.0f, 45.0f);
					const float Luck = Random.FRandRange(0.0f, 150.0f);
					const FVector2f At = Way + FVector2f(X, Y);
					const FBox2f Space(At - FVector2f(32.0f, 32.0f), At + FVector2f(32.0f, 32.0f));

					const auto Hits = [&Space](const FBox2f& Each) { return Touches(Space, Each); };

					if (!Fits(At) || !Ground->IsFree(Ground->At(At)) || (Refuge != INDEX_NONE && Ground->RoomAt(Ground->At(At)) == Refuge) || FVector2f::Distance(At, Flat(Plan.Start)) < 350.0f || Taken.ContainsByPredicate(Hits) || Keep.ContainsByPredicate(Hits) || IsInWall(Space)
						|| Plan.Marks.ContainsByPredicate([&](const FBuildingMark& Each) { return Each.Kind == TEXT("Knock") && FVector2f::Distance(Flat(Each.At), At) < 350.0f; }))
					{
						continue;
					}

					May.Add({ At, WidthAt(At) + Luck });
				}

				May.StableSort([](const FPlace& A, const FPlace& B) { return A.Worth < B.Worth; });

				for (int32 Index = 0; Index < FMath::Min(May.Num(), 8); ++Index)
				{
					const FVector2f& At = May[Index].At;

					// Asked before it stands there: afterwards it is not free.
					const int32 Room = Ground->RoomAt(Ground->At(At));

					if (BlockForKnock(At))
					{
						Taken.Add(FBox2f(At - FVector2f(KnockHalf, KnockHalf), At + FVector2f(KnockHalf, KnockHalf)));
						AddMark(TEXT("Knock"), Kinds[Count++ % Kinds.Num()], Lift(At), Random.RandRange(0, 359), Room);
						return true;
					}
				}

				return false;
			};

			Shuffle(Kinds, Random);

			for (const FBuildingZombie& Zombie : Plan.Zombies)
			{
				const FVector2f Here = Flat(Zombie.At);

				const auto IsHeard = [&Here](const FVector2f& At) { const double Distance = FVector2f::Distance(At, Here); return Distance > 300.0 && Distance < 1100.0; };

				if (!Plan.Marks.ContainsByPredicate([&](const FBuildingMark& Each) { return Each.Kind == TEXT("Knock") && IsHeard(Flat(Each.At)); }))
				{
					TryOne(IsHeard);
				}
			}

			const int32 Wanted = Config.KnockOdds.Of(GetOpenFloor());

			for (int32 Tries = 0; Count < Wanted && Tries < Wanted + 6; ++Tries)
			{
				TryOne([](const FVector2f&) { return true; });
			}
		}

		// Everywhere there was a way to still has one.
		bool IsWhole() const
		{
			Ground->Flood(Ground->At(Flat(Plan.Start)), FBuildingGround::FFlood(), Scratch);

			for (int32 Cell = 0; Cell < Scratch.Num(); ++Cell)
			{
				if (Scratch[Cell] == INDEX_NONE && FromStart[Cell] != INDEX_NONE && Ground->IsFree(Cell))
				{
					return false;
				}
			}

			return true;
		}

		// Somebody standing there leaves room to pass, and nothing out of reach.
		bool IsOutOfTheWay(const FVector2f& At)
		{
			const FBox There(FVector(At.X - 35.0, At.Y - 35.0, 0.0), FVector(At.X + 35.0, At.Y + 35.0, 180.0));

			Ground->Block(There);

			const bool bOut = !Plan.Containers.ContainsByPredicate([&](const FBuildingContainer& Each) { return !Ground->IsFree(Ground->At(Flat(Each.Stand))); }) && IsWhole();

			Ground->Block(There, -1);

			return bOut;
		}

		// Puts it on the ground, unless somewhere would no longer be reached.
		bool BlockForKnock(const FVector2f& At)
		{
			const FBox There = BoxOfKnock(At, 0.0f);

			Ground->Block(There);

			const auto IsLost = [this](const FVector3f& Point) { return !Ground->IsFree(Ground->At(Flat(Point))); };

			// Nor before what is there to be taken or switched on.
			const auto IsShut = [this](const FPut& Put) { const FBuildingSet* Set = Config.Sets.Find(Put.Set); return Set && !Set->Device.IsNone() && !Ground->IsFree(Put.Stand); };

			bool bGood = !Plan.Containers.ContainsByPredicate([&](const FBuildingContainer& Each) { return IsLost(Each.Stand); }) && !Puts.ContainsByPredicate(IsShut)
				&& !Plan.Zombies.ContainsByPredicate([&](const FBuildingZombie& Each) { return IsLost(Each.At) || Each.Round.ContainsByPredicate(IsLost); })
				&& !Plan.Marks.ContainsByPredicate([&](const FBuildingMark& Each) { return Each.Kind == TEXT("Survivor") && IsLost(Each.At); });

			if (const int32 Room = bGood ? Ground->RoomAt(Ground->At(At)) : INDEX_NONE; Room != INDEX_NONE)
			{
				TArray<int32> Goals;

				for (const FBuildingContainer& Each : Plan.Containers)
				{
					if (Each.Room == Room)
					{
						Goals.Add(Ground->At(Flat(Each.Stand)));
					}
				}

				bGood = IsRoomOpen(Room, AnchorsOf(Room), Goals);
			}

			bGood = bGood && IsWhole();

			if (!bGood)
			{
				Ground->Block(There, -1);
			}

			return bGood;
		}

		bool IsInWall(const FBox2f& Space) const
		{
			return Edges.ContainsByPredicate([&Space](const FEdge& Edge)
			{
				const FVector2f Half = Edge.bAlongY ? FVector2f(WallHalf + 1.0f, 0.0f) : FVector2f(0.0f, WallHalf + 1.0f);

				return Edge.Kind != EBuildingOpening::Open && Touches(Space, FBox2f(Edge.From - Half, Edge.To + Half));
			});
		}

		// The dead: at the end of a corridor, behind a door, in a washroom, where
		// somebody ran out of ways.
		void PutBodies()
		{
			struct FEnd { FVector2f At; int32 Room; float Worth; };
			TArray<FEnd> Ends;

			for (int32 Index = 0; Index < Rooms.Num(); ++Index)
			{
				if (Plan.Rooms[Index].bShut || Index == Refuge)
				{
					continue;
				}

				const FBuildingKind& Kind = Config.Kinds[Plan.Rooms[Index].Kind];

				for (const FIntPoint& Cell : Rooms[Index].Cells)
				{
					int32 Ways = 0;

					for (const FIntPoint& Side : { FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1) })
					{
						Ways += RoomAt(Cell.X + Side.X, Cell.Y + Side.Y) == Index;
					}

					const float Worth = (Ways <= 1 && IsPassage(Index) ? 2.0f : 0.0f) + (Kind.bSmall ? 1.5f : 0.0f) + (Plan.Rooms[Index].bEmpty ? 1.0f : 0.0f) + Random.FRand();
					const FBox2f Box = CellBox(Cell);
					const float Y = Random.FRandRange(-60.0f, 60.0f);
					const float X = Random.FRandRange(-60.0f, 60.0f);
					const FVector2f At = Box.GetCenter() + FVector2f(X, Y);

					Ends.Add({ At, Index, Worth });
				}
			}

			Ends.StableSort([](const FEnd& A, const FEnd& B) { return A.Worth > B.Worth; });

			int32 Wanted = Random.RandRange(2, 3);

			for (const FEnd& Each : Ends)
			{
				const int32 Cell = Ground->FindFree(Each.At, 60.0);

				if (Wanted <= 0)
				{
					break;
				}

				if (Cell == INDEX_NONE || FromStart[Cell] == INDEX_NONE || FromStart[Cell] * FBuildingGround::Step < 500.0 || Ground->RoomAt(Cell) != Each.Room
					|| Plan.Marks.ContainsByPredicate([&](const FBuildingMark& Other) { return FVector2f::Distance(Flat(Other.At), Ground->Where(Cell)) < (Other.Kind == TEXT("Body") ? 700.0f : 180.0f); })
					|| Plan.Zombies.ContainsByPredicate([&](const FBuildingZombie& Other) { return FVector2f::Distance(Flat(Other.At), Ground->Where(Cell)) < 200.0f; }))
				{
					continue;
				}

				AddMark(TEXT("Body"), NAME_None, Lift(Ground->Where(Cell)), Random.RandRange(0, 359), Each.Room);
				--Wanted;
			}
		}

		// The zombies that lie there and stay dead: with only one on the floor, it
		// would be the one that gets up.
		void PutDead()
		{
			TArray<int32> May;

			for (int32 Index = 0; Index < Rooms.Num(); ++Index)
			{
				if (!Plan.Rooms[Index].bShut && Index != Refuge)
				{
					May.Add(Index);
				}
			}

			int32 Left = Config.Dead.Share.Of(GetOpenFloor());

			for (int32 Tries = Left * 12; Left > 0 && Tries > 0; --Tries)
			{
				const int32 Room = May[Random.RandRange(0, May.Num() - 1)];
				const float Yaw = Random.RandRange(0, 359);
				const FVector2f Way = Turned(FVector2f(1.0f, 0.0f), Yaw);

				const int32 Cell = FreeCell(Room, [&](int32 There)
				{
					const FVector2f At = Ground->Where(There);

					// All of it on free floor of the room.
					for (const float Along : { -60.0f, -30.0f, 30.0f, 60.0f })
					{
						const int32 Part = Ground->At(At + Way * Along);

						if (!Ground->IsFree(Part) || Ground->RoomAt(Part) != Room)
						{
							return false;
						}
					}

					return FromStart[There] != INDEX_NONE && FromStart[There] * FBuildingGround::Step > 300.0 && !IsNearDoor(At, 140.0)
						&& !Plan.Marks.ContainsByPredicate([&](const FBuildingMark& Each) { return FVector2f::Distance(Flat(Each.At), At) < (Each.Kind == TEXT("Dead") ? 350.0f : Each.Kind == TEXT("Body") ? 300.0f : 140.0f); })
						&& !Plan.Containers.ContainsByPredicate([&](const FBuildingContainer& Each) { return FVector2f::Distance(Flat(Each.Stand), At) < 110.0f; })
						&& !Plan.Zombies.ContainsByPredicate([&](const FBuildingZombie& Each) { return FVector2f::Distance(Flat(Each.At), At) < 200.0f; });
				}, 6);

				if (Cell != INDEX_NONE)
				{
					AddMark(TEXT("Dead"), NAME_None, Lift(Ground->Where(Cell)), Yaw, Room);
					--Left;
				}
			}
		}

		// The long cracks of the plaster, a few in the whole building: up a bare
		// wall, or out of the upper corner of a window.
		void PutCracks()
		{
			struct FWall { const FEdge* Edge; int32 Room; };
			TArray<FWall> Walls;

			for (const FEdge& Edge : Edges)
			{
				const bool bBare = Edge.Kind == EBuildingOpening::None && Edge.Length() > Module - 1.0f;

				for (const int32 Room : { Edge.Low, Edge.High })
				{
					if ((bBare || Edge.Kind == EBuildingOpening::Window) && Edge.Low != Edge.High && Room != INDEX_NONE && !Plan.Rooms[Room].bSky && !Plan.Rooms[Room].bShut
						&& Config.Cracked.Contains(Config.Kinds[Plan.Rooms[Room].Kind].Wall))
					{
						Walls.Add({ &Edge, Room });
					}
				}
			}

			Shuffle(Walls, Random);

			for (int32 Index = FMath::Min(Walls.Num(), Random.RandRange(3, 5)) - 1; Index >= 0; --Index)
			{
				const FEdge& Edge = *Walls[Index].Edge;
				const FVector2f Into = Edge.Across() * (Edge.High == Walls[Index].Room ? 1.0f : -1.0f);
				const FVector2f Along(-Into.Y, Into.X);
				const bool bWindow = Edge.Kind == EBuildingOpening::Window;

				// Beside whatever stands in the middle of it, or at the corner of the window.
				const float Aside = bWindow ? 0.0f : Random.FRandRange(-60.0f, 60.0f);

				AddMark(TEXT("Crack"), bWindow ? TEXT("CrackCorner") : TEXT("CrackLong"), Lift(Edge.Middle() + Into * WallHalf + Along * Aside, bWindow ? 245.0f : 150.0f),
					FMath::RadiansToDegrees(FMath::Atan2(-Into.Y, -Into.X)), Walls[Index].Room);
			}
		}

		// Where a passage may fall in without shutting anybody in.
		void PutCollapses()
		{
			TArray<FBuildingCollapse> May;

			for (int32 Index = 0; Index < Rooms.Num(); ++Index)
			{
				if (!IsPassage(Index) || Plan.Rooms[Index].bSky)
				{
					continue;
				}

				for (const FIntPoint& Cell : Rooms[Index].Cells)
				{
					// All of the passage across, from its first module.
					const auto Across = [&](const FIntPoint& Side)
					{
						FBox2f Whole = CellBox(Cell);

						for (FIntPoint Next = Cell + Side; RoomAt(Next.X, Next.Y) == Index; Next += Side)
						{
							Whole += CellBox(Next);
						}

						return Whole;
					};

					const FBox2f AcrossX = Across({ 1, 0 }), AcrossY = Across({ 0, 1 });
					const bool bFirstX = RoomAt(Cell.X - 1, Cell.Y) != Index, bFirstY = RoomAt(Cell.X, Cell.Y - 1) != Index;

					constexpr float Widest = Module * 2.0f + 1.0f;

					// Walls on both sides all along it: then what falls closes it. The
					// piece runs along its Y, across the passage.
					const auto Try = [&](const FBox2f& Across, float Yaw)
					{
						const bool bTurned = Yaw > 0.0f;
						const float Width = bTurned ? Across.GetSize().X : Across.GetSize().Y;

						for (const float Along : { 0.0f, -75.0f, 75.0f, -150.0f, 150.0f })
						{
							const FVector2f From = bTurned ? FVector2f(Across.Max.X, Across.GetCenter().Y + Along) : FVector2f(Across.GetCenter().X + Along, Across.Min.Y);

							bool bCloses = true;

							for (const float Deep : { -135.0f, 0.0f, 135.0f })
							{
								const auto Is = [&](float Side) { return Plan.FindRoom(From + Turned(FVector2f(Deep, Side), Yaw)) == Index; };

								bCloses &= Is(20.0f) && Is(Width - 20.0f) && !Is(-20.0f) && !Is(Width + 20.0f);
							}

							if (bCloses)
							{
								FBuildingCollapse& New = May.AddDefaulted_GetRef();
								New.At = Lift(From);
								New.Yaw = Yaw;
								New.Width = Width;
							}
						}
					};

					if (bFirstY && AcrossY.GetSize().Y < Widest)
					{
						Try(AcrossY, 0.0f);
					}

					if (bFirstX && AcrossX.GetSize().X < Widest)
					{
						Try(AcrossX, 90.0f);
					}
				}
			}

			Shuffle(May, Random);

			for (const FBuildingCollapse& New : May)
			{
				// Not where a leaf would open into what fell.
				const FBox There = BoxOf(New).ExpandBy(LeafRoom);

				if (Plan.Doors.ContainsByPredicate([&There](const FBuildingDoor& Each) { return There.IsInside(FVector(Each.At) + FVector(0.0, 0.0, 50.0)); }))
				{
					continue;
				}

				// Nor on what there is to take: it would wait for it to be taken. Nor on
				// one of their dead, that would stick out of it.
				const FBox Near = BoxOf(New).ExpandBy(110.0);

				if (Plan.Marks.ContainsByPredicate([&Near](const FBuildingMark& Each) { return (Each.Kind == TEXT("Item") || Each.Kind == TEXT("Dead")) && Near.IsInsideXY(FVector(Each.At)); }))
				{
					continue;
				}

				// Nor two in the same place.
				if (Plan.Collapses.ContainsByPredicate([&There](const FBuildingCollapse& Each) { return There.Intersect(BoxOf(Each)); }))
				{
					continue;
				}

				if (Plan.Collapses.Num() < 4 && IsCollapseSafe(Plan, *Ground, New, StartCell))
				{
					Plan.Collapses.Add(New);
				}
			}
		}

		// The way in goes to the origin, looking along +Y.
		bool Finish()
		{
			// What came down lies under its hole, where nothing else stands.
			for (const FIntPoint& Cell : Holes)
			{
				const FVector2f At = CellBox(Cell).GetCenter();

				const bool bFree = !Algo::AnyOf(TArray<FVector2f>{ { 0.0f, 0.0f }, { 60.0f, 0.0f }, { -60.0f, 0.0f }, { 0.0f, 60.0f }, { 0.0f, -60.0f } }, [&](const FVector2f& Off) { return !Ground->IsFree(Ground->At(At + Off)); });

				// Nor over anybody who lies or hides there.
				const bool bSomebody = Plan.Marks.ContainsByPredicate([&At](const FBuildingMark& Each)
				{
					return (Each.Kind == TEXT("Body") || Each.Kind == TEXT("Dead") || Each.Kind == TEXT("Survivor")) && FVector2f::Distance(FVector2f(Each.At.X, Each.At.Y), At) < 200.0f;
				});

				if (bFree && !bSomebody)
				{
					AddPiece(TEXT("Rubble_Low"), Lift(At), (Cell.X * 7 + Cell.Y * 13) * 40.0f, {}, true);
				}
			}

			const FVector3f By = -Plan.Start;
			const FVector2f Flatly = Flat(By);

			Plan.Start = FVector3f::ZeroVector;
			Plan.Bounds = FBox2f(Flatly, FVector2f(Xs.Last(), Ys.Last()) + Flatly);

			for (FBuildingRoom& Room : Plan.Rooms) { for (FBox2f& Area : Room.Areas) { Area = Area.ShiftBy(Flatly); } }
			for (FBuildingPiece& Each : Plan.Pieces) { Each.At += By; }
			for (FBuildingKeyPlace& Each : Plan.KeyPlaces) { Each.At += By; }
			for (FBuildingDoor& Each : Plan.Doors) { Each.At += By; }
			for (FBuildingContainer& Each : Plan.Containers) { Each.At += By; Each.Stand += By; }
			for (FBuildingMark& Each : Plan.Marks) { Each.At += By; }
			for (FBuildingCollapse& Each : Plan.Collapses) { Each.At += By; }

			for (FBuildingZombie& Each : Plan.Zombies)
			{
				Each.At += By;
				for (FVector3f& Stop : Each.Round) { Stop += By; }
			}

			for (int32 Index = 0; Index < Plan.Doors.Num(); ++Index)
			{
				Plan.Doors[Index].Name = *FString::Printf(TEXT("%s_%d"), Plan.Doors[Index].bExit ? TEXT("Exit") : TEXT("Door"), Index + 1);
			}

			return true;
		}

		const UBuildingConfig& Config;
		const FBuildingVersion& Version;
		const FBuildingOrder& Order;
		FRandomStream Random;
		FBuildingPlan& Plan;
		FString Why;

		// Where each column and each row of modules begins, and the end of the last.
		TArray<float> Xs, Ys;
		TArray<FString> Letters;
		TArray<int32> CellRooms;

		TArray<FRoom> Rooms;
		TMap<int32, FName> RoomKinds;
		TArray<FEdge> Edges;

		const UBuildingKeyRoom* KeyRoom = nullptr;
		FVector2f KeyAt = FVector2f::ZeroVector;
		float KeyYaw = 0.0f;

		// The room somebody shut themselves in, and the edge its only door is in.
		int32 Refuge = INDEX_NONE, RefugeDoor = INDEX_NONE;

		// The modules of roof that are broken.
		TArray<FIntPoint> Holes;

		TUniquePtr<FBuildingGround> Ground;
		TUniquePtr<FLanes> Lanes;
		int32 StartCell = INDEX_NONE;
		TArray<int32> FromStart;

		// For the floods that are over as soon as they are looked at.
		mutable TArray<int32> Scratch;

		TArray<FPut> Puts;

		// Where nothing else goes: what is there, and what has to stay clear.
		TArray<FBox2f> Taken, Keep;
	};

	// What is in the way, from the plan alone.
	void PutGround(const UBuildingConfig& Config, const FBuildingVersion& Version, const FBuildingPlan& Plan, FBuildingGround& Ground, FLanes* Lanes, TArray<FString>& Faults)
	{
		const auto Block = [&Ground, Lanes](const TArray<FBox>& Boxes, const FVector3f& At, const FRotator3f& Turn, bool bWall = false)
		{
			for (const FBox& Box : Boxes)
			{
				Ground.Block(Moved(Box, At, Turn));

				if (!bWall && Lanes)
				{
					Lanes->Block(Moved(Box, At, Turn));
				}
			}
		};

		for (int32 Index = 0; Index < Plan.Rooms.Num(); ++Index)
		{
			for (const FBox2f& Area : Plan.Rooms[Index].Areas)
			{
				Ground.PutRoom(Area, Index);
			}
		}

		for (const FBuildingPiece& Piece : Plan.Pieces)
		{
			const FBuildingPieceInfo* Info = Config.Pieces.Find(Piece.Piece);

			if (!Info)
			{
				Faults.Add(FString::Printf(TEXT("no piece %s"), *Piece.Piece.ToString()));
			}
			else if (!Piece.bGhost)
			{
				Block(Info->Blocks, Piece.At, Piece.Turn, Piece.Piece.ToString().StartsWith(TEXT("Wall_")) && !IsLowWall(Piece.Piece));
			}
		}

		for (const FBuildingKeyPlace& Place : Plan.KeyPlaces)
		{
			if (const UBuildingKeyRoom* Room = FindKeyRoom(Version, Place.Level))
			{
				Block(Room->Blocks, Place.At, FRotator3f(0.0f, Place.Yaw, 0.0f));
			}
			else
			{
				Faults.Add(FString::Printf(TEXT("no key room %s"), *Place.Level.ToString()));
			}
		}

		for (const FBuildingContainer& Each : Plan.Containers)
		{
			const FBuildingSet* Look = Config.Emptied.Find(Each.Look);

			if (Look && Config.Looks.Contains(Each.Look))
			{
				Block(Look->Blocks, Each.At, Each.Turn);
			}
			else
			{
				Faults.Add(FString::Printf(TEXT("no look %s"), *Each.Look.ToString()));
			}
		}

		for (const FBuildingMark& Mark : Plan.Marks)
		{
			if (Mark.Kind == TEXT("Device") && Mark.At.Z < 10.0f)
			{
				if (const FBuildingPieceInfo* Info = Config.Pieces.Find(Mark.What))
				{
					Block(Info->Blocks, Mark.At, FRotator3f(0.0f, Mark.Yaw, 0.0f));
				}
			}
			else if (Mark.Kind == TEXT("Knock"))
			{
				// Not in the way of whoever runs past somebody: they knock it over.
				Ground.Block(BoxOfKnock(Flat(Mark.At), Mark.At.Z));
			}
		}

		for (int32 Index = 0; Index < Plan.Doors.Num(); ++Index)
		{
			const FBuildingDoor& Door = Plan.Doors[Index];

			if (Door.bExit)
			{
				Block({ FBox(FVector(-3.0, -60.0, 0.0), FVector(3.0, 60.0, 199.0)) }, Door.At, FRotator3f(0.0f, Door.Yaw, 0.0f), true);
			}
			else
			{
				Ground.PutDoor(Index, Flat(Door.At), Turned(FVector2f(1.0f, 0.0f), Door.Yaw), Door.Latch);
			}
		}
	}
}

namespace
{
	// What hides whoever crouches, from the plan alone.
	TArray<FBox2f> GetHiding(const UBuildingConfig& Config, const FBuildingVersion& Version, const FBuildingPlan& Plan)
	{
		TArray<FBox> Found;

		const auto Add = [&Found](const TArray<FBox>& Boxes, const FVector3f& At, const FRotator3f& Turn)
		{
			for (const FBox& Box : Boxes)
			{
				Found.Add(Moved(Box, At, Turn));
			}
		};

		for (const FBuildingPiece& Piece : Plan.Pieces)
		{
			const FBuildingPieceInfo* Info = Piece.bGhost || (Piece.Piece.ToString().StartsWith(TEXT("Wall_")) && !IsLowWall(Piece.Piece)) ? nullptr : Config.Pieces.Find(Piece.Piece);

			if (Info)
			{
				Add(Info->Blocks, Piece.At, Piece.Turn);
			}
		}

		for (const FBuildingKeyPlace& Place : Plan.KeyPlaces)
		{
			if (const UBuildingKeyRoom* Room = FindKeyRoom(Version, Place.Level))
			{
				Add(Room->Blocks, Place.At, FRotator3f(0.0f, Place.Yaw, 0.0f));
			}
		}

		for (const FBuildingContainer& Each : Plan.Containers)
		{
			if (const FBuildingSet* Look = Config.Emptied.Find(Each.Look))
			{
				Add(Look->Blocks, Each.At, Each.Turn);
			}
		}

		return FlatOnes(MoveTemp(Found), IsHiding);
	}
}

int32 BuildingPlanner::GetTrySeed(int32 Seed, int32 Try)
{
	return Try == 0 ? Seed : static_cast<int32>(HashCombineFast(GetTypeHash(Seed), GetTypeHash(Try)) & 0x7fffffff);
}

bool BuildingPlanner::TryPlan(const UBuildingConfig& Config, const FBuildingOrder& Order, int32 Seed, FBuildingPlan& OutPlan, FString& OutWhy)
{
	OutPlan = FBuildingPlan();

	const FBuildingVersion* Version = Config.Versions.Find(Order.Version);

	if (!Version)
	{
		OutWhy = FString::Printf(TEXT("no version %s"), *Order.Version.ToString());
		return false;
	}

	OutPlan.Seed = Order.Seed;
	OutPlan.DrawnSeed = Seed;

	if (!FDraw(Config, *Version, Order, Seed, OutPlan).Draw(OutWhy))
	{
		return false;
	}

	OutPlan.Version = Order.Version;

	const TArray<FString> Faults = Check(Config, OutPlan);

	OutWhy = FString::Join(Faults, TEXT("; "));

	return Faults.IsEmpty();
}

FBuildingPlan BuildingPlanner::Plan(const UBuildingConfig& Config, const FBuildingOrder& Order)
{
	FBuildingPlan Plan;
	FString Why;

	for (int32 Try = 0; Try < Config.Tries; ++Try)
	{
		if (TryPlan(Config, Order, GetTrySeed(Order.Seed, Try), Plan, Why))
		{
			return Plan;
		}
	}

	UE_LOG(LogNevergone, Warning, TEXT("[BuildingPlanner] %s: seed %d gave nothing good in %d tries (%s): the reserve"), *Order.Version.ToString(), Order.Seed, Config.Tries, *Why);

	return Reserve(Config, Order);
}

FBuildingPlan BuildingPlanner::Reserve(const UBuildingConfig& Config, const FBuildingOrder& Order)
{
	FBuildingPlan Plan;
	FString Why;

	const FBuildingVersion* Version = Config.Versions.Find(Order.Version);

	// Its own numbers: what the place asks for may be what was wrong. None is still none.
	FBuildingOrder Own = Order;
	Own.bExact = Order.bExact && Order.Zombies <= 0;
	Own.Zombies = 0;

	if (Version && (TryPlan(Config, Order, Version->ReserveSeed, Plan, Why) || TryPlan(Config, Own, Version->ReserveSeed, Plan, Why)))
	{
		Plan.bReserve = true;
		return Plan;
	}

	UE_LOG(LogNevergone, Error, TEXT("[BuildingPlanner] The reserve of %s is no good: %s"), *Order.Version.ToString(), *Why);

	return FBuildingPlan();
}

void BuildingPlanner::Surprise(const UBuildingConfig& Config, FBuildingPlan& Plan, const FBuildingSurpriseOrder& Order)
{
	const FBuildingVersion* Version = Config.Versions.Find(Plan.Version);

	if (!Version || Plan.bSurprised)
	{
		return;
	}

	Plan.bSurprised = true;

	FRandomStream Random(HashCombineFast(GetTypeHash(Plan.DrawnSeed), FCrc::StrCrc32(TEXT("Surprises"))));

	// Every draw is made, whatever comes of it: one does not move the others.
	const bool bChanges = Random.FRand() < Config.Surprises.ReturnOdds;
	const EBuildingReturn Kinds[] = { EBuildingReturn::Move, EBuildingReturn::Collapse, EBuildingReturn::Infest };
	const EBuildingReturn Drawn = Kinds[Random.RandRange(0, 2)];
	const bool bLies = Random.FRand() < Config.Surprises.LyingOdds;

	Plan.Return = Order.Return.Get(bChanges ? Drawn : EBuildingReturn::Nothing);

	// Both of these are only where the rest of the building is reached without.
	const bool bMayInfest = Plan.Collapses.ContainsByPredicate([&Plan](const FBuildingCollapse& Each) { return !Plan.IsAtTheWayIn(FVector3f(BoxOf(Each).GetCenter())); });

	if ((Plan.Return == EBuildingReturn::Collapse && Plan.Collapses.IsEmpty()) || (Plan.Return == EBuildingReturn::Infest && !bMayInfest))
	{
		Plan.Return = EBuildingReturn::Move;
	}

	if (!Order.Lying.Get(bLies))
	{
		return;
	}

	FBuildingGround Ground(Plan.Bounds, Config.Passage * 0.5);
	TArray<FString> Faults;

	PutGround(Config, *Version, Plan, Ground, nullptr, Faults);

	const TArray<int32> Steps = Ground.Flood(Ground.At(Flat(Plan.Start)));

	// Not in the room of the way in: nobody waits there.
	const int32 First = Plan.FindRoom(Flat(Plan.Start));

	TArray<FBuildingMark> Places = Plan.Marks.FilterByPredicate([First](const FBuildingMark& Each) { return Each.Kind == TEXT("Body") && Each.Room != First; });

	Shuffle(Places, Random);

	const float Ahead = Config.Surprises.Lying.Ahead;

	for (const FBuildingMark& Place : Places)
	{
		const int32 FirstTurn = Random.RandRange(0, 15);

		for (int32 Turn = 0; Turn < 16; ++Turn)
		{
			const float Yaw = (FirstTurn + Turn) * 22.5f;
			const FVector2f Way = Turned(FVector2f(1.0f, 0.0f), Yaw);

			// All of it on free floor of the same room: from its feet to its head,
			// and where it stands up.
			bool bFits = true;

			for (float Along = -Ahead; Along <= 75.0f && bFits; Along += 25.0f)
			{
				const int32 Cell = Ground.At(Flat(Place.At) + Way * Along);

				bFits = Cell != INDEX_NONE && Ground.IsFree(Cell) && Steps[Cell] != INDEX_NONE && Ground.RoomAt(Cell) == Place.Room;
			}

			if (bFits)
			{
				FBuildingZombie& New = Plan.Zombies.AddDefaulted_GetRef();
				New.Name = *FString::Printf(TEXT("Zombie_%d_Lying"), FMath::Abs(Plan.Seed));
				New.Duty = EBuildingDuty::Lying;
				New.At = Place.At - FVector3f(Way.X, Way.Y, 0.0f) * Ahead;
				New.Yaw = Yaw;
				New.Room = Place.Room;
				return;
			}
		}
	}
}

TArray<FString> BuildingPlanner::Check(const UBuildingConfig& Config, const FBuildingPlan& Plan)
{
	TArray<FString> Faults;

	const FBuildingVersion* Version = Config.Versions.Find(Plan.Version);

	if (!Version)
	{
		return { TEXT("no such version") };
	}

	FBuildingGround Ground(Plan.Bounds, Config.Passage * 0.5);
	FLanes Lanes(Config, *Version, Plan);

	PutGround(Config, *Version, Plan, Ground, &Lanes, Faults);

	if (!Faults.IsEmpty())
	{
		return Faults;
	}

	// --- Everywhere can be walked to ---

	const int32 Start = Ground.At(Flat(Plan.Start));
	const TArray<int32> Steps = Ground.Flood(Start);

	const auto Reached = [&](const FVector2f& Point, double Near) { const int32 Cell = Ground.FindFree(Point, Near); return Cell != INDEX_NONE && Steps[Cell] != INDEX_NONE; };

	if (!Ground.IsFree(Start))
	{
		return { TEXT("the way in is not free") };
	}

	TArray<bool> RoomReached;
	RoomReached.SetNumZeroed(Plan.Rooms.Num());

	for (int32 Cell = 0; Cell < Ground.Num(); ++Cell)
	{
		if (Steps[Cell] != INDEX_NONE && Ground.RoomAt(Cell) != INDEX_NONE)
		{
			RoomReached[Ground.RoomAt(Cell)] = true;
		}
	}

	for (int32 Index = 0; Index < Plan.Rooms.Num(); ++Index)
	{
		if (RoomReached[Index] == Plan.Rooms[Index].bShut)
		{
			Faults.Add(FString::Printf(TEXT("room %d (%s) is %s"), Index, *Plan.Rooms[Index].Kind.ToString(), RoomReached[Index] ? TEXT("not shut") : TEXT("out of reach")));
		}
	}

	// --- Past a zombie, in every passage ---

	for (int32 Index = 0; Index < Plan.Rooms.Num(); ++Index)
	{
		const FBuildingRoom& Room = Plan.Rooms[Index];

		if (Lanes.Has(Index) && !Lanes.IsKept(Index))
		{
			Faults.Add(FString::Printf(TEXT("nobody runs past anybody in room %d (%s)"), Index, *Room.Kind.ToString()));
		}
	}

	// --- Something to throw and to leave, of each ---

	for (const TPair<FName, FBuildingLoose>& Each : Config.Loose)
	{
		if (Each.Value.Count > 0 && !Plan.Marks.ContainsByPredicate([&](const FBuildingMark& Mark) { return Mark.Kind == TEXT("Item") && Mark.What == Each.Key; }))
		{
			Faults.Add(FString::Printf(TEXT("no %s to be found"), *Each.Key.ToString()));
		}
	}

	// --- A device that can be left running ---

	for (const FBuildingMark& Mark : Plan.Marks)
	{
		if (Mark.Kind == TEXT("Device") && Plan.Rooms.IsValidIndex(Mark.Room))
		{
			const FBuildingZone* Zone = Version->Zones.FindByPredicate([&](const FBuildingZone& Each) { return Each.Letter.Equals(Plan.Rooms[Mark.Room].Zone, ESearchCase::CaseSensitive); });
			const int32 Stand = Ground.FindFree(Flat(Mark.At) + Turned(FVector2f(90.0f, 0.0f), Mark.Yaw), 70.0);

			if (Stand == INDEX_NONE || Ground.RoomAt(Stand) != Mark.Room || !HasWaysFrom(Ground, Start, Flat(Mark.At), Stand, Zone && Zone->bPassage))
			{
				Faults.Add(FString::Printf(TEXT("the %s is a trap"), *Mark.What.ToString()));
			}
		}
	}

	const FBuildingContainer* Main = Plan.FindMain();

	if (!Main)
	{
		return { TEXT("nothing to come for") };
	}

	for (const FBuildingContainer& Each : Plan.Containers)
	{
		if (!Reached(Flat(Each.Stand), 1.0))
		{
			Faults.Add(FString::Printf(TEXT("%s is out of reach"), *Each.Name.ToString()));
		}
	}

	for (const FBuildingMark& Mark : Plan.Marks)
	{
		if (Mark.Kind != TEXT("Body") && Mark.Kind != TEXT("Crack") && Mark.Kind != TEXT("Sign") && !Reached(Flat(Mark.At), 130.0))
		{
			Faults.Add(FString::Printf(TEXT("the %s is out of reach"), *Mark.Kind.ToString()));
		}
	}

	// --- Somebody to be found, and not at once ---

	const FBuildingMark* Survivor = Plan.Marks.FindByPredicate([](const FBuildingMark& Each) { return Each.Kind == TEXT("Survivor"); });

	if (!Survivor || !Plan.Rooms.IsValidIndex(Survivor->Room))
	{
		Faults.Add(TEXT("nobody to be found"));
	}
	else
	{
		const int32 Room = Survivor->Room;

		if (Room == Ground.RoomAt(Start))
		{
			Faults.Add(TEXT("the survivor is where the player comes in"));
		}

		const TArray<FBox2f> Things = GetHiding(Config, *Version, Plan);

		if (Plan.Doors.ContainsByPredicate([&](const FBuildingDoor& Each) { return (Each.Back == Room || Each.Front == Room) && !IsBehind(Things, Flat(Each.At), Flat(Survivor->At)); }))
		{
			Faults.Add(TEXT("the survivor is seen from a door"));
		}
	}

	for (int32 Index = 0; Index < Plan.Doors.Num(); ++Index)
	{
		if (!Plan.Doors[Index].bLocked)
		{
			continue;
		}

		FBuildingGround::FFlood Without;
		Without.ShutDoor = Index;

		const TArray<int32> Outside = Ground.Flood(Start, Without);

		// Only the refuge is behind it, and the key is not.
		const bool bKey = Plan.Marks.ContainsByPredicate([&](const FBuildingMark& Each)
		{
			const int32 Cell = Each.What == RoomKey ? Ground.FindFree(Flat(Each.At), 130.0) : INDEX_NONE;

			return Cell != INDEX_NONE && Outside[Cell] != INDEX_NONE && Each.Room != Ground.RoomAt(Start);
		});

		if (!bKey)
		{
			Faults.Add(TEXT("nobody finds the key"));
		}

		for (int32 Cell = 0; Cell < Ground.Num(); ++Cell)
		{
			if (Steps[Cell] != INDEX_NONE && Outside[Cell] == INDEX_NONE && Ground.RoomAt(Cell) != INDEX_NONE && !Plan.Rooms[Ground.RoomAt(Cell)].bRefuge
				&& FVector2f::Distance(Ground.Where(Cell), Flat(Plan.Doors[Index].At)) > 130.0f)
			{
				Faults.Add(FString::Printf(TEXT("a %s is behind the locked door"), *Plan.Rooms[Ground.RoomAt(Cell)].Kind.ToString()));
				break;
			}
		}
	}

	// --- And with every door open ---

	BlockLeaves(Ground, Plan, INDEX_NONE, 1, &Steps);

	const TArray<int32> Opened = Ground.Flood(Ground.At(Flat(Plan.Start)));

	for (const FBuildingContainer& Each : Plan.Containers)
	{
		if (Opened[Ground.At(Flat(Each.Stand))] == INDEX_NONE)
		{
			Faults.Add(FString::Printf(TEXT("a door open shuts the way to %s"), *Each.Name.ToString()));
		}
	}

	// Of each room, the floor that was reached and is not under a leaf.
	TArray<FIntPoint> Floor;
	Floor.SetNumZeroed(Plan.Rooms.Num());

	for (int32 Cell = 0; Cell < Ground.Num(); ++Cell)
	{
		if (Ground.RoomAt(Cell) != INDEX_NONE && Steps[Cell] != INDEX_NONE && Ground.IsFree(Cell))
		{
			++(Opened[Cell] == INDEX_NONE ? Floor[Ground.RoomAt(Cell)].X : Floor[Ground.RoomAt(Cell)].Y);
		}
	}

	for (int32 Index = 0; Index < Plan.Rooms.Num(); ++Index)
	{
		if (Floor[Index].X > Floor[Index].Y)
		{
			Faults.Add(FString::Printf(TEXT("a door open shuts the way to a %s"), *Plan.Rooms[Index].Kind.ToString()));
		}
	}

	BlockLeaves(Ground, Plan, INDEX_NONE, -1, &Steps);

	// --- Every door can be used, and its leaf is clear of the others ---

	TArray<int32> Exits;

	for (int32 Index = 0; Index < Plan.Doors.Num(); ++Index)
	{
		const FBuildingDoor& Door = Plan.Doors[Index];
		const FVector2f Along = Turned(FVector2f(1.0f, 0.0f), Door.Yaw) * 80.0f;

		const bool bBack = Reached(Flat(Door.At) - Along, 15.0), bFront = Door.bExit || Reached(Flat(Door.At) + Along, 15.0);

		if (!bBack || !bFront)
		{
			Faults.Add(FString::Printf(TEXT("%s has no way to it"), *Door.Name.ToString()));
		}

		if (Door.bExit)
		{
			Exits.Add(Ground.FindFree(Flat(Door.At) - Along, 15.0));
		}

		for (int32 Other = Index + 1; Other < Plan.Doors.Num(); ++Other)
		{
			if (LeafDistance(Door, Plan.Doors[Other]) < Config.LeafGap)
			{
				Faults.Add(FString::Printf(TEXT("the leaves of %s and %s meet"), *Door.Name.ToString(), *Plan.Doors[Other].Name.ToString()));
			}
		}
	}

	if (!Faults.IsEmpty() || Exits.IsEmpty())
	{
		Faults.Add(Exits.IsEmpty() ? TEXT("no way out") : TEXT("so nothing else was looked at"));
		return Faults;
	}

	// --- Two ways back that share no door, but for the only one of the room ---

	const int32 MainCell = Ground.At(Flat(Main->Stand));
	const TArray<int32> Back = Ground.Flood(MainCell);

	const auto GetsOut = [&Exits](const TArray<int32>& From) { return Exits.ContainsByPredicate([&From](int32 Exit) { return From[Exit] != INDEX_NONE; }); };

	if (!GetsOut(Back))
	{
		Faults.Add(TEXT("no way back"));
	}
	else if (Version->bTwoWays)
	{
		const int32 DoorsOfMain = Algo::CountIf(Plan.Doors, [Main](const FBuildingDoor& Each) { return !Each.bExit && (Each.Back == Main->Room || Each.Front == Main->Room); });

		for (const int32 Door : Ground.DoorsOnWay(Back, Start))
		{
			const bool bOnlyOne = DoorsOfMain == 1 && (Plan.Doors[Door].Back == Main->Room || Plan.Doors[Door].Front == Main->Room);

			FBuildingGround::FFlood Without;
			Without.ShutDoor = Door;

			if (!bOnlyOne && !GetsOut(Ground.Flood(MainCell, Without)))
			{
				Faults.Add(FString::Printf(TEXT("everything goes through %s"), *Plan.Doors[Door].Name.ToString()));
			}
		}
	}

	// --- A passage that falls in leaves another way ---

	for (const FBuildingCollapse& Each : Plan.Collapses)
	{
		if (!IsCollapseSafe(Plan, Ground, Each, Start))
		{
			Faults.Add(TEXT("a collapse shuts somebody in"));
		}
	}

	// --- About a third of the rooms with nothing ---

	int32 Quiet = 0, Empty = 0;

	for (int32 Index = 0; Index < Plan.Rooms.Num(); ++Index)
	{
		const FBuildingRoom& Room = Plan.Rooms[Index];
		const FBuildingZone* Zone = Version->Zones.FindByPredicate([&Room](const FBuildingZone& Each) { return Each.Letter.Equals(Room.Zone, ESearchCase::CaseSensitive); });

		if (Zone && !Zone->bPassage && !Room.bShut)
		{
			++Quiet;
			Empty += Room.bEmpty;

			if (Room.bEmpty && (Plan.Containers.ContainsByPredicate([Index](const FBuildingContainer& Each) { return Each.Room == Index; }) || Plan.Zombies.ContainsByPredicate([Index](const FBuildingZombie& Each) { return Each.Room == Index; })))
			{
				Faults.Add(FString::Printf(TEXT("room %d is not empty"), Index));
			}
		}
	}

	if (Quiet > 2 && (Empty * 5 < Quiet || Empty * 2 > Quiet))
	{
		Faults.Add(FString::Printf(TEXT("%d of %d rooms are empty"), Empty, Quiet));
	}

	// --- The six rules of the zombies ---

	bool bMainGuarded = false;

	for (const FBuildingZombie& Zombie : Plan.Zombies)
	{
		const FString Name = Zombie.Name.ToString();
		const FVector2f Here = Flat(Zombie.At);
		const int32 Cell = Ground.At(Here);

		if (!Ground.IsFree(Cell))
		{
			Faults.Add(Name + TEXT(" stands in something"));
			continue;
		}

		// None behind a door that does not open, but the one put there to be heard.
		if ((Steps[Cell] == INDEX_NONE) != (Zombie.Duty == EBuildingDuty::Behind))
		{
			Faults.Add(Name + (Steps[Cell] == INDEX_NONE ? TEXT(" is shut in") : TEXT(" is not shut in")));
			continue;
		}

		if (Zombie.Duty == EBuildingDuty::Behind)
		{
			continue;
		}

		const auto IsInFirst = [&](const FVector3f& Point) { return Ground.RoomAt(Ground.At(Flat(Point))) == Ground.RoomAt(Start); };

		const auto SeesStart = [&](const FVector3f& Point)
		{
			const int32 There = Ground.At(Flat(Point));

			return Steps[There] != INDEX_NONE && Steps[There] * FBuildingGround::Step < ZombieFarSeen && Ground.Sees(Ground.Where(Start), Flat(Point));
		};

		if (Steps[Cell] * FBuildingGround::Step < ZombieFar || IsInFirst(Zombie.At) || SeesStart(Zombie.At) || Zombie.Round.ContainsByPredicate(IsInFirst) || Zombie.Round.ContainsByPredicate(SeesStart))
		{
			Faults.Add(Name + TEXT(" is at the way in"));
		}

		// 1: each guards something.
		const FBuildingContainer* Guarded = Plan.Containers.FindByPredicate([&Zombie](const FBuildingContainer& Each) { return Each.Name == Zombie.Guards; });

		if (!Guarded)
		{
			Faults.Add(Name + TEXT(" guards nothing"));
			continue;
		}

		bMainGuarded |= Guarded->bMain;

		FBuildingGround::FFlood Away;
		Away.Avoid.Add(Here);
		Away.AvoidRadius = 250.0;

		const TArray<int32> Around = Ground.Flood(Start, Away);

		// 2: somewhere to look at it from, before it, a step away from hiding.
		bool bWatched = false;

		for (int32 Point = 0; Point < Ground.Num() && !bWatched; Point += 3)
		{
			if (Around[Point] == INDEX_NONE)
			{
				continue;
			}

			const FVector2f Where = Ground.Where(Point);
			const double Distance = FVector2f::Distance(Where, Here);

			if (Distance < 300.0 || Distance > 1500.0 || !Ground.Sees(Where, Here))
			{
				continue;
			}

			for (const FVector2f& Side : { FVector2f(90.0f, 0.0f), FVector2f(-90.0f, 0.0f), FVector2f(0.0f, 90.0f), FVector2f(0.0f, -90.0f) })
			{
				const int32 Hidden = Ground.At(Where + Side);

				bWatched |= Hidden != INDEX_NONE && Around[Hidden] != INDEX_NONE && !Ground.Sees(Where + Side, Here);
			}
		}

		// Through a door that has to be opened, there is the slit of the door.
		bWatched |= Plan.Doors.ContainsByPredicate([&](const FBuildingDoor& Door)
		{
			return !Door.bExit && (Door.Back == Zombie.Room || Door.Front == Zombie.Room) && Reached(Flat(Door.At), 90.0) && FVector2f::Distance(Flat(Door.At), Here) > 150.0f;
		});

		if (!bWatched)
		{
			Faults.Add(Name + TEXT(" cannot be watched"));
		}

		// 3: two of going around, waiting, a noise somewhere else and a door to shut.
		const int32 Target = Ground.At(Flat(Guarded->Stand));

		const bool bGoAround = Around[Target] != INDEX_NONE;
		const bool bWait = Zombie.Duty == EBuildingDuty::Patrol;
		const bool bDistract = Plan.Marks.ContainsByPredicate([&](const FBuildingMark& Each) { const double Distance = FVector2f::Distance(Flat(Each.At), Here); return (Each.Kind == TEXT("Knock") || Each.Kind == TEXT("Device")) && Distance > 250.0 && Distance < 1500.0; });
		const bool bDoor = Plan.Doors.ContainsByPredicate([&](const FBuildingDoor& Each) { return !Each.bExit && (Each.Back == Zombie.Room || Each.Front == Zombie.Room); });

		if (bGoAround + bWait + bDistract + bDoor < 2)
		{
			Faults.Add(Name + TEXT(" has one solution or none"));
		}

		// 6: a round with pauses, and hardly ever straight back.
		if (Zombie.Duty == EBuildingDuty::Patrol)
		{
			int32 TurnedBack = 0;

			for (int32 Index = 0; Index < Zombie.Round.Num(); ++Index)
			{
				const int32 Count = Zombie.Round.Num();
				const FVector2f Stop = Flat(Zombie.Round[Index]);
				const FVector2f In = (Stop - Flat(Zombie.Round[(Index + Count - 1) % Count])).GetSafeNormal();
				const FVector2f Out = (Flat(Zombie.Round[(Index + 1) % Count]) - Stop).GetSafeNormal();

				TurnedBack += FVector2f::DotProduct(In, Out) < -0.87f;

				const int32 StopCell = Ground.At(Stop);

				if (!Ground.IsFree(StopCell) || Steps[StopCell] == INDEX_NONE)
				{
					Faults.Add(Name + TEXT(" walks into something"));
				}
			}

			if (Zombie.Round.Num() < 2 || Zombie.Pauses.Num() != Zombie.Round.Num() || TurnedBack > 2)
			{
				Faults.Add(Name + TEXT(" has a poor round"));
			}
		}
	}

	// With fewer than the version has, somebody asked for so few.
	if (!bMainGuarded && Plan.Zombies.Num() >= Version->FewestZombies)
	{
		Faults.Add(TEXT("nobody guards the main one"));
	}

	return Faults;
}
