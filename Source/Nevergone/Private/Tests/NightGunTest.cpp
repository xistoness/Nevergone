// Copyright Xyzto Works

#include "Tests/NightTestStage.h"

#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Night/NightRules.h"
#include "Weapons/WeaponDefinition.h"
#include "Weapons/WeaponRules.h"

#if WITH_DEV_AUTOMATION_TESTS

constexpr EAutomationTestFlags NightGunFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

namespace
{
	// What the order asks of the gun, with some frames to spare.
	constexpr float LongestSilence = 1.05f;

	ANightTurret& GetGun(const FNightStage& Stage)
	{
		return *Stage.Mode().GetTurrets()[0];
	}

	// Whoever's post has the gun.
	UNightSurvivorComponent& GetGunner(const FNightStage& Stage)
	{
		return Stage.Person(Stage.Person(1).Post->Turret ? 1 : 2);
	}

	// The player at the gun, in the body of the one at this index.
	void Mount(FNightStage& Stage, int32 Index)
	{
		UNightSurvivorComponent& Person = Stage.Person(Index);

		Stage.Player().Input_Survivor(Index);

		if (!Person.GetMounted())
		{
			Person.GetBody()->SetActorLocation(GetGun(Stage).GetGunnerPoint() + FVector(0.0f, 0.0f, 92.0f));

			Stage.Player().Input_Interact(true);
			Stage.Player().Input_Interact(false);
		}

		Stage.Test.TestTrue(TEXT("At the gun"), Person.GetMounted() == &GetGun(Stage) && Stage.Player().GetControlled() == &Person);
	}

	bool IsSkinHidden(const UNightSurvivorComponent& Person)
	{
		return Person.GetBody()->GetMesh()->bHiddenInGame;
	}

	void CheckSilence(FNightStage& Stage, int32 BeltBefore)
	{
		const float Silence = Stage.Mode().GetReport().LongestGunSilence;

		Stage.Test.TestTrue(FString::Printf(TEXT("Never silent for more than a second with a shot to take (%.2f s)"), Silence), Silence <= LongestSilence);
		Stage.Test.TestTrue(TEXT("It did fire"), GetGun(Stage).GetBelt() <= BeltBefore - 10);
	}
}

// ---------------------------------------------------------------------------
// The ally at the fixed gun
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightGunSwapTest, "Nevergone.Night.Gun.TargetsSwapPlaces", NightGunFlags)

bool FNightGunSwapTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Until(TEXT("the gunner is at the gun"), 5.0, [Stage]() { return GetGunner(*Stage).GetMounted() != nullptr; });

	Stage->Do([Stage]() { Stage->Count = GetGun(*Stage).GetBelt(); });

	// Six of them, and the nearest is another every quarter of a second.
	Stage->Until(FString(), 9.0, [Stage]()
	{
		const ANightPost& Post = *GetGunner(*Stage).Post;

		TArray<ANightZombie*> Alive;

		for (ANightZombie* Zombie : Stage->Mode().GetZombies())
		{
			if (Zombie->IsAlive())
			{
				Alive.Add(Zombie);
			}
		}

		while (Alive.Num() < 6)
		{
			Alive.Add(Stage->Mode().SpawnZombie(ENightZombieType::Common, Stage->Before(Post, 10.0f + Alive.Num(), Alive.Num() - 2.5f)));
		}

		const int32 Turn = FMath::FloorToInt(Stage->World()->GetTimeSeconds() * 4.0);

		if (Turn != FMath::RoundToInt(Stage->Number))
		{
			Stage->Number = Turn;

			for (int32 Index = 0; Index < Alive.Num(); ++Index)
			{
				const int32 Place = (Index + Turn) % Alive.Num();

				const FVector Feet = Stage->Before(Post, 10.0f + Place, Place - 2.5f);

				Alive[Index]->SetActorLocation(FVector(Feet.X, Feet.Y, Alive[Index]->GetActorLocation().Z));
			}
		}

		return false;
	});

	Stage->Do([Stage]() { CheckSilence(*Stage, Stage->Count); });

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightGunLeaperTest, "Nevergone.Night.Gun.FarLeaperDoesNotSilenceIt", NightGunFlags)

