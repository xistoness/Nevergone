// Copyright Xyzto Works

#include "Night/NightScenes.h"

#include "ActorComponents/ExplorationModeComponent.h"

#include "Characters/CharacterBase.h"
#include "Building/BuildingScenes.h"
#include "Cycle/CycleScenes.h"
#include "Debug/AnimationTestGameMode.h"
#include "Night/NightAlly.h"
#include "Night/NightBarrier.h"
#include "Night/NightConfig.h"
#include "Night/NightDefences.h"
#include "Night/NightGameMode.h"
#include "Night/NightPlayerController.h"
#include "Night/NightShelter.h"
#include "Night/NightSurvivorComponent.h"
#include "Night/NightZombie.h"
#include "Weapons/WeaponDefinition.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"

namespace
{
	// The night as a stage: short names for what every scene does.
	struct FStage
	{
		explicit FStage(UWorld& InWorld) : World(&InWorld) {}

		ANightGameMode& Mode() const { return *ANightGameMode::Get(World); }

		ANightPlayerController& Player() const { return *CastChecked<ANightPlayerController>(World->GetFirstPlayerController()); }

		UNightSurvivorComponent& Me() const { return *Player().GetControlled(); }

		ANightPost& Post(int32 Index) const { return *Mode().GetPosts()[Index]; }

		// A point in front of a post: metres out, metres to its right.
		FVector Before(int32 PostIndex, float Out, float Right, float Up = 0.0f) const
		{
			const ANightPost& Where = Post(PostIndex);

			return Where.GetActorLocation() + Where.GetActorForwardVector() * Out * 100.0f + Where.GetActorRightVector() * Right * 100.0f + FVector(0.0f, 0.0f, Up * 100.0f);
		}

		void Look(const FVector& At) const
		{
			FVector Eye;
			FRotator Ignored;

			Player().GetPlayerViewPoint(Eye, Ignored);

			Player().SetControlRotation((At - Eye).Rotation());
		}

		void Horde(int32 PostIndex, int32 Count, float Near, float Far) const
		{
			for (int32 Index = 0; Index < Count; ++Index)
			{
				const float Share = Count > 1 ? float(Index) / (Count - 1) : 0.5f;

				Mode().SpawnZombie(ENightZombieType::Common, Before(PostIndex, FMath::Lerp(Near, Far, Share), 6.0f * FMath::Sin(Index * 2.4f)));
			}
		}

		void Empty() const
		{
			for (ANightZombie* Zombie : TArray<ANightZombie*>(Mode().GetZombies()))
			{
				if (Zombie->IsAlive())
				{
					Zombie->TakeRawDamage(100000.0f, TEXT("Scene"));
				}
			}
		}

		UWorld* World;
	};

	FNightFrame Seen(const TCHAR* Name, float Wait, TFunction<void()> Before)
	{
		FNightFrame Frame;

		Frame.Name = Name;
		Frame.Wait = Wait;
		Frame.Before = MoveTemp(Before);

		return Frame;
	}

	FNightFrame From(const TCHAR* Name, float Wait, const FVector& Eye, const FVector& Look, TFunction<void()> Before, float Fov = 80.0f)
	{
		FNightFrame Frame = Seen(Name, Wait, MoveTemp(Before));

		Frame.Eye = Eye;
		Frame.Look = Look;
		Frame.Fov = Fov;

		return Frame;
	}

