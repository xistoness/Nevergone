// Copyright Xyzto Works

#include "Building/BuildingScenes.h"

#include "ActorComponents/ExcursionCoverComponent.h"
#include "ActorComponents/ExcursionPistolComponent.h"
#include "ActorComponents/ExcursionThrowComponent.h"
#include "Building/BuildingBody.h"
#include "Building/BuildingConfig.h"
#include "Building/BuildingHordeSubsystem.h"
#include "Building/BuildingRubble.h"
#include "Building/BuildingSubsystem.h"
#include "Characters/CharacterBase.h"
#include "Characters/ExcursionSurvivorNPC.h"
#include "Characters/ExplorationEnemyCharacter.h"
#include "Nevergone.h"

#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"

namespace
{
	ACharacterBase* GetBody(const UWorld& World)
	{
		const APlayerController* Player = World.GetFirstPlayerController();

		return Player ? Cast<ACharacterBase>(Player->GetPawn()) : nullptr;
	}

	void StandAt(const UWorld& World, const FVector2D& At, const FVector2D& Towards)
	{
		if (ACharacterBase* Body = GetBody(World))
		{
			const FRotator Turn = FVector(Towards, 0.0).Rotation();

			Body->SetActorLocationAndRotation(FVector(At, Body->GetDefaultHalfHeight() + 5.0), Turn, false, nullptr, ETeleportType::ResetPhysics);
			Body->GetController()->SetControlRotation(Turn);
		}
	}
}