bool FNightGunLeaperTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Until(TEXT("the gunner is at the gun"), 5.0, [Stage]() { return GetGunner(*Stage).GetMounted() != nullptr; });

	Stage->Do([Stage]() { Stage->Count = GetGun(*Stage).GetBelt(); });

	// The Leaper stays too far for the belt; the others are within it.
	Stage->Until(FString(), 7.0, [Stage]()
	{
		const ANightPost& Post = *GetGunner(*Stage).Post;

		if (!Stage->Zombie.IsValid() || !Stage->Zombie->IsAlive())
		{
			Stage->Zombie = Stage->Mode().SpawnZombie(ENightZombieType::Leaper, Stage->Before(Post, 22.0f));
		}

		const FVector Feet = Stage->Before(Post, 22.0f);

		Stage->Zombie->SetActorLocation(FVector(Feet.X, Feet.Y, Stage->Zombie->GetActorLocation().Z));

		int32 Near = 0;

		for (const ANightZombie* Zombie : Stage->Mode().GetZombies())
		{
			Near += Zombie->IsAlive() && Zombie != Stage->Zombie.Get() ? 1 : 0;
		}

		for (; Near < 3; ++Near)
		{
			Stage->Mode().SpawnZombie(ENightZombieType::Common, Stage->Before(Post, 11.0f + Near, 1.5f * Near - 1.5f));
		}

		return false;
	});

	Stage->Do([Stage]() { CheckSilence(*Stage, Stage->Count); });

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightGunBruteTest, "Nevergone.Night.Gun.FarBruteIsShotAt", NightGunFlags)

bool FNightGunBruteTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Until(TEXT("the gunner is at the gun"), 5.0, [Stage]() { return GetGunner(*Stage).GetMounted() != nullptr; });

	Stage->Do([Stage]()
	{
		Stage->Count = GetGun(*Stage).GetBelt();

		Stage->Zombie = Stage->Mode().SpawnZombie(ENightZombieType::Brute, Stage->Before(*GetGunner(*Stage).Post, 22.0f));

		Stage->Test.TestTrue(TEXT("Farther than an ally shoots with anything else"),
			FVector::Dist2D(Stage->Zombie->GetFeet(), GetGunner(*Stage).GetFeet()) > Stage->Mode().GetConfig()->AllyRange);
	});

	// Kept out there, as one is by a fence.
	Stage->Until(FString(), 4.0, [Stage]()
	{
		const FVector Feet = Stage->Before(*GetGunner(*Stage).Post, 22.0f);

		if (Stage->Zombie.IsValid() && Stage->Zombie->IsAlive())
		{
			Stage->Zombie->SetActorLocation(FVector(Feet.X, Feet.Y, Stage->Zombie->GetActorLocation().Z));
		}

		return false;
	});

	Stage->Do([Stage]() { CheckSilence(*Stage, Stage->Count); });

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightGunFenceTest, "Nevergone.Night.Gun.ThoseAtTheFenceAreShotAt", NightGunFlags)

bool FNightGunFenceTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Until(TEXT("the gunner is at the gun"), 5.0, [Stage]() { return GetGunner(*Stage).GetMounted() != nullptr; });

	// Where one stands to tear at the farthest end of what the gun looks over.
	TSharedRef<FVector> Far = MakeShared<FVector>(FVector::ZeroVector);

	Stage->Do([this, Stage, Far]()
	{
		const FVector Gunner = GetGunner(*Stage).GetFeet();

		int32 Watched = 0;

		for (const ANightBarrier* Fence : Stage->Mode().GetPerimeter())
		{
			if (!GetGun(*Stage).Covers(Fence->GetActorLocation()))
			{
				continue;
			}

			++Watched;

			for (const float End : { -170.0f, 170.0f })
			{
				const FVector There = Fence->GetActorLocation() + Fence->GetActorForwardVector() * 60.0f + Fence->GetActorRightVector() * End;

				*Far = FVector::Dist2D(There, Gunner) > FVector::Dist2D(*Far, Gunner) || Far->IsZero() ? There : *Far;
			}
		}

		TestEqual(TEXT("Two stretches of fence before the gun"), Watched, 2);

		Stage->Count = GetGun(*Stage).GetBelt();
	});

	Stage->Until(FString(), 7.0, [Stage, Far]()
	{
		if (!Stage->Zombie.IsValid() || !Stage->Zombie->IsAlive())
		{
			Stage->Zombie = Stage->Mode().SpawnZombie(ENightZombieType::Common, *Far);
		}

		Stage->Zombie->SetActorLocation(FVector(Far->X, Far->Y, Stage->Zombie->GetActorLocation().Z));

		return false;
	});

	Stage->Do([Stage]() { CheckSilence(*Stage, Stage->Count); });

	return true;
}