	// How a survivor holds things, from close by, in the light of the interior.
	void BuildPose(const FStage& Stage, TArray<FNightFrame>& Out)
	{
		const FVector Feet(-200.0f, 0.0f, 2.0f);

		const FVector Chest = Feet + FVector(0.0f, 0.0f, 118.0f);

		auto Stand = [Stage, Feet](FName Weapon, bool bAim)
		{
			Stage.Mode().SetWavesEnabled(false);

			ACharacterBase* Body = Stage.Me().GetBody();

			Body->SetActorLocationAndRotation(Feet + FVector(0.0f, 0.0f, 90.0f), FRotator(0.0f, 180.0f, 0.0f));

			Stage.Player().SetControlRotation(FRotator(0.0f, 180.0f, 0.0f));

			// Whoever has another one gets it for the picture.
			if (Weapon != Stage.Mode().GetConfig()->Sidearm->Id)
			{
				Stage.Me().SetSecondWeapon(Weapon);

				TMap<FName, int32> Depot = Stage.Mode().GetAmmo();

				for (const UWeaponDefinition* Each : Stage.Mode().GetConfig()->Weapons)
				{
					Depot.Add(Each->Ammo, 60);
				}

				Stage.Mode().SetDepot(Depot, Stage.Mode().GetMaterial(), 0);
			}

			Stage.Me().SelectWeapon(Stage.Mode().GetConfig()->FindWeapon(Weapon));

			Stage.Player().Input_Aim(bAim);
		};

		const FVector Front = Chest + FVector(-190.0f, -110.0f, 20.0f);
		const FVector Back = Chest + FVector(150.0f, 120.0f, 50.0f);

		Out.Add(From(TEXT("PistolHold"), 1.5f, Front, Chest, [=]() { Stand(TEXT("Pistol"), false); }));
		Out.Add(From(TEXT("PistolAim"), 1.0f, Front, Chest, [=]() { Stand(TEXT("Pistol"), true); }));
		Out.Add(From(TEXT("PistolAimBack"), 1.0f, Back, Chest, [=]() { Stand(TEXT("Pistol"), true); }));

		// One shot and one reload, slowed down to be caught half way.
		const FVector PistolSide = Chest + FVector(-75.0f, -95.0f, 40.0f);
		const FVector PistolAt = Chest + FVector(-45.0f, 0.0f, 22.0f);

		Out.Add(From(TEXT("PistolShot"), 0.05f, PistolSide, PistolAt, [Stage]()
		{
			Stage.World->GetWorldSettings()->SetTimeDilation(0.05f);
			Stage.Player().Input_Trigger(true);
		}, 50.0f));

		Out.Add(From(TEXT("PistolReload"), 0.46f, PistolSide, PistolAt, [Stage]()
		{
			Stage.World->GetWorldSettings()->SetTimeDilation(0.2f);
			Stage.Player().Input_Trigger(false);
			Stage.Player().Input_Reload();
		}, 50.0f));

		Out.Add(From(TEXT("TheOther"), 1.5f, FVector(420.0f, 320.0f, 170.0f), FVector(560.0f, 450.0f, 115.0f), [Stage]() { Stage.World->GetWorldSettings()->SetTimeDilation(1.0f); }, 90.0f));
		Out.Add(From(TEXT("ShotgunHold"), 1.5f, Front, Chest, [=]() { Stand(TEXT("Shotgun"), false); }));
		Out.Add(From(TEXT("ShotgunAim"), 1.0f, Front, Chest, [=]() { Stand(TEXT("Shotgun"), true); }));
		Out.Add(From(TEXT("ShotgunAimBack"), 1.0f, Back, Chest, [=]() { Stand(TEXT("Shotgun"), true); }));

		// The right side, where the shell comes out.
		const FVector Side = Chest + FVector(-60.0f, -170.0f, 45.0f);

		Out.Add(From(TEXT("ShotgunShot"), 0.48f, Side, Chest + FVector(-30.0f, 0.0f, 20.0f), [Stage]() { Stage.Player().Input_Trigger(true); }));
		Out.Add(From(TEXT("ShotgunShotLater"), 0.1f, Side, Chest + FVector(-30.0f, 0.0f, 20.0f), [Stage]() { Stage.Player().Input_Trigger(false); }));

		// The long ones held with both hands: the left one and its elbow, from its
		// own side and from above.
		const FVector LeftSide = Chest + FVector(-95.0f, 135.0f, 35.0f);
		const FVector Above = Chest + FVector(-60.0f, 30.0f, 170.0f);
		const FVector Hands = Chest + FVector(-35.0f, 0.0f, 12.0f);

		for (const TCHAR* Gun : { TEXT("Shotgun"), TEXT("Rifle"), TEXT("SMG") })
		{
			const FName Weapon(Gun);

			const auto Name = [Gun](const TCHAR* What) { return FString::Printf(TEXT("Long_%s_%s"), Gun, What); };

			Out.Add(From(*Name(TEXT("1Hold")), 5.0f, LeftSide, Hands, [=]() { Stage.World->GetWorldSettings()->SetTimeDilation(1.0f); Stand(Weapon, false); }, 60.0f));
			Out.Add(From(*Name(TEXT("2HoldRight")), 0.3f, Side, Hands, []() {}, 60.0f));
			Out.Add(From(*Name(TEXT("3Aim")), 1.0f, LeftSide, Hands, [=]() { Stand(Weapon, true); }, 60.0f));
			Out.Add(From(*Name(TEXT("4AimRight")), 0.3f, Side, Hands, []() {}, 60.0f));
			Out.Add(From(*Name(TEXT("5AimAbove")), 0.3f, Above, Hands, []() {}, 60.0f));

			// Half way of what moves after the shot, and of the reload.
			Out.Add(From(*Name(TEXT("6Shot")), 0.5f / FMath::Max(0.1f, Stage.Mode().GetConfig()->FindWeapon(Weapon)->Spec.ShotsPerSecond), LeftSide, Hands, [Stage]()
			{
				Stage.World->GetWorldSettings()->SetTimeDilation(0.2f);
				Stage.Player().Input_Trigger(true);
			}, 60.0f));

			Out.Add(From(*Name(TEXT("7Reload")), 1.2f, LeftSide, Hands, [Stage]()
			{
				Stage.World->GetWorldSettings()->SetTimeDilation(1.0f);
				Stage.Player().Input_Trigger(false);
				Stage.Player().Input_Reload();
			}, 60.0f));
		}
	}