TArray<FNightFrame> BuildingScenes::Build(UWorld& World, const FString& Part)
{
	TArray<FNightFrame> Frames;

	UBuildingSubsystem* Building = UBuildingSubsystem::Get(&World);
	const UBuildingConfig* Config = UBuildingConfig::Get();

	if (!Building || !Building->IsBuilt() || !Config || !GetBody(World))
	{
		UE_LOG(LogNevergone, Error, TEXT("[BuildingScenes] No building to photograph in %s"), *GetNameSafe(&World));
		return Frames;
	}

	const FBuildingPlan& Plan = Building->GetPlan();
	const FBuildingVersion& Version = Config->Versions[Plan.Version];
	const bool bAll = Part == TEXT("All");

	// Nobody moves or comes after whoever holds the camera.
	TArray<AExplorationEnemyCharacter*> Zombies;

	for (TActorIterator<AExplorationEnemyCharacter> It(&World); It; ++It)
	{
		Zombies.Add(*It);

		if (AController* Mind = It->GetController())
		{
			Mind->Destroy();
		}
	}

	// Whoever waits to be found does not come to talk to the camera.
	for (TActorIterator<AExcursionSurvivorNPC> It(&World); It; ++It)
	{
		if (AController* Mind = It->GetController())
		{
			Mind->SetActorTickEnabled(false);
			It->Crouch();
		}
	}

	const auto LidOff = [&World]()
	{
		for (TActorIterator<AActor> It(&World); It; ++It)
		{
			const UPrimitiveComponent* Piece = Cast<UPrimitiveComponent>(It->GetRootComponent());

			if (Piece && It->GetClass() == AActor::StaticClass() && It->GetActorLocation().Z > 250.0)
			{
				It->SetActorHiddenInGame(true);
			}
		}
	};

	const auto View = [&Frames](const FString& Name, const FVector& Eye, const FVector& Look, float Fov)
	{
		FNightFrame& Frame = Frames.AddDefaulted_GetRef();
		Frame.Name = Name;
		Frame.Eye = Eye;
		Frame.Look = Look;
		Frame.Fov = Fov;
		Frame.bWidgets = false;

		return &Frame;
	};

	if (bAll || Part == TEXT("Passages"))
	{
		// The longest stretch of each kind of passage.
		TMap<FString, FBox2f> Longest;

		for (const FBuildingRoom& Room : Plan.Rooms)
		{
			const FBuildingZone* Zone = Version.Zones.FindByPredicate([&Room](const FBuildingZone& Each) { return Each.Letter.Equals(Room.Zone, ESearchCase::CaseSensitive); });

			if (!Zone || !Zone->bPassage || Zone->bSky)
			{
				continue;
			}

			// The areas are modules: joined along each axis, the stretch they make.
			for (const FBox2f& First : Room.Areas)
			{
				for (const bool bAlongX : { true, false })
				{
					FBox2f Stretch = First;

					for (bool bGrew = true; bGrew;)
					{
						bGrew = false;

						for (const FBox2f& Next : Room.Areas)
						{
							const bool bSame = bAlongX ? FMath::IsNearlyEqual(Next.Min.Y, First.Min.Y) && FMath::IsNearlyEqual(Next.Max.Y, First.Max.Y) && FMath::IsNearlyEqual(Next.Min.X, Stretch.Max.X)
								: FMath::IsNearlyEqual(Next.Min.X, First.Min.X) && FMath::IsNearlyEqual(Next.Max.X, First.Max.X) && FMath::IsNearlyEqual(Next.Min.Y, Stretch.Max.Y);

							if (bSame)
							{
								Stretch += Next;
								bGrew = true;
							}
						}
					}

					FBox2f& Best = Longest.FindOrAdd(Room.Zone, Stretch);

					if (Stretch.GetSize().GetMax() > Best.GetSize().GetMax())
					{
						Best = Stretch;
					}
				}
			}
		}

		for (const TPair<FString, FBox2f>& Each : Longest)
		{
			const FVector2D Size(Each.Value.GetSize());
			const bool bAlongX = Size.X > Size.Y;
			const FVector2D Along = bAlongX ? FVector2D(1.0, 0.0) : FVector2D(0.0, 1.0);
			const FVector2D Middle(Each.Value.GetCenter());

			// All of it across, of whatever strips it is made.
			FBox2f Whole = Each.Value;

			for (bool bGrew = true; bGrew;)
			{
				bGrew = false;

				for (const FBuildingRoom& Room : Plan.Rooms)
				{
					for (const FBox2f& Area : Room.Areas)
					{
						// Beside the middle of it, and touching.
						const FBox2f Strip = bAlongX ? FBox2f(FVector2f(Middle.X - 1.0f, Whole.Min.Y - 1.0f), FVector2f(Middle.X + 1.0f, Whole.Max.Y + 1.0f))
							: FBox2f(FVector2f(Whole.Min.X - 1.0f, Middle.Y - 1.0f), FVector2f(Whole.Max.X + 1.0f, Middle.Y + 1.0f));

						if (Room.Zone == Each.Key && Area.Intersect(Strip))
						{
							const FBox2f Before = Whole;

							Whole += bAlongX ? FBox2f(FVector2f(Whole.Min.X, Area.Min.Y), FVector2f(Whole.Max.X, Area.Max.Y)) : FBox2f(FVector2f(Area.Min.X, Whole.Min.Y), FVector2f(Area.Max.X, Whole.Max.Y));
							bGrew |= !(Whole == Before);
						}
					}
				}
			}

			const FVector2D Axis(Whole.GetCenter());
			const FVector2D From = Axis - Along * FMath::Min(Size.GetMax() * 0.5 - 150.0, 500.0);
			const FString Name = FString::Printf(TEXT("Passage_%s_%.0f"), *Each.Key, bAlongX ? Whole.GetSize().Y : Whole.GetSize().X);

			const auto Player = [&](const TCHAR* What, TFunction<void()> Before, float Wait = 2.0f)
			{
				FNightFrame& Frame = Frames.AddDefaulted_GetRef();
				Frame.Name = Name + What;
				Frame.Wait = Wait;
				Frame.Before = MoveTemp(Before);
			};

			Player(TEXT("_1Walk"), [&World, From, Along]() { StandAt(World, From, Along); });

			if (!Zombies.IsEmpty())
			{
				// One in the middle, and the player beside it.
				Player(TEXT("_2PastZombie"), [&World, From, Along, Zombie = TWeakObjectPtr<AExplorationEnemyCharacter>(Zombies[0]), Side = (bAlongX ? Whole.GetSize().Y : Whole.GetSize().X) * 0.5 - 9.0 - 45.0]()
				{
					const FVector2D Across(-Along.Y, Along.X);
					const FVector2D There = From + Along * 330.0;

					if (Zombie.IsValid())
					{
						Zombie->SetActorLocation(FVector(There, Zombie->GetActorLocation().Z), false, nullptr, ETeleportType::ResetPhysics);
					}

					StandAt(World, From + Along * 140.0 + Across * Side, Along);

					UE_LOG(LogNevergone, Log, TEXT("[BuildingScenes] Passing at %.0f cm of its middle"), Side);
				});
			}

			Player(TEXT("_3Cover"), [&World, From, Along, Side = (bAlongX ? Whole.GetSize().Y : Whole.GetSize().X) * 0.5 - 9.0 - 45.0]()
			{
				const FVector2D Across(-Along.Y, Along.X);

				StandAt(World, From + Along * 60.0 + Across * Side, Across);

				UExcursionCoverComponent* Cover = GetBody(World)->FindComponentByClass<UExcursionCoverComponent>();

				UE_CLOG(!Cover || !Cover->TryEnterCover(FVector(Across, 0.0), 80.0f), LogNevergone, Warning, TEXT("[BuildingScenes] No cover on that wall"));
			});

			Player(TEXT("_4Aim"), [&World, From, Along]()
			{
				if (UExcursionCoverComponent* Cover = GetBody(World)->FindComponentByClass<UExcursionCoverComponent>())
				{
					Cover->ExitCover(ECoverExitReason::Forced);
				}

				StandAt(World, From, Along);

				if (UExcursionThrowComponent* Throw = GetBody(World)->FindComponentByClass<UExcursionThrowComponent>())
				{
					Throw->BeginAim();
				}
			});

			Player(TEXT("_5After"), [&World]()
			{
				if (UExcursionThrowComponent* Throw = GetBody(World)->FindComponentByClass<UExcursionThrowComponent>())
				{
					Throw->CancelAim();
				}
			}, 0.5f);
		}
	}

	if (bAll || Part == TEXT("Rooms"))
	{
		for (int32 Index = 0; Index < Plan.Rooms.Num(); ++Index)
		{
			const FBuildingRoom& Room = Plan.Rooms[Index];

			FBox2f Whole = Room.Areas[0];

			for (const FBox2f& Area : Room.Areas)
			{
				Whole += Area;
			}

			// From the corner of its first module, across it.
			const FVector2f Eye = Room.Areas[0].GetCenter() + (Whole.Min - Whole.GetCenter()).GetSafeNormal() * 110.0f;

			View(FString::Printf(TEXT("Room%02d_%s"), Index, *Room.Kind.ToString()), FVector(Eye.X, Eye.Y, 190.0), FVector(Whole.GetCenter().X, Whole.GetCenter().Y, 100.0), 95.0f)->Wait = 1.0f;
		}
	}

	// One of each thing that is broken, from both sides.
	if (bAll || Part == TEXT("Broken"))
	{
		struct FBroken { FName Piece; FVector Middle; double Far; };

		for (const FBroken& Each : { FBroken{ TEXT("Wall_Broken"), FVector(0.0, 150.0, 75.0), 330.0 }, FBroken{ TEXT("Window_GlassBroken"), FVector(0.0, 0.0, 55.0), 170.0 },
			FBroken{ TEXT("ShopWindow_GlassBroken"), FVector(0.0, 0.0, 100.0), 330.0 }, FBroken{ TEXT("HighWindow_GlassBroken"), FVector(0.0, 0.0, 30.0), 220.0 } })
		{
			const FBuildingPiece* Piece = Plan.Pieces.FindByPredicate([&Each](const FBuildingPiece& One) { return One.Piece == Each.Piece; });

			for (const double Side : { 1.0, -1.0 })
			{
				if (Piece)
				{
					const FTransform There(FRotator(Piece->Turn), FVector(Piece->At));
					const FVector Middle = There.TransformPosition(Each.Middle);

					View(FString::Printf(TEXT("Broken_%s_%d"), *Each.Piece.ToString(), Side > 0.0 ? 1 : 2), Middle + There.TransformVector(FVector(Side, 0.35, 0.0)) * Each.Far + FVector(0.0, 0.0, 40.0), Middle, 75.0f);
				}
			}
		}

		if (const FBuildingPiece* Roof = Plan.Pieces.FindByPredicate([](const FBuildingPiece& One) { return One.Piece == TEXT("Floor_Broken"); }))
		{
			const FVector Middle = FTransform(FRotator(Roof->Turn), FVector(Roof->At)).TransformPosition(FVector(150.0, 150.0, 0.0));

			View(TEXT("Broken_Roof_1"), Middle + FVector(230.0, 160.0, -190.0), Middle, 85.0f);
			View(TEXT("Broken_Roof_2"), Middle + FVector(230.0, 160.0, -170.0), Middle - FVector(0.0, 0.0, 320.0), 85.0f);
		}
	}

	// The way out, from across the room and from beside it.
	if (bAll || Part == TEXT("Exit"))
	{
		for (const FBuildingDoor& Each : Plan.Doors)
		{
			if (Each.bExit)
			{
				const FVector2D Out(FRotator(0.0, Each.Yaw, 0.0).Vector());
				const FVector2D At(Each.At.X, Each.At.Y);

				View(TEXT("Exit_1Across"), FVector(At - Out * 520.0 + FVector2D(-Out.Y, Out.X) * 60.0, 165.0), FVector(At, 125.0), 85.0f);
				View(TEXT("Exit_2Beside"), FVector(At - Out * 230.0 - FVector2D(-Out.Y, Out.X) * 110.0, 165.0), FVector(At, 120.0), 85.0f);
			}
		}
	}

	// The room somebody shut themselves in, from outside to where they hide, and its key.
	if (bAll || Part == TEXT("Refuge"))
	{
		const int32 Refuge = Plan.Rooms.IndexOfByPredicate([](const FBuildingRoom& Each) { return Each.bRefuge; });

		for (const FBuildingDoor& Each : Plan.Doors)
		{
			if (Refuge != INDEX_NONE && (Each.Back == Refuge || Each.Front == Refuge) && !Each.bExit)
			{
				const FVector2D In = FVector2D(FRotator(0.0, Each.Yaw, 0.0).Vector()) * (Each.Front == Refuge ? 1.0 : -1.0);
				const FVector2D At(Each.At.X, Each.At.Y);

				View(TEXT("Refuge_1Outside"), FVector(At - In * 400.0 + FVector2D(-In.Y, In.X) * 90.0, 165.0), FVector(At, 130.0), 85.0f);
				View(TEXT("Refuge_2Inside"), FVector(At + In * 45.0, 165.0), FVector(At + In * 400.0, 60.0), 95.0f);
			}
		}

		for (const FBuildingMark& Each : Plan.Marks)
		{
			if (Each.Kind == TEXT("Survivor") || Each.What == TEXT("RoomKey"))
			{
				const FVector2D At(Each.At.X, Each.At.Y);
				const FVector2D Way(FRotator(0.0, Each.Yaw, 0.0).Vector());
				const bool bKey = Each.What == TEXT("RoomKey");

				View(bKey ? TEXT("Refuge_5Key") : TEXT("Refuge_3Survivor"), FVector(At + Way * (bKey ? 120.0 : 260.0), bKey ? 120.0 : 230.0), FVector(At, 50.0), 80.0f);

				// Last, and by itself: the lid does not come back.
				if (!bKey && !bAll)
				{
					View(TEXT("Refuge_9Above"), FVector(At - Way * 60.0, 1100.0), FVector(At, 0.0), 85.0f)->Before = LidOff;
				}
			}
		}
	}

	if (bAll || Part == TEXT("Marks"))
	{
		for (int32 Index = 0; Index < Plan.Marks.Num(); ++Index)
		{
			const FBuildingMark& Mark = Plan.Marks[Index];

			if (Mark.Room == INDEX_NONE || (Mark.Kind != TEXT("Body") && Mark.Kind != TEXT("Crack") && Mark.Kind != TEXT("Survivor") && Mark.Kind != TEXT("Item") && Mark.Kind != TEXT("Device") && Mark.Kind != TEXT("Dead") && Mark.Kind != TEXT("Knock")))
			{
				continue;
			}

			// From the side of its room a wall is seen from, or from its middle.
			const FVector At(Mark.At);
			const FVector2D Middle(Plan.Rooms[Mark.Room].Areas[0].GetCenter());
			const FVector2D Way = Mark.Kind == TEXT("Crack") ? -FVector2D(FRotator(0.0, Mark.Yaw, 0.0).Vector()) : (Middle - FVector2D(At)).GetSafeNormal();

			FNightFrame* Frame = View(FString::Printf(TEXT("Mark%02d_%s"), Index, *(Mark.What.IsNone() ? Mark.Kind : Mark.What).ToString()), FVector(FVector2D(At) + Way * 240.0, 170.0), At, 80.0f);
			Frame->Wait = 1.0f;

			// Behind the camera: what can be taken shines to whoever comes near.
			Frame->Before = [&World, At = FVector2D(At) + Way * 300.0, Way]() { StandAt(World, At, -Way); };
		}

		for (int32 Index = 0; Index < FMath::Min(Plan.Containers.Num(), 6); ++Index)
		{
			const FBuildingContainer& Each = Plan.Containers[Index];
			const FVector2D There(FVector(Each.At)), Stand(FVector(Each.Stand));
			const FVector2D Way = (Stand - There).GetSafeNormal();

			FNightFrame* Frame = View(FString::Printf(TEXT("Container%d_%s"), Index + 1, *Each.Look.ToString()), FVector(Stand + Way * 60.0, 170.0), FVector(There, 60.0), 85.0f);
			Frame->Wait = 1.0f;
			Frame->Before = [&World, At = Stand + Way * 110.0, Way]() { StandAt(World, At, -Way); };
		}
	}

	// Somebody of the group, as if they had died at each of the first places.
	if (bAll || Part == TEXT("Marks") || Part == TEXT("Bodies"))
	{
		int32 Count = 0;

		for (const FBuildingContainer& Each : Plan.Containers)
		{
			if (Count == 3)
			{
				break;
			}

			const FVector At(Each.Stand);

			if (const ABuildingBody* Body = Building->AddBody(*FString::Printf(TEXT("SceneBody_%d"), Count), Count, FText::GetEmpty(), At, Count * 100.0f))
			{
				const FVector There = Body->GetActorLocation();

				View(FString::Printf(TEXT("Body%d_Near"), Count + 1), At + (At - There).GetSafeNormal2D() * 60.0 + FVector(0.0, 0.0, 165.0), There, 90.0f)->Wait = 1.0f;
				View(FString::Printf(TEXT("Body%d_Above"), Count + 1), There + FVector(1.0, 0.0, 225.0), There, 95.0f)->Wait = 0.5f;
				++Count;
			}
		}
	}

	// Who lies among the dead, and what may fall: before, and after.
	if (bAll || Part == TEXT("Surprises"))
	{
		for (const FBuildingZombie& Each : Plan.Zombies)
		{
			const AExplorationEnemyCharacter* Zombie = Each.Duty == EBuildingDuty::Lying ? Building->Find<AExplorationEnemyCharacter>(Each.Name) : nullptr;

			if (Zombie)
			{
				const FVector There = Zombie->GetLyingLocation() * FVector(1.0, 1.0, 0.0);
				const FVector Side = Zombie->GetActorRightVector();

				View(TEXT("Lying_Near"), There + Side * 170.0 + FVector(0.0, 0.0, 165.0), There, 80.0f)->Wait = 1.0f;
				View(TEXT("Lying_Behind"), There - Zombie->GetActorForwardVector() * 330.0 + FVector(0.0, 0.0, 165.0), There, 80.0f)->Wait = 1.0f;
			}
		}

		for (int32 Index = 0; Index < Plan.Collapses.Num(); ++Index)
		{
			ABuildingRubble* Rubble = Building->FindCollapse(Index);

			const FVector Middle = Rubble->GetSpace().GetCenter() * FVector(1.0, 1.0, 0.0);
			const FVector Eye = Middle - Rubble->GetActorForwardVector() * 420.0 + FVector(0.0, 0.0, 165.0);

			View(FString::Printf(TEXT("Collapse%d_1Before"), Index + 1), Eye, Middle + FVector(0.0, 0.0, 190.0), 85.0f)->Wait = 1.0f;
			View(FString::Printf(TEXT("Collapse%d_2After"), Index + 1), Eye, Middle + FVector(0.0, 0.0, 120.0), 85.0f)->Before = [Rubble]() { Rubble->Fall(false); };
		}
	}

	// The pistol in hand, and somebody coming in by a window.
	if (Part == TEXT("Pistol"))
	{
		const auto Player = [&Frames](const TCHAR* Name, float Wait, TFunction<void(UExcursionPistolComponent&)> Before, UWorld* Where)
		{
			FNightFrame& Frame = Frames.AddDefaulted_GetRef();
			Frame.Name = Name;
			Frame.Wait = Wait;
			Frame.Before = [Where, Before = MoveTemp(Before)]()
			{
				if (UExcursionPistolComponent* Pistol = GetBody(*Where)->FindComponentByClass<UExcursionPistolComponent>())
				{
					Before(*Pistol);
				}
			};
		};

		// Where there is the most room ahead.
		const FVector Stand(Plan.FindMain()->Stand);

		FVector Way = FVector::ForwardVector;
		double Most = 0.0;

		for (int32 Turn = 0; Turn < 360; Turn += 15)
		{
			const FVector Each = FRotator(0.0, Turn, 0.0).Vector();
			const FVector From = Stand + FVector(0.0, 0.0, 120.0);

			FHitResult Hit;

			const double Free = World.LineTraceSingleByChannel(Hit, From, From + Each * 1500.0, ECC_Visibility) ? Hit.Distance : 1500.0;

			if (Free > Most)
			{
				Most = Free;
				Way = Each;
			}
		}

		const FVector Beside = Stand + FVector(0.0, 0.0, 130.0) + FVector(-Way.Y, Way.X, 0.0) * -170.0 + Way * 60.0;

		Player(TEXT("Pistol_1Drawn"), 1.5f, [&World, Stand, Way](UExcursionPistolComponent& Pistol)
		{
			StandAt(World, FVector2D(Stand), FVector2D(Way));
			Pistol.SetDrawn(true);
		}, &World);
		Player(TEXT("Pistol_2Aim"), 1.5f, [](UExcursionPistolComponent& Pistol) { Pistol.SetAiming(true); }, &World);
		View(TEXT("Pistol_3AimSide"), Beside, Stand + FVector(0.0, 0.0, 130.0), 75.0f)->Wait = 0.5f;
		Player(TEXT("Pistol_4Shot"), 0.05f, [](UExcursionPistolComponent& Pistol) { Pistol.SetTrigger(true); }, &World);
		Player(TEXT("Pistol_5Reload"), 0.7f, [](UExcursionPistolComponent& Pistol) { Pistol.LetGo(); Pistol.Reload(); }, &World);
		Player(TEXT("Pistol_6Away"), 1.5f, [](UExcursionPistolComponent& Pistol) { Pistol.SetDrawn(false); }, &World);

		// Soon, and the camera before whichever window it is.
		Player(TEXT("Window_1Through"), 2.55f, [&World, Stand](UExcursionPistolComponent&)
		{
			FBuildingHorde& Numbers = const_cast<UBuildingConfig*>(UBuildingConfig::Get())->Horde;
			Numbers.FirstLeast = Numbers.FirstMost = 2.0f;

			UBuildingHordeSubsystem* Horde = UBuildingHordeSubsystem::Get(&World);

			Horde->OnBorn.AddLambda([&World, Horde](AExplorationEnemyCharacter&, const FBuildingEntry& Entry)
			{
				if (Horde->CountBorn() == 1)
				{
					const FVector Side(-Entry.Way.Y, Entry.Way.X, 0.0);

					StandAt(World, FVector2D(Entry.At + Entry.Way * 210.0 + Side * 110.0), FVector2D(-Entry.Way * 210.0 - Side * 110.0));
				}
			});

			Horde->Call(Stand);
		}, &World);
		Player(TEXT("Window_2Falls"), 0.45f, [](UExcursionPistolComponent&) {}, &World);
		Player(TEXT("Window_3Up"), 1.6f, [](UExcursionPistolComponent&) {}, &World);
	}

	if (bAll || Part == TEXT("Top"))
	{
		const FVector Middle(Plan.Bounds.GetCenter().X, Plan.Bounds.GetCenter().Y, 0.0);
		const double Size = Plan.Bounds.GetSize().GetMax();

		View(TEXT("Street"), FVector(Middle.X - Size * 0.35, Plan.Bounds.Min.Y - 900.0, 420.0), FVector(Middle.X, Plan.Bounds.Min.Y, 120.0), 80.0f);

		View(TEXT("Top"), Middle + FVector(0.0, -Size * 0.15, Size * 1.05), Middle, 60.0f)->Before = LidOff;
	}

	return Frames;
}