// ---------------------------------------------------------------------------
// The player at the fixed gun
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightGunViewTest, "Nevergone.Night.Gun.TheLookStopsWhereTheGunDoes", NightGunFlags)

bool FNightGunViewTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Do([Stage]()
	{
		Stage->Mode().SetAlliesActive(false);

		Mount(*Stage, 2);
	});

	for (const FVector2D& Push : { FVector2D(1.0, 1.0), FVector2D(-1.0, 1.0), FVector2D(-1.0, -1.0), FVector2D(1.0, -1.0) })
	{
		Stage->Do([Stage, Push]()
		{
			const FRotator Base = GetGun(*Stage).GetActorRotation();

			Stage->Player().SetControlRotation(FRotator(Push.Y * 70.0, Base.Yaw + Push.X * 85.0, 0.0));
		});

		Stage->Wait(0.8);

		Stage->Do([this, Stage, Push]()
		{
			const UNightConfig& Config = *Stage->Mode().GetConfig();

			const ANightTurret& Gun = GetGun(*Stage);

			const FString Where = FString::Printf(TEXT("Pushed %.0f, %.0f: "), Push.X, Push.Y);

			const FRotator Look = Stage->Player().GetControlRotation();

			const float Aside = FMath::FindDeltaAngleDegrees(Gun.GetActorRotation().Yaw, Look.Yaw);

			TestTrue(Where + FString::Printf(TEXT("stops %.1f aside"), Aside), FMath::IsNearlyEqual(Aside, Push.X * Config.TurretHalfArc, 0.5f));

			const float Pitch = FRotator::NormalizeAxis(Look.Pitch);

			TestTrue(Where + FString::Printf(TEXT("stops at pitch %.1f"), Pitch), FMath::IsNearlyEqual(Pitch, Push.Y > 0.0 ? Config.TurretHighest : Config.TurretLowest, 0.5f));

			// What the gun fires along meets the middle of the screen.
			TestTrue(Where + TEXT("the view is the gun's"), Stage->Player().GetViewTarget() == &Gun);

			FVector Origin;
			FVector Direction;

			Stage->Player().GetAimRay(Origin, Direction);

			const FVector Seen = Stage->Player().PlayerCameraManager->GetCameraRotation().Vector();

			TestTrue(Where + TEXT("the shot goes to the middle of the screen"), FVector::DotProduct(Seen, Direction) > 0.9999);
			TestTrue(Where + TEXT("from the lens"), Origin.Equals(Stage->Player().PlayerCameraManager->GetCameraLocation(), 1.0));
			TestTrue(Where + TEXT("the body is out of the way"), IsSkinHidden(Stage->Person(2)));
			TestTrue(Where + TEXT("its shadow is not"), Stage->Person(2).GetBody()->GetMesh()->bCastHiddenShadow != 0);
		});
	}

	// Aiming closes the lens and moves nothing.
	Stage->Do([Stage]()
	{
		Stage->Player().SetControlRotation(GetGun(*Stage).GetActorRotation());
	});
	Stage->Wait(0.3);
	Stage->Do([Stage]()
	{
		Stage->Zombie.Reset();
		Stage->Number = Stage->Player().PlayerCameraManager->GetFOVAngle();
		Stage->Player().Input_Aim(true);
	});
	Stage->Wait(0.8);
	Stage->Do([this, Stage]()
	{
		const UNightConfig& Config = *Stage->Mode().GetConfig();

		TestTrue(TEXT("The lens is its own"), FMath::IsNearlyEqual(Stage->Number, Config.TurretFov, 1.0f));
		TestTrue(TEXT("Aiming closes it"), FMath::IsNearlyEqual(Stage->Player().PlayerCameraManager->GetFOVAngle(), Config.TurretAimFov, 1.0f));
		TestTrue(TEXT("From the same place"), FVector::Dist(Stage->Player().PlayerCameraManager->GetCameraLocation(), GetGun(*Stage).GetLens()->GetComponentLocation()) < 1.0);

		Stage->Player().Input_Aim(false);
	});

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightGunBodyTest, "Nevergone.Night.Gun.TheBodyIsBackHoweverItIsLeft", NightGunFlags)