	// The charge ready, its panel, and what is left after it.
	void BuildCharge(const FStage& Stage, TArray<FNightFrame>& Out)
	{
		ANightExplosive* Charge = nullptr;

		for (ANightExplosive* Each : Stage.Mode().GetExplosives())
		{
			Charge = !Charge || Each->GetActorLocation().Y > Charge->GetActorLocation().Y ? Each : Charge;
		}

		const FVector At = Charge->GetActorLocation() + FVector(0.0f, 0.0f, 45.0f);
		const FVector Eye = At + FVector(150.0f, -330.0f, 150.0f);
		const FVector Panel = Charge->GetDetonatorPoint() + FVector(0.0f, 0.0f, 75.0f);
		const FVector PanelEye = Panel + FVector(110.0f, -150.0f, 45.0f);

		Out.Add(From(TEXT("Charge_1_Ready"), 0.8f, Eye, At, []() {}));
		Out.Add(From(TEXT("Charge_1_Panel"), 0.5f, PanelEye, Panel, []() {}, 60.0f));
		Out.Add(From(TEXT("Charge_2_PanelThrown"), 0.35f, PanelEye, Panel, [Charge]() { Charge->Trigger(); }, 60.0f));
		Out.Add(From(TEXT("Charge_2_After"), 4.0f, Eye + FVector(40.0f, -60.0f, 90.0f), At, []() {}));
	}

	// The bench with a full stock, half of it and none.
	void BuildDepot(const FStage& Stage, TArray<FNightFrame>& Out)
	{
		const FVector At(0.0f, 0.0f, 85.0f);
		const FVector Near(-260.0f, 90.0f, 180.0f);
		const FVector Across(-640.0f, 40.0f, 170.0f);

		Out.Add(From(TEXT("Depot_1_Full"), 0.8f, Near, At, [Stage]() { Stage.Mode().SetDepot({ { TEXT("Shells"), 60 } }, 15, 4); }, 60.0f));
		Out.Add(From(TEXT("Depot_1_FullAcross"), 0.3f, Across, At, []() {}, 60.0f));
		Out.Add(From(TEXT("Depot_2_Half"), 0.5f, Near, At, [Stage]() { Stage.Mode().SetDepot({ { TEXT("Shells"), 27 } }, 7, 2); }, 60.0f));
		Out.Add(From(TEXT("Depot_2_HalfAcross"), 0.3f, Across, At, []() {}, 60.0f));
		Out.Add(From(TEXT("Depot_3_Empty"), 0.5f, Near, At, [Stage]() { Stage.Mode().SetDepot({ { TEXT("Shells"), 0 } }, 0, 0); }, 60.0f));
	}

	// Each door shut, half way and open, from both sides.
	void BuildDoors(const FStage& Stage, TArray<FNightFrame>& Out)
	{
		int32 Number = 0;

		for (TActorIterator<ANightDoor> It(Stage.World); It; ++It, ++Number)
		{
			ANightDoor* Door = *It;

			const FVector At = Door->GetActorLocation() + FVector(0.0f, 0.0f, 10.0f);
			const FVector Outward = Door->GetActorForwardVector();
			const FVector Along = Door->GetActorRightVector();

			const float Opens[] = { 0.0f, 0.5f, 1.0f };

			for (int32 Step = 0; Step < 3; ++Step)
			{
				const float Open = Opens[Step];

				for (const bool bInside : { true, false })
				{
					const FVector Eye = At + Outward * (bInside ? -380.0f : 380.0f) + Along * 90.0f + FVector(0.0f, 0.0f, 50.0f);

					const FString Name = FString::Printf(TEXT("Door%d_%d_%s"), Number, Step, bInside ? TEXT("Inside") : TEXT("Outside"));

					Out.Add(From(*Name, 0.4f, Eye, At + Along * 60.0f, [Door, Open]() { Door->Hold(Open); }, 85.0f));
				}
			}

			// Given back with the next picture, whichever it is.
			FNightFrame& Last = Out.Last();

			Out.Add(From(*FString::Printf(TEXT("Door%d_3_Released"), Number), 0.4f, Last.Eye.GetValue(), Last.Look, [Door]() { Door->Hold(-1.0f); }, 85.0f));
		}
	}