bool FNightGunBodyTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Do([Stage]()
	{
		Stage->Mode().SetAlliesActive(false);

		for (int32 Index = 0; Index < 3; ++Index)
		{
			Stage->Person(Index).SetSafeguard(false);
		}
	});

	struct FWay
	{
		const TCHAR* Name;

		int32 Index;

		// With the body still at the gun when it is over.
		bool bStays;

		TFunction<void(FNightStage&)> Leave;
	};

	// The ones that end a person come last.
	const TArray<FWay> Ways = {
		{ TEXT("Stepping back"), 2, false, [](FNightStage& Stage) { Stage.Player().Input_Move(0.0f, -1.0f); } },
		{ TEXT("Switching"), 2, true, [](FNightStage& Stage) { Stage.Player().Input_Survivor(0); } },
		{ TEXT("Grabbed"), 2, false, [](FNightStage& Stage)
			{
				UNightSurvivorComponent& Person = Stage.Person(2);

				Stage.Zombie = Stage.Mode().SpawnZombie(ENightZombieType::Common, Person.GetFeet() - Person.GetBody()->GetActorForwardVector() * 85.0f);
				Stage.Zombie->Grab(Person);

				Stage.Test.TestTrue(TEXT("Held"), Person.IsGrabbed());
			} },
		{ TEXT("Knocked down"), 1, false, [](FNightStage& Stage) { Stage.Person(1).TakeBlast(ENightBlast::Down); } },
		{ TEXT("Turning"), 2, false, [](FNightStage& Stage) { Stage.Person(2).UpdateTurning(0.05f); } },
		{ TEXT("Killed"), 1, false, [](FNightStage& Stage) { Stage.Person(1).TakeBlast(ENightBlast::Killed); } },
	};

	for (const FWay& Way : Ways)
	{
		const FString Name = FString(Way.Name) + TEXT(": ");

		Stage->Until(Name + TEXT("whoever goes to the gun can"), 20.0, [Stage, Way]() { return Stage->Person(Way.Index).CanAct(); });

		Stage->Do([Stage, Way]()
		{
			// The one there now makes room.
			if (UNightSurvivorComponent* There = GetGun(*Stage).GetGunner(); There && There != &Stage->Person(Way.Index))
			{
				There->Dismount();
				There->GetBody()->SetActorLocation(FVector(-250.0f, 150.0f, 92.0f));
			}

			Mount(*Stage, Way.Index);
		});

		Stage->Wait(0.6);

		Stage->Do([this, Stage, Way, Name]()
		{
			TestTrue(Name + TEXT("hidden at the gun"), IsSkinHidden(Stage->Person(Way.Index)));

			Way.Leave(*Stage);

			TestFalse(Name + TEXT("back at once"), IsSkinHidden(Stage->Person(Way.Index)));
			TestEqual(Name + TEXT("at the gun or not"), Stage->Person(Way.Index).GetMounted() != nullptr, Way.bStays);
		});

		Stage->Wait(0.6);

		Stage->Do([this, Stage, Way, Name]()
		{
			TestFalse(Name + TEXT("and stays"), IsSkinHidden(Stage->Person(Way.Index)));
			TestTrue(Name + TEXT("the view is on the one controlled"), Stage->Player().GetViewTarget() == Stage->Player().GetControlled()->GetBody());

			if (Stage->Zombie.IsValid() && Stage->Zombie->IsAlive())
			{
				Stage->Zombie->TakeRawDamage(100000.0f, TEXT("Test"));
			}
		});
	}

	return true;
}