	// What is built around the shelter, new and worn, each from close by.
	void BuildProps(const FStage& Stage, TArray<FNightFrame>& Out)
	{
		const FVector Boards = Stage.Before(0, 1.2f, 0.0f, 0.75f);
		const FVector BoardsEye = Stage.Before(0, 5.2f, 1.6f, 1.7f);

		auto Wear = [Stage](float Share)
		{
			ANightBarrier* Barrier = Stage.Post(0).Barrier;

			while (Barrier->GetHealthShare() > Share)
			{
				Barrier->TakeHit(5.0f, nullptr);
			}
		};

		Out.Add(From(TEXT("Boards_1_Whole"), 1.5f, BoardsEye, Boards, [Stage]()
		{
			Stage.Mode().SetWavesEnabled(false);
			Stage.Mode().SetAlliesActive(false);
		}));

		Out.Add(Seen(TEXT("Boards_1_WholeInside"), 0.8f, [Stage]() { Stage.Look(Stage.Before(0, 6.0f, 0.0f, 0.5f)); }));
		Out.Add(From(TEXT("Boards_2_Half"), 1.0f, BoardsEye, Boards, [=]() { Wear(0.5f); }));
		Out.Add(From(TEXT("Boards_2_HalfFar"), 0.3f, Stage.Before(0, 11.5f, 2.0f, 1.7f), Boards, []() {}, 60.0f));
		Out.Add(From(TEXT("Boards_3_Fallen"), 1.0f, BoardsEye, Boards, [Stage]() { Stage.Post(0).Barrier->TakeHit(10000.0f, nullptr); }));

		// From the south, over the middle stretch and the one next to it.
		Out.Add(From(TEXT("Fence"), 0.5f, FVector(-2650.0f, 420.0f, 190.0f), FVector(-2000.0f, 0.0f, 70.0f), []() {}));

		auto Trap = [Stage](bool bSouth) -> ANightTrap&
		{
			ANightTrap* Found = nullptr;

			for (ANightTrap* Each : Stage.Mode().GetTraps())
			{
				Found = !Found || (Each->GetActorLocation().X < Found->GetActorLocation().X) == bSouth ? Each : Found;
			}

			return *Found;
		};

		const FVector South = Trap(true).GetActorLocation();
		const FVector North = Trap(false).GetActorLocation();

		Out.Add(From(TEXT("Trap_1_South"), 0.8f, South + FVector(-270.0f, 130.0f, 140.0f), South, []() {}));
		Out.Add(From(TEXT("Trap_1_North"), 0.5f, North + FVector(270.0f, 130.0f, 140.0f), North, []() {}));

		Out.Add(From(TEXT("Trap_2_HalfWorn"), 0.5f, South + FVector(-270.0f, 130.0f, 140.0f), South, [Trap]()
		{
			Trap(true).Wear(Trap(true).GetUsesLeft() / 2);
		}));

		BuildCharge(Stage, Out);
		BuildDepot(Stage, Out);
		BuildDoors(Stage, Out);

		const int32 GunPost = Stage.Mode().GetPosts().IndexOfByPredicate([](const ANightPost* Post) { return Post->Turret != nullptr; });

		const FVector Gun = Stage.Post(GunPost).Turret->GetActorLocation() + FVector(0.0f, 0.0f, 125.0f);
		const FVector Ahead = Stage.Post(GunPost).GetActorForwardVector();
		const FVector Right = Stage.Post(GunPost).GetActorRightVector();

		const FVector GunFront = Gun + Ahead * 210.0f + Right * 150.0f + FVector(0.0f, 0.0f, 55.0f);
		const FVector GunBack = Gun - Ahead * 190.0f + Right * 170.0f + FVector(0.0f, 0.0f, 45.0f);

		// Marcus: he gets it hot the soonest.
		auto TakeGun = [Stage, GunPost, Gun, Ahead]()
		{
			ANightTurret* Fixed = Stage.Post(GunPost).Turret;

			if (UNightSurvivorComponent* There = Fixed->GetGunner())
			{
				There->Dismount();
			}

			Stage.Mode().GetSurvivors()[2]->GetBody()->SetActorLocation(FVector(-150.0f, 250.0f, 92.0f));

			Stage.Player().Input_Survivor(0);
			Stage.Me().GetBody()->SetActorLocation(Fixed->GetGunnerPoint() + FVector(0.0f, 0.0f, 92.0f));
			Stage.Me().Interact();

			Stage.Look(Gun + Ahead * 1500.0f + FVector(0.0f, 0.0f, -100.0f));
		};

		Out.Add(From(TEXT("Gun_1_Front"), 1.6f, GunFront, Gun, TakeGun));
		Out.Add(From(TEXT("Gun_1_Back"), 0.4f, GunBack, Gun, []() {}));
		Out.Add(Seen(TEXT("Gun_1_Gunner"), 0.6f, []() {}));

		// Hot, and still firing.
		FNightFrame Hot = Seen(TEXT("Gun_2_HotGunner"), 0.1f, []() {});

		Hot.Patience = 20.0f;
		Hot.When = [Stage, Gun, Ahead]()
		{
			Stage.Player().Input_Trigger(true);
			Stage.Look(Gun + Ahead * 1500.0f + FVector(0.0f, 0.0f, -100.0f));

			return Stage.Me().GetMounted() && Stage.Me().GetMounted()->GetHeat() > 0.85f;
		};

		Out.Add(MoveTemp(Hot));
		Out.Add(From(TEXT("Gun_2_HotFront"), 0.1f, GunFront, Gun, []() {}));
		Out.Add(From(TEXT("Gun_2_HotBack"), 0.1f, GunBack, Gun, []() {}));
	}