// ---------------------------------------------------------------------------
// The reload that starts by itself
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightLoadsItselfTest, "Nevergone.Night.Rules.LoadsItself", NightGunFlags)

bool FNightLoadsItselfTest::RunTest(const FString& Parameters)
{
	const UNightConfig* Config = UNightConfig::DefaultAsset().LoadSynchronous();

	const FWeaponSpec& Pistol = Config->Sidearm->Spec;
	const FWeaponSpec& Shotgun = Config->FindWeapon(TEXT("Shotgun"))->Spec;

	TestTrue(TEXT("An empty pistol does"), WeaponRules::ShouldLoadItself(Pistol, 0, 0, 0));
	TestFalse(TEXT("Not with a round in it"), WeaponRules::ShouldLoadItself(Pistol, 1, 0, 0));
	TestTrue(TEXT("An empty shotgun does"), WeaponRules::ShouldLoadItself(Shotgun, 0, 1, 0));
	TestFalse(TEXT("Not with a shell in it"), WeaponRules::ShouldLoadItself(Shotgun, 1, 8, 0));
	TestFalse(TEXT("Nor with none in the depot"), WeaponRules::ShouldLoadItself(Shotgun, 0, 0, 0));
	TestFalse(TEXT("Nor from what is kept for the player"), WeaponRules::ShouldLoadItself(Shotgun, 0, 6, 6));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightAutoReloadTest, "Nevergone.Night.Gun.EmptyWeaponsLoadThemselves", NightGunFlags)

bool FNightAutoReloadTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	const auto Fire = [Stage]()
	{
		Stage->Player().Input_Trigger(FMath::Fmod(Stage->World()->GetTimeSeconds(), 0.4) > 0.2);

		return Stage->Person(0).GetLoaded() == 0;
	};

	Stage->Do([Stage]()
	{
		Stage->Mode().SetAlliesActive(false);
		Stage->Mode().SetDepot({}, 12, 0);
		Stage->Person(0).SetSecondWeapon(TEXT("Shotgun"));
	});

	// The pistol, then away from it half way.
	Stage->Until(TEXT("the pistol is empty"), 20.0, Fire);
	Stage->Do([Stage]() { Stage->Player().Input_Trigger(false); });
	Stage->Until(TEXT("it starts by itself"), 1.0, [Stage]() { return Stage->Person(0).IsReloading(); });
	Stage->Do([this, Stage]()
	{
		Stage->Player().Input_Swap();

		TestTrue(TEXT("The shotgun in hand"), Stage->Person(0).GetWeapon()->Id == TEXT("Shotgun"));
		TestFalse(TEXT("Swapping stops it"), Stage->Person(0).IsReloading());
	});

	// The depot has nothing for the shotgun.
	Stage->Until(TEXT("the shotgun is empty"), 20.0, Fire);
	Stage->Do([Stage]()
	{
		Stage->Player().Input_Trigger(false);
		Stage->Number = 0.0f;
	});
	Stage->Until(FString(), 2.0, [Stage]()
	{
		Stage->Number += Stage->Person(0).IsReloading() ? 1.0f : 0.0f;

		return false;
	});
	Stage->Do([this, Stage]()
	{
		TestEqual(TEXT("Nothing starts with nothing to load"), Stage->Number, 0.0f);

		Stage->Mode().SetDepot({ { TEXT("Shells"), 3 } }, 12, 0);
	});
	Stage->Until(TEXT("shells arrive and it loads"), 8.0, [Stage]() { return Stage->Person(0).GetLoaded() > 0; });

	// The pistol was left empty: drawing it is enough.
	Stage->Do([this, Stage]()
	{
		Stage->Player().Input_Swap();

		TestEqual(TEXT("The pistol is still empty"), Stage->Person(0).GetLoaded(), 0);
	});
	Stage->Until(TEXT("drawn empty, it loads"), 6.0, [Stage]() { return Stage->Person(0).GetLoaded() > 0; });

	return true;
}

#endif