	// What the player sees at the fixed gun: straight ahead, in the four corners
	// of what it reaches, aiming and firing.
	void BuildGun(const FStage& Stage, TArray<FNightFrame>& Out)
	{
		const int32 GunPost = Stage.Mode().GetPosts().IndexOfByPredicate([](const ANightPost* Post) { return Post->Turret != nullptr; });

		auto Turn = [Stage, GunPost](float Yaw, float Pitch)
		{
			Stage.Player().SetControlRotation(FRotator(Pitch, Stage.Post(GunPost).Turret->GetActorRotation().Yaw + Yaw, 0.0f));
		};

		Out.Add(Seen(TEXT("1_Ahead"), 1.5f, [Stage, GunPost, Turn]()
		{
			ANightTurret* Fixed = Stage.Post(GunPost).Turret;

			Stage.Mode().SetWavesEnabled(false);
			Stage.Mode().SetAlliesActive(false);

			if (UNightSurvivorComponent* There = Fixed->GetGunner())
			{
				There->Dismount();
				There->GetBody()->SetActorLocation(FVector(-150.0f, 250.0f, 92.0f));
			}

			Stage.Player().Input_Survivor(0);
			Stage.Me().GetBody()->SetActorLocation(Fixed->GetGunnerPoint() + FVector(0.0f, 0.0f, 92.0f));
			Stage.Me().Interact();

			Stage.Horde(GunPost, 6, 9.0f, 18.0f);

			Turn(0.0f, 0.0f);
		}));
		Out.Add(Seen(TEXT("2_LeftUp"), 0.8f, [Turn]() { Turn(-80.0f, 60.0f); }));
		Out.Add(Seen(TEXT("3_RightUp"), 0.8f, [Turn]() { Turn(80.0f, 60.0f); }));
		Out.Add(Seen(TEXT("4_RightDown"), 0.8f, [Turn]() { Turn(80.0f, -60.0f); }));
		Out.Add(Seen(TEXT("5_LeftDown"), 0.8f, [Turn]() { Turn(-80.0f, -60.0f); }));
		Out.Add(Seen(TEXT("6_Down"), 0.8f, [Turn]() { Turn(0.0f, -60.0f); }));
		Out.Add(Seen(TEXT("7_Aiming"), 1.0f, [Stage, Turn]()
		{
			Turn(0.0f, -4.0f);

			Stage.Player().Input_Aim(true);
		}));
		Out.Add(Seen(TEXT("8_Firing"), 0.4f, [Stage]()
		{
			Stage.Player().Input_Aim(false);
			Stage.Player().Input_Trigger(true);
		}));
	}

	// Each fixture from close by, the yard they light and the charge's lenses.
	void BuildLights(const FStage& Stage, TArray<FNightFrame>& Out)
	{
		auto Quiet = [Stage]()
		{
			Stage.Mode().SetWavesEnabled(false);
			Stage.Mode().SetAlliesActive(false);
		};

		// Where build_map.py puts them.
		Out.Add(From(TEXT("Flood_South"), 1.5f, FVector(-1000.0f, 170.0f, 470.0f), FVector(-745.0f, 0.0f, 420.0f), Quiet, 60.0f));
		Out.Add(From(TEXT("Flood_Annex"), 0.5f, FVector(1470.0f, -470.0f, 360.0f), FVector(1235.0f, -650.0f, 320.0f), []() {}, 60.0f));
		Out.Add(From(TEXT("PostLamp_Gate"), 0.5f, FVector(-460.0f, 130.0f, 170.0f), FVector(-700.0f, 0.0f, 235.0f), []() {}, 70.0f));
		Out.Add(From(TEXT("PostLamp_Annex"), 0.5f, FVector(960.0f, -520.0f, 170.0f), FVector(1190.0f, -650.0f, 245.0f), []() {}, 70.0f));
		Out.Add(From(TEXT("Pendant"), 0.5f, FVector(-170.0f, 300.0f, 250.0f), FVector(0.0f, 480.0f, 325.0f), []() {}, 70.0f));
		Out.Add(From(TEXT("Inside"), 0.5f, FVector(-620.0f, -900.0f, 230.0f), FVector(300.0f, 500.0f, 90.0f), []() {}, 90.0f));
		Out.Add(From(TEXT("Yard_South"), 0.5f, FVector(-2900.0f, -1300.0f, 650.0f), FVector(-900.0f, 0.0f, 100.0f), []() {}));
		Out.Add(From(TEXT("Yard_Above"), 0.5f, FVector(-3600.0f, -3200.0f, 3600.0f), FVector(0.0f, 0.0f, 0.0f), []() {}));

		for (ANightExplosive* Charge : Stage.Mode().GetExplosives())
		{
			const FVector Detonator = Charge->GetDetonatorPoint();
			const FVector Lens = Detonator + FVector(0.0f, 0.0f, 109.0f);
			const FVector Toward = (Detonator - Charge->GetActorLocation()).GetSafeNormal2D();

			Out.Add(From(TEXT("Charge_PanelLamp"), 0.5f, Lens + FVector(70.0f, -70.0f, 25.0f), Lens, []() {}, 45.0f));
			Out.Add(From(TEXT("Charge_PackLamp"), 0.5f, Charge->GetActorLocation() + Toward * 240.0f + FVector(0.0f, 0.0f, 120.0f), Charge->GetActorLocation() + FVector(0.0f, 0.0f, 55.0f), []() {}, 50.0f));

			break;
		}
	}

	// Shooting from a post, the horde at the boards, the boards down.
	void BuildSiege(const FStage& Stage, TArray<FNightFrame>& Out)
	{
		Out.Add(Seen(TEXT("Aim"), 2.2f, [Stage]()
		{
			Stage.Mode().SetWavesEnabled(false);
			Stage.Mode().SetAlliesActive(false);

			Stage.Horde(0, 7, 8.0f, 14.0f);
			Stage.Player().Input_Aim(true);
			Stage.Look(Stage.Before(0, 9.0f, 0.0f, 1.2f));
		}));

		Out.Add(Seen(TEXT("Shot"), 0.05f, [Stage]() { Stage.Player().Input_Trigger(true); }));

		Out.Add(Seen(TEXT("AtTheBoards"), 6.0f, [Stage]()
		{
			Stage.Player().Input_Trigger(false);
			Stage.Player().Input_Aim(false);
		}));

		const FVector Outside = Stage.Before(0, 6.5f, 4.5f, 2.6f);

		Out.Add(From(TEXT("AtTheBoardsOutside"), 0.6f, Outside, Stage.Before(0, 1.0f, 0.0f, 1.0f), []() {}));

		Out.Add(Seen(TEXT("Worn"), 1.0f, [Stage]()
		{
			ANightBarrier* Boards = Stage.Post(0).Barrier;

			while (Boards->GetHealthShare() > 0.22f)
			{
				Boards->TakeHit(10.0f, nullptr);
			}
		}));

		Out.Add(Seen(TEXT("Fallen"), 1.0f, [Stage]() { Stage.Post(0).Barrier->TakeHit(10000.0f, nullptr); }));
	}

	// Somebody held, from their side and from the one who can help.
	void BuildGrab(const FStage& Stage, TArray<FNightFrame>& Out)
	{
		Out.Add(From(TEXT("Held"), 0.9f, FVector(-250.0f, 260.0f, 190.0f), FVector(-500.0f, 0.0f, 110.0f), [Stage]()
		{
			Stage.Mode().SetWavesEnabled(false);
			Stage.Mode().SetAlliesActive(false);
			Stage.Mode().SetDepot({ { TEXT("Shells"), 40 } }, 12, 0);

			UNightSurvivorComponent* Held = Stage.Mode().GetSurvivors()[0];

			// The rescuer inside, with a clear line.
			Stage.Mode().GetSurvivors()[1]->GetBody()->SetActorLocation(FVector(-150.0f, -250.0f, 92.0f));

			ANightZombie* Zombie = Stage.Mode().SpawnZombie(ENightZombieType::Common, Held->GetFeet() + FVector(60.0f, -60.0f, 0.0f));

			Zombie->Grab(*Held);
		}));

		Out.Add(Seen(TEXT("Rescuer"), 0.4f, []() {}));
	}

	// The three kinds next to one another, in the light of the yard.
	void BuildTypes(const FStage& Stage, TArray<FNightFrame>& Out)
	{
		const FVector Middle = Stage.Before(0, 9.0f, 0.0f);

		auto Line = [Stage, Middle]()
		{
			Stage.Mode().SetWavesEnabled(false);
			Stage.Mode().SetAlliesActive(false);

			const ENightZombieType Types[] = { ENightZombieType::Common, ENightZombieType::Brute, ENightZombieType::Leaper };

			for (int32 Index = 0; Index < 3; ++Index)
			{
				Stage.Mode().SpawnZombie(Types[Index], Middle + FVector(0.0f, (Index - 1) * 210.0f, 0.0f));
			}
		};

		Out.Add(From(TEXT("SideBySide"), 0.45f, Middle + FVector(620.0f, 40.0f, 150.0f), Middle + FVector(0.0f, 0.0f, 90.0f), Line, 60.0f));

		Out.Add(Seen(TEXT("FromThePost"), 0.7f, [Stage]() { Stage.Empty(); Stage.Horde(0, 1, 12.0f, 12.0f);
			Stage.Mode().SpawnZombie(ENightZombieType::Brute, Stage.Before(0, 12.0f, 2.5f)); Stage.Mode().SpawnZombie(ENightZombieType::Leaper, Stage.Before(0, 12.0f, -2.5f));
			Stage.Look(Stage.Before(0, 9.0f, 0.0f, 1.0f)); }));

		// Out of breath and with a safeguard on: all the HUD says of a person.
		Out.Add(Seen(TEXT("Breath"), 0.4f, [Stage]() { Stage.Me().SetSafeguard(true);
			Stage.Me().GetBody()->FindComponentByClass<UExplorationModeComponent>()->SpendStamina(60.0f); }));
	}

	// The gun, an order being given, a charge going off, a repair.
	void BuildDefences(const FStage& Stage, TArray<FNightFrame>& Out)
	{
		Out.Add(Seen(TEXT("Gun"), 1.6f, [Stage]()
		{
			Stage.Mode().SetWavesEnabled(false);
			Stage.Mode().SetAlliesActive(false);

			const int32 Index = Stage.Mode().GetPosts().IndexOfByPredicate([](const ANightPost* Post) { return Post->Turret != nullptr; });

			for (int32 Person = 0; Person < 3; ++Person)
			{
				if (Stage.Mode().GetSurvivors()[Person]->Post == Stage.Mode().GetPosts()[Index])
				{
					Stage.Player().Input_Survivor(Person);
				}
			}

			Stage.Horde(Index, 8, 9.0f, 15.0f);

			if (!Stage.Me().GetMounted())
			{
				Stage.Me().Interact();
			}
		}));

		Out.Add(Seen(TEXT("GunFire"), 0.5f, [Stage]() { Stage.Player().Input_Trigger(true); }));

		Out.Add(Seen(TEXT("Order"), 1.2f, [Stage]()
		{
			Stage.Empty();
			Stage.Player().Input_Trigger(false);
			Stage.Player().Input_Survivor(0);
			Stage.Player().Input_Order(true);
			Stage.Horde(0, 1, 11.0f, 11.0f);
		}));

		Out.Add(Seen(TEXT("OrderPoint"), 0.25f, [Stage]()
		{
			for (const ANightZombie* Zombie : Stage.Mode().GetZombies())
			{
				if (Zombie->IsAlive())
				{
					Stage.Look(Zombie->GetChestLocation() + Zombie->GetVelocity() * 0.25f);
				}
			}
		}));

		// Given: a mark on it until it falls. Then the sign that it is done.
		Out.Add(Seen(TEXT("OrderMark"), 0.3f, [Stage]() { Stage.Player().Input_Order(false); }));

		Out.Add(Seen(TEXT("OrderDone"), 0.4f, [Stage]() { Stage.Mode().SetAlliesActive(true); Stage.Empty(); }));

		Out.Add(Seen(TEXT("Repair"), 1.0f, [Stage]()
		{
			Stage.Mode().SetAlliesActive(false);
			Stage.Empty();
			Stage.Post(0).Barrier->TakeHit(120.0f, nullptr);
			Stage.Look(Stage.Before(0, 4.0f, 0.0f, 0.8f));
			Stage.Player().Input_Interact(true);
		}));

		Out.Add(From(TEXT("Explosion"), 0.75f, FVector(-1000.0f, 1150.0f, 260.0f), FVector(-1000.0f, 2480.0f, 100.0f), [Stage]()
		{
			ANightExplosive* Near = nullptr;

			for (ANightExplosive* Each : Stage.Mode().GetExplosives())
			{
				Near = !Near || Each->GetActorLocation().Y > Near->GetActorLocation().Y ? Each : Near;
			}

			for (int32 Index = 0; Index < 6; ++Index)
			{
				Stage.Mode().SpawnZombie(ENightZombieType::Common, Near->GetActorLocation() + FVector(-250.0f + Index * 100.0f, 230.0f, 0.0f));
			}

			Near->Trigger();
		}));
	}

	// A whole night played by the bot: -NightScenario=Bot.
	void BuildNight(const FStage& Stage, TArray<FNightFrame>& Out)
	{
		auto Wait = [&](const TCHAR* Name, float Settle, TFunction<bool()> When)
		{
			FNightFrame Frame = Seen(Name, Settle, nullptr);

			Frame.When = MoveTemp(When);

			Out.Add(MoveTemp(Frame));
		};

		auto Over = [&](const TCHAR* Name, TFunction<bool()> When)
		{
			Wait(Name, 0.5f, MoveTemp(When));

			Out.Last().Eye = FVector(-2900.0f, -2700.0f, 1900.0f);
			Out.Last().Look = FVector(0.0f, 0.0f, 0.0f);
		};

		auto Killed = [Stage](float Share)
		{
			return [Stage, Share]() { return Stage.Mode().IsOver() || Stage.Mode().GetReport().Kills() >= Share * Stage.Mode().GetReport().ZombiesTotal; };
		};

		Wait(TEXT("1_Start"), 1.0f, []() { return true; });
		Wait(TEXT("2_FirstWave"), 1.0f, [Stage]() { return Stage.Mode().GetReport().Kills() >= 2; });
		Wait(TEXT("3_Peak"), 0.2f, [Stage]() { return Stage.Mode().IsOver() || Stage.Mode().GetAlive() >= 18; });
		Over(TEXT("4_PeakAbove"), []() { return true; });
		Wait(TEXT("5_FallenBarrier"), 1.0f, [Stage]() { return Stage.Mode().IsOver() || Stage.Mode().GetReport().PostBarriersLost > 0; });
		Over(TEXT("6_Half"), Killed(0.6f));
		Wait(TEXT("7_Dawn"), 1.0f, Killed(0.9f));
		Over(TEXT("8_DawnAbove"), []() { return true; });
		Wait(TEXT("9_Result"), 2.0f, [Stage]() { return Stage.Mode().IsOver(); });
	}
}

TArray<FNightFrame> NightScenes::Build(UWorld& World, const FString& Scene)
{
	TArray<FNightFrame> Frames;

	if (AAnimationTestGameMode* Test = World.GetAuthGameMode<AAnimationTestGameMode>())
	{
		Test->BuildFrames(Frames);

		return Frames;
	}

	const FStage Stage(World);

	if (Scene == TEXT("Scene_Pose"))
	{
		BuildPose(Stage, Frames);
	}
	else if (Scene == TEXT("Scene_Props"))
	{
		BuildProps(Stage, Frames);
	}
	else if (Scene == TEXT("Scene_Lights"))
	{
		BuildLights(Stage, Frames);
	}
	else if (Scene == TEXT("Scene_Siege"))
	{
		BuildSiege(Stage, Frames);
	}
	else if (Scene == TEXT("Scene_Grab"))
	{
		BuildGrab(Stage, Frames);
	}
	else if (Scene == TEXT("Scene_Types"))
	{
		BuildTypes(Stage, Frames);
	}
	else if (Scene == TEXT("Scene_Defences"))
	{
		BuildDefences(Stage, Frames);
	}
	else if (Scene == TEXT("Scene_Gun"))
	{
		BuildGun(Stage, Frames);
	}
	else if (Scene == TEXT("Scene_Night"))
	{
		BuildNight(Stage, Frames);
	}
	else if (FString Day = Scene; Day.RemoveFromStart(TEXT("Scene_Cycle")))
	{
		Frames = CycleScenes::Build(World, Day);
	}
	else if (FString Part = Scene; Part.RemoveFromStart(TEXT("Scene_Building")))
	{
		Frames = BuildingScenes::Build(World, Part);
	}

	for (FNightFrame& Frame : Frames)
	{
		Frame.Name = Scene + TEXT("_") + Frame.Name;
	}

	return Frames;
}
