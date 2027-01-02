// Copyright Xyzto Works

#include "Tests/NightTestStage.h"

#include "Cycle/CycleMenu.h"
#include "Interface/MenuHostComponent.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "NavMesh/RecastNavMesh.h"
#include "Night/NightNav.h"
#include "Night/NightShelter.h"
#include "Weapons/WeaponDefinition.h"

#if WITH_DEV_AUTOMATION_TESTS

constexpr EAutomationTestFlags NightLevelFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

// ---------------------------------------------------------------------------
// The shelter and who is controlled
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightSwitchTest, "Nevergone.Night.Level.Switch", NightLevelFlags)

bool FNightSwitchTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	for (const int32 Index : { 1, 2, 0 })
	{
		Stage->Do([Stage, Index]()
		{
			Stage->Player().Input_Survivor(Index);
		});

		Stage->Wait(0.8);

		Stage->Do([this, Stage, Index]()
		{
			ACharacterBase* Body = Stage->Person(Index).GetBody();

			const FString Who = FString::Printf(TEXT("Survivor %d: "), Index + 1);

			TestTrue(Who + TEXT("is the one controlled"), Stage->Player().GetControlled() == &Stage->Person(Index) && Stage->Player().GetPawn() == Body);
			// Or what they see from the fixed gun, whoever is at it.
			const AActor* Seen = Stage->Person(Index).GetMounted();

			TestTrue(Who + TEXT("is the one seen"), Stage->Player().GetViewTarget() == (Seen ? Seen : Body));

			const float Away = FVector::Dist(Stage->Player().PlayerCameraManager->GetCameraLocation(), Body->GetActorLocation());

			TestTrue(Who + FString::Printf(TEXT("has the camera at its back, %.0f cm away"), Away), Away < 260.0f);

			for (int32 Other = 0; Other < 3; ++Other)
			{
				TestEqual(Who + TEXT("only one is the player's"), Stage->Person(Other).GetBody()->IsPlayerControlled(), Other == Index);
			}

			Stage->Number = Body->GetActorLocation().X * 3.0f + Body->GetActorLocation().Y;
		});

		// The stick moves the new one.
		Stage->Until(TEXT("the one controlled walks"), 3.0, [Stage, Index]()
		{
			Stage->Player().Input_Move(0.0f, -1.0f);

			const FVector Now = Stage->Person(Index).GetBody()->GetActorLocation();

			return Stage->Person(Index).GetMounted() || FMath::Abs(Now.X * 3.0f + Now.Y - Stage->Number) > 60.0f;
		});
	}

	return true;
}

// The real keys and buttons, through the engine's own input.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightKeysTest, "Nevergone.Night.Level.KeysAndGamepad", NightLevelFlags)

bool FNightKeysTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	auto Send = [Stage](const FKey& Key, EInputEvent Event)
	{
		Stage->Do([Stage, Key, Event]()
		{
			Stage->Player().InputKey(FInputKeyEventArgs::CreateSimulated(Key, Event, Event == IE_Released ? 0.0f : 1.0f));
		});

		Stage->Wait(0.2);
	};

	auto Tap = [Send](const FKey& Key)
	{
		Send(Key, IE_Pressed);
		Send(Key, IE_Released);
	};

	auto Controls = [this, Stage](const TCHAR* What, int32 Index)
	{
		Stage->Wait(0.6);

		Stage->Do([this, Stage, What, Index]()
		{
			TestTrue(What, Stage->Player().GetControlled() == &Stage->Person(Index));
		});
	};

	auto Holds = [this, Stage](const TCHAR* What, FName Weapon)
	{
		Stage->Wait(0.6);

		Stage->Do([this, Stage, What, Weapon]()
		{
			TestTrue(What, Stage->Player().GetControlled()->GetWeapon()->Id == Weapon);
		});
	};

	auto Shoots = [this, Stage, Send](const TCHAR* What, const FKey& Key)
	{
		Stage->Do([Stage]() { Stage->Count = Stage->Player().GetControlled()->GetLoaded(); });

		Send(Key, IE_Pressed);
		Send(Key, IE_Released);

		Stage->Do([this, Stage, What]() { TestTrue(What, Stage->Player().GetControlled()->GetLoaded() < Stage->Count); });
	};

	Tap(EKeys::Two);
	Controls(TEXT("2 takes the second one"), 1);

	Tap(EKeys::Gamepad_DPad_Left);
	Controls(TEXT("D-pad left takes the first one"), 0);

	Tap(EKeys::Q);
	Holds(TEXT("Q changes to the shotgun"), TEXT("Shotgun"));

	Tap(EKeys::Gamepad_FaceButton_Top);
	Holds(TEXT("Y changes back to the pistol"), TEXT("Pistol"));

	Shoots(TEXT("The left button shoots"), EKeys::LeftMouseButton);
	Shoots(TEXT("The right trigger shoots"), EKeys::Gamepad_RightTrigger);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightReachTest, "Nevergone.Night.Level.EveryArrivalReachesEveryStretch", NightLevelFlags)

bool FNightReachTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Do([this, Stage]()
	{
		TestEqual(TEXT("Stretches of perimeter"), Stage->Mode().GetPerimeter().Num(), 10);
		TestEqual(TEXT("Posts"), Stage->Mode().GetPosts().Num(), 5);
		TestTrue(TEXT("Arrivals"), Stage->Mode().GetArrivals().Num() >= 4);

		const UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(Stage->World());

		const ARecastNavMesh* Mesh = Cast<ARecastNavMesh>(Navigation->GetDefaultNavDataInstance());

		TestTrue(FString::Printf(TEXT("The navmesh %s has tiles: %d, over %s"), *GetNameSafe(Mesh), Mesh ? Mesh->GetNavMeshTilesCount() : 0,
			Mesh ? *Mesh->GetNavMeshBounds().ToString() : TEXT("nothing")), Mesh && Mesh->GetNavMeshTilesCount() > 100);

		// What stands in the yard leaves its hole in it.
		int32 Holes = 0;

		for (TActorIterator<AStaticMeshActor> It(Stage->World()); It; ++It)
		{
			const UStaticMeshComponent* Prop = It->GetStaticMeshComponent();

			const FBox Box = Prop->Bounds.GetBox();

			if (!GetNameSafe(Prop->GetStaticMesh()).StartsWith(TEXT("SM_Yard_")) || !Prop->IsQueryCollisionEnabled() || Box.GetSize().Z < 60.0)
			{
				continue;
			}

			FNavLocation Point;

			TestFalse(FString::Printf(TEXT("Nobody walks through %s"), *GetNameSafe(Prop->GetStaticMesh())),
				Navigation->ProjectPointToNavigation(FVector(Box.GetCenter().X, Box.GetCenter().Y, 0.0), Point, FVector(5.0, 5.0, 50.0)));

			++Holes;
		}

		TestTrue(TEXT("Solid props in the yard"), Holes >= 4);

		int32 Pairs = 0;

		for (const ANightArrival* Arrival : Stage->Mode().GetArrivals())
		{
			ANightZombie* Zombie = Stage->Mode().SpawnZombie(ENightZombieType::Common, Arrival->GetActorLocation());

			for (const ANightBarrier* Stretch : Stage->Mode().GetPerimeter())
			{
				const bool bReaches = FNightMover::CanReach(*Zombie, Stretch->GetAttackPoint(0, 34.0f), UNightNavFilter_Zombie::StaticClass());

				TestTrue(FString::Printf(TEXT("%s reaches %s"), *GetNameSafe(Arrival), *GetNameSafe(Stretch)), bReaches);

				Pairs += bReaches ? 1 : 0;
			}

			// And the perimeter keeps them out while it stands.
			TestFalse(FString::Printf(TEXT("%s is kept out of the yard"), *GetNameSafe(Arrival)),
				FNightMover::CanReach(*Zombie, Stage->Before(Stage->Post(0), 4.0f), UNightNavFilter_Zombie::StaticClass()));

			Zombie->TakeRawDamage(100000.0f, TEXT("Test"));
		}

		AddInfo(FString::Printf(TEXT("%d pairs of arrival and stretch connected"), Pairs));

		// People can go from every post to every other.
		for (const ANightPost* Post : Stage->Mode().GetPosts())
		{
			TestTrue(FString::Printf(TEXT("%s can be walked to"), *Post->DisplayName.ToString()),
				FNightMover::CanReach(*Stage->Person(0).GetBody(), Post->GetStandPoint(), UNightNavFilter_Survivor::StaticClass()));
		}
	});

	return true;
}

// ---------------------------------------------------------------------------
// Shooting, the Common and the barriers
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightShootTest, "Nevergone.Night.Level.ShootAndReload", NightLevelFlags)

bool FNightShootTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Do([Stage]()
	{
		Stage->Mode().SetAlliesActive(false);
		Stage->Mode().SetDepot({ { TEXT("Shells"), 4 } }, 12, 2);

		Stage->Zombie = Stage->Mode().SpawnZombie(ENightZombieType::Common, Stage->Before(Stage->Post(0), 12.0f));
		Stage->Number = Stage->Zombie->GetHealth();

		Stage->Player().Input_Aim(true);
	});

	// The body, then the head.
	Stage->Until(TEXT("a shot hurts it"), 8.0, [Stage]()
	{
		Stage->LookAt(Stage->Zombie->GetChestLocation());
		Stage->Player().Input_Trigger(FMath::Fmod(Stage->World()->GetTimeSeconds(), 0.8) > 0.6);

		return Stage->Zombie->GetHealth() < Stage->Number;
	});

	Stage->Do([this, Stage]()
	{
		TestTrue(TEXT("One pistol shot to the body does not kill"), Stage->Zombie->IsAlive());
		TestTrue(TEXT("The magazine went down"), Stage->Person(0).GetLoaded() < Stage->Mode().GetConfig()->Sidearm->Spec.Magazine);

		Stage->Player().Input_Trigger(false);
	});

	Stage->Until(TEXT("shots to the head kill it"), 8.0, [Stage]()
	{
		Stage->LookAt(Stage->Zombie->GetHeadLocation());
		Stage->Player().Input_Trigger(FMath::Fmod(Stage->World()->GetTimeSeconds(), 0.8) > 0.6);

		return !Stage->Zombie->IsAlive();
	});

	Stage->Do([this, Stage]()
	{
		TestEqual(TEXT("The kill is counted"), Stage->Mode().GetReport().Kills(), 1);

		Stage->Player().Input_Trigger(false);
		Stage->Player().Input_Swap();

		TestTrue(TEXT("Now the shotgun"), Stage->Person(0).GetWeapon()->Id == TEXT("Shotgun"));

		Stage->Count = Stage->Person(0).GetLoaded();
	});

	Stage->Until(TEXT("the shotgun is empty"), 12.0, [Stage]()
	{
		Stage->Player().Input_Trigger(FMath::Fmod(Stage->World()->GetTimeSeconds(), 1.4) > 0.7);

		return Stage->Person(0).GetLoaded() == 0;
	});

	Stage->Do([Stage]()
	{
		Stage->Player().Input_Trigger(false);
		Stage->Player().Input_Reload();
	});

	Stage->Until(TEXT("it is loaded from the depot"), 8.0, [Stage]() { return Stage->Person(0).GetLoaded() > 0; });

	Stage->Do([this, Stage]()
	{
		TestEqual(TEXT("With all that was left"), Stage->Person(0).GetLoaded(), 4);
		TestEqual(TEXT("And the depot is empty"), Stage->Mode().GetAmmo(TEXT("Shells")), 0);
	});

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightBarrierTest, "Nevergone.Night.Level.PerimeterThenPost", NightLevelFlags)

bool FNightBarrierTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Do([Stage]()
	{
		Stage->Mode().SetAlliesActive(false);

		// Two people away, so that only boards are of interest.
		for (int32 Index = 0; Index < 4; ++Index)
		{
			Stage->Zombie = Stage->Mode().SpawnZombie(ENightZombieType::Common, Stage->Before(Stage->Post(0), 24.0f, -3.0f + Index * 2.0f));
		}
	});

	Stage->Until(TEXT("one goes for a stretch of perimeter"), 3.0, [Stage]()
	{
		Stage->Barrier = Stage->Zombie->GetTargetBarrier();

		return Stage->Barrier.IsValid();
	});

	Stage->Do([this, Stage]()
	{
		TestTrue(TEXT("The perimeter comes first"), Stage->Barrier->Kind == ENightBarrierKind::Perimeter);

		for (const ANightBarrier* Stretch : Stage->Mode().GetPerimeter())
		{
			TestTrue(TEXT("The nearest one"), Stage->Barrier->DistanceTo(Stage->Zombie->GetFeet()) <= Stretch->DistanceTo(Stage->Zombie->GetFeet()) + 200.0f);
		}
	});

	Stage->Speed(3.0f);

	Stage->Until(TEXT("the stretch falls"), 150.0, [Stage]() { return !Stage->Barrier->IsStanding(); });

	Stage->Do([this, Stage]()
	{
		TestFalse(TEXT("A fallen perimeter is lost for the night"), Stage->Barrier->CanBeRepaired());
		TestEqual(TEXT("It is counted"), Stage->Mode().GetReport().PerimeterLost, 1);
	});

	Stage->Until(TEXT("they go on to a post"), 20.0, [Stage]()
	{
		Stage->Barrier = Stage->Zombie->GetTargetBarrier();

		return Stage->Barrier.IsValid() && Stage->Barrier->Kind == ENightBarrierKind::Post;
	});

	Stage->Until(TEXT("the post's boards fall"), 200.0, [Stage]() { return !Stage->Barrier->IsStanding(); });

	Stage->Do([this, Stage]()
	{
		TestTrue(TEXT("A post can be raised again"), Stage->Barrier->CanBeRepaired());
	});

	return true;
}

// ---------------------------------------------------------------------------
// The whole night
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightVictoryTest, "Nevergone.Night.Level.WavesDawnAndVictory", NightLevelFlags)

bool FNightVictoryTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this, true);

	TSharedRef<float> Dawn = MakeShared<float>(0.0f);
	TSharedRef<int32> MostNearTheEnd = MakeShared<int32>(0);

	Stage->Speed(8.0f);

	Stage->Until(TEXT("every zombie is dead and it is day"), 600.0, [this, Stage, Dawn, MostNearTheEnd]()
	{
		ANightGameMode& Mode = Stage->Mode();

		if (Mode.GetDawn() < *Dawn - 0.001f)
		{
			AddError(TEXT("The sky went darker"));
		}

		*Dawn = Mode.GetDawn();

		if (Mode.GetReport().Kills() > 0.95f * Mode.GetReport().ZombiesTotal)
		{
			*MostNearTheEnd = FMath::Max(*MostNearTheEnd, Mode.GetAlive());
		}

		for (ANightZombie* Zombie : TArray<ANightZombie*>(Mode.GetZombies()))
		{
			if (Zombie->IsAlive() && Zombie->GetGameTimeSinceCreation() > 2.0f)
			{
				Zombie->TakeRawDamage(100000.0f, TEXT("Test"));
			}
		}

		return Mode.IsOver();
	});

	Stage->Do([this, Stage, Dawn, MostNearTheEnd]()
	{
		const FNightReport& Report = Stage->Mode().GetReport();

		TestEqual(TEXT("Victory"), Report.Outcome, ENightOutcome::Victory);
		TestEqual(TEXT("All of them came and died"), Report.Kills(), Report.ZombiesTotal);
		TestTrue(TEXT("Day"), Stage->Mode().GetDawn() > 0.99f);
		TestEqual(TEXT("Every wave"), Report.WavesStarted, Report.WavesTotal);
		TestTrue(TEXT("The last ones come one by one"), *MostNearTheEnd <= 4);

	});

	Stage->Until(TEXT("the result is on screen"), 10.0, [Stage]() { return Stage->Player().GetHost()->GetMenu()->GetScreen() == ECycleScreen::NightOver; });

	Stage->Do([Stage]() { Stage->Player().GetHost()->GetMenu()->Use(); });

	Stage->Until(TEXT("another night starts"), 30.0, [Stage]()
	{
		return Stage->FindMode() && !Stage->Mode().IsOver() && Stage->Mode().GetSurvivors().Num() == 3 && Stage->Mode().GetReport().Kills() == 0;
	});

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightNoPauseTest, "Nevergone.Night.Level.NoPauseBetweenWaves", NightLevelFlags)

bool FNightNoPauseTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this, true);

	Stage->Do([Stage]() { Stage->Mode().SetAlliesActive(false); });
	Stage->Speed(4.0f);

	Stage->Until(TEXT("the first wave comes"), 30.0, [Stage]() { return Stage->Mode().GetReport().WavesStarted == 1; });
	Stage->Do([this, Stage]() { TestTrue(TEXT("After a while to get ready"), Stage->Mode().GetReport().Seconds >= Stage->Mode().GetConfig()->FirstWaveDelay); });

	Stage->Until(TEXT("all of it is out"), 90.0, [Stage]() { return Stage->Mode().GetWaiting() == 0; });
	Stage->Do([Stage]()
	{
		Stage->Number = Stage->Mode().GetReport().Seconds;
		Stage->Count = Stage->Mode().GetAlive();
	});

	Stage->Until(TEXT("the second one comes"), 6.0, [Stage]() { return Stage->Mode().GetReport().WavesStarted == 2; });
	Stage->Do([this, Stage]()
	{
		TestTrue(TEXT("Nobody waits for the first to be dead"), Stage->Count > 5 && Stage->Mode().GetAlive() >= Stage->Count);
		TestTrue(TEXT("Nor for longer than between two zombies"), Stage->Mode().GetReport().Seconds - Stage->Number < 1.4f * Stage->Mode().GetConfig()->Growth.Intervals[0] + 0.5f);
	});

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightShotgunTest, "Nevergone.Night.Level.ShotgunUpClose", NightLevelFlags)

bool FNightShotgunTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	TSharedRef<TWeakObjectPtr<ANightZombie>> Behind = MakeShared<TWeakObjectPtr<ANightZombie>>();

	// Four metres and a half from the barrel, one right behind the other, at the
	// centre of the body: every time, aimed and from the hip.
	for (int32 Round = 0; Round < 8; ++Round)
	{
		const bool bAims = Round % 2 == 0;

		Stage->Do([Stage, bAims]()
		{
			Stage->Mode().SetAlliesActive(false);

			for (ANightZombie* Zombie : TArray<ANightZombie*>(Stage->Mode().GetZombies()))
			{
				Zombie->TakeRawDamage(100000.0f, TEXT("Test"));
			}

			UNightSurvivorComponent& Me = Stage->Person(0);

			Me.GetBody()->SetActorLocation(Stage->Before(Stage->Post(0), 6.0f) + FVector(0.0f, 0.0f, 92.0f));

			if (Me.GetWeapon()->Id != TEXT("Shotgun"))
			{
				Stage->Player().Input_Swap();
			}

			Stage->Player().Input_Aim(bAims);

		});

		// Aiming moves the lens aside: where to look is known once it is still.
		for (const double Seconds : { 1.0, 0.2, 0.1 })
		{
			Stage->Wait(Seconds);
			Stage->Do([Stage]()
			{
				Stage->LookAt(Stage->Person(0).GetBody()->GetActorLocation() + Stage->Post(0).GetActorForwardVector() * 450.0f);
			});
		}

		Stage->Wait(0.1);
		Stage->Do([Stage, Behind]()
		{
			UNightSurvivorComponent& Me = Stage->Person(0);

			const FVector Out = Stage->Post(0).GetActorForwardVector();

			ANightZombie* First = Stage->Mode().SpawnZombie(ENightZombieType::Common, Me.GetFeet() + Out * 450.0f);
			ANightZombie* Second = Stage->Mode().SpawnZombie(ENightZombieType::Common, Me.GetFeet() + Out * 530.0f);

			Stage->Zombie = First;
			*Behind = Second;
			Stage->Number = Second->GetHealth();

			Stage->LookAt(First->GetActorLocation());
			Stage->Player().Input_Trigger(true);
		});
		Stage->Wait(0.1);
		Stage->Do([this, Stage, Behind, bAims]()
		{
			UNightSurvivorComponent& Me = Stage->Person(0);

			ANightZombie* First = Stage->Zombie.Get();
			ANightZombie* Second = Behind->Get();

			const float Whole = Stage->Number;

			Stage->Player().Input_Trigger(false);

			TestFalse(FString::Printf(TEXT("%s: the first dies"), bAims ? TEXT("Aimed") : TEXT("Hip")), First->IsAlive());
			TestTrue(FString::Printf(TEXT("%s: the one behind is hurt"), bAims ? TEXT("Aimed") : TEXT("Hip")), Second->GetHealth() < Whole);

			AddInfo(FString::Printf(TEXT("%s: %.0f of %.0f left behind"), bAims ? TEXT("Aimed") : TEXT("Hip"), Second->GetHealth(), Whole));

			if (Me.GetLoaded() < 2)
			{
				Stage->Player().Input_Reload();
			}
		});
		Stage->Wait(Round % 4 == 3 ? 4.0 : 0.2);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightLeaperPairTest, "Nevergone.Night.Types.TwoLeapersWarnApart", NightLevelFlags)

bool FNightLeaperPairTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	TSharedRef<TWeakObjectPtr<ANightZombie>> Other = MakeShared<TWeakObjectPtr<ANightZombie>>();
	TSharedRef<TArray<float>> Began = MakeShared<TArray<float>>();

	Stage->Do([Stage, Other]()
	{
		Stage->Mode().SetAlliesActive(false);
		Stage->Zombie = Stage->Mode().SpawnZombie(ENightZombieType::Leaper, Stage->Before(Stage->Post(0), 7.0f, 0.5f));
		*Other = Stage->Mode().SpawnZombie(ENightZombieType::Leaper, Stage->Before(Stage->Post(0), 7.0f, -0.5f));
	});

	Stage->Until(TEXT("both have crouched"), 15.0, [Stage, Other, Began]()
	{
		for (ANightZombie* Each : { Stage->Zombie.Get(), Other->Get() })
		{
			if (Each && Each->IsWarning(0.1f) && (Began->IsEmpty() || Stage->World()->GetTimeSeconds() - Began->Last() > 0.12f))
			{
				Began->Add(Stage->World()->GetTimeSeconds());
			}
		}

		return Began->Num() >= 2;
	});

	Stage->Do([this, Stage, Began]()
	{
		TestTrue(TEXT("Not at the same time"), (*Began)[1] - (*Began)[0] >= Stage->Mode().GetConfig()->LeapWarning * 0.5f);
	});

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightStuckTest, "Nevergone.Night.Level.StuckZombieIsMoved", NightLevelFlags)

bool FNightStuckTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Do([Stage]()
	{
		// Walled in, with no way out.
		const FVector Cell(-3200.0f, 1800.0f, 0.0f);

		for (const FVector& Side : { FVector::ForwardVector, FVector::BackwardVector, FVector::RightVector, FVector::LeftVector })
		{
			AStaticMeshActor* Wall = Stage->World()->SpawnActor<AStaticMeshActor>(Cell + Side * 110.0f + FVector(0.0f, 0.0f, 150.0f), Side.Rotation());

			Wall->SetMobility(EComponentMobility::Movable);
			Wall->GetStaticMeshComponent()->SetStaticMesh(Stage->Mode().GetConfig()->Mesh(TEXT("Cube")));
			Wall->SetActorScale3D(FVector(0.4f, 3.0f, 3.0f));
		}

		Stage->Zombie = Stage->Mode().SpawnZombie(ENightZombieType::Common, Cell);
	});

	Stage->Speed(4.0f);

	Stage->Until(TEXT("it is put back outside"), 30.0, [Stage]()
	{
		return Stage->Mode().GetReport().Repositioned > 0;
	});

	Stage->Do([this, Stage]()
	{
		TestTrue(TEXT("Away from there"), FVector::Dist2D(Stage->Zombie->GetFeet(), FVector(-3200.0f, 1800.0f, 0.0f)) > 500.0f);
		TestTrue(TEXT("Outside the perimeter"), Stage->Mode().GetShelter()->GetZone(Stage->Zombie->GetFeet()) == ENightZone::Outside);
	});

	return true;
}

// ---------------------------------------------------------------------------
// Grabs
// ---------------------------------------------------------------------------

namespace
{
	// A zombie holding a person, with a safeguard on or none.
	void Hold(FNightStage& Stage, int32 Index, bool bSafeguard = false)
	{
		Stage.Mode().SetAlliesActive(false);

		UNightSurvivorComponent& Person = Stage.Person(Index);

		Stage.Zombie = Stage.Mode().SpawnZombie(ENightZombieType::Common, Person.GetFeet() - Person.GetBody()->GetActorForwardVector() * 85.0f);

		Person.SetSafeguard(bSafeguard);

		Stage.Zombie->Grab(Person);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightGrabSafeguardTest, "Nevergone.Night.Grab.Safeguard", NightLevelFlags)

bool FNightGrabSafeguardTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Do([this, Stage]()
	{
		Stage->Mode().SetDepot({ { TEXT("Shells"), 40 } }, 12, 1);

		Hold(*Stage, 1, true);

		TestFalse(TEXT("The safeguard frees them at once"), Stage->Person(1).IsGrabbed());
		TestTrue(TEXT("Unharmed"), Stage->Person(1).IsAlive() && !Stage->Person(1).IsBitten());
		TestFalse(TEXT("It is spent"), Stage->Person(1).HasSafeguard());
		TestEqual(TEXT("The depot's is not"), Stage->Mode().GetSafeguards(), 1);

		Stage->Zombie->TakeRawDamage(100000.0f, TEXT("Test"));
	});
	Stage->Wait(4.0);

	// The one in the depot saves nobody by itself.
	Stage->Do([this, Stage]()
	{
		Hold(*Stage, 1);

		TestTrue(TEXT("Without one on, held"), Stage->Person(1).IsGrabbed());
		TestEqual(TEXT("Still in the depot"), Stage->Mode().GetSafeguards(), 1);

		// Whoever walks up to it takes it.
		UNightSurvivorComponent& Other = Stage->Person(0);

		Other.SetSafeguard(false);
		Other.GetBody()->SetActorLocation(FVector(-120.0f, 0.0f, 92.0f));

		TestTrue(TEXT("Picked up"), Other.Interact() && Other.HasSafeguard());
		TestEqual(TEXT("Out of the depot"), Stage->Mode().GetSafeguards(), 0);
		TestFalse(TEXT("One each, and no more there"), Other.Interact());
	});

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightGrabRescueTest, "Nevergone.Night.Grab.ControlledIsRescued", NightLevelFlags)

bool FNightGrabRescueTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Do([this, Stage]()
	{
		// The other two inside, the nearer one with a clear view.
		Stage->Person(1).GetBody()->SetActorLocation(FVector(-250.0f, 150.0f, 92.0f));
		Stage->Person(2).GetBody()->SetActorLocation(FVector(300.0f, -500.0f, 92.0f));

		Hold(*Stage, 0);

		TestTrue(TEXT("Held"), Stage->Person(0).IsGrabbed());
		TestTrue(TEXT("Control goes at once to the nearest"), Stage->Player().GetControlled() == &Stage->Person(1));

		Stage->Player().Input_Survivor(0);

		TestTrue(TEXT("The one held cannot be taken"), Stage->Player().GetControlled() == &Stage->Person(1));

		Stage->Player().Input_Aim(true);
	});

	Stage->Until(TEXT("shots free the one held"), 2.5, [Stage]()
	{
		Stage->LookAt(Stage->Zombie->GetHeadLocation());
		Stage->Player().Input_Trigger(FMath::Fmod(Stage->World()->GetTimeSeconds(), 0.4) > 0.2);

		return !Stage->Person(0).IsGrabbed();
	});

	Stage->Do([this, Stage]()
	{
		TestTrue(TEXT("Unharmed"), Stage->Person(0).IsAlive() && !Stage->Person(0).IsBitten());
		TestEqual(TEXT("A rescue"), Stage->Mode().GetReport().Rescues, 1);
	});

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightGrabBiteTest, "Nevergone.Night.Grab.BiteTwice", NightLevelFlags)

bool FNightGrabBiteTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Do([this, Stage]()
	{
		Hold(*Stage, 1);

		TestTrue(TEXT("The one controlled stays"), Stage->Player().GetControlled() == &Stage->Person(0));

		// Every outcome comes from the same roll; here it is a bite.
		Stage->Person(1).EndGrab(ENightGrabEnd::Bitten);

		TestTrue(TEXT("Marked and still in the fight"), Stage->Person(1).IsBitten() && Stage->Person(1).CanAct());

		Stage->Zombie->TakeRawDamage(100000.0f, TEXT("Test"));
	});

	Stage->Wait(4.0);

	Stage->Do([this, Stage]()
	{
		Hold(*Stage, 1);

		TestTrue(TEXT("Held again"), Stage->Person(1).IsGrabbed());

		Stage->Number = Stage->World()->GetTimeSeconds();
	});

	Stage->Until(TEXT("the second grab ends"), 4.0, [Stage]() { return !Stage->Person(1).IsGrabbed(); });

	Stage->Do([this, Stage]()
	{
		const float Window = Stage->World()->GetTimeSeconds() - Stage->Number;

		TestTrue(FString::Printf(TEXT("There were %.1f s to help"), Window), Window > 1.5f);

		Stage->Zombie->TakeRawDamage(100000.0f, TEXT("Test"));
	});
	Stage->Wait(4.0);
	Stage->Do([this, Stage]()
	{
		TestFalse(TEXT("The night goes on"), Stage->Mode().IsOver());

		// A second bite is a bite: only the draw kills.
		if (Stage->Person(1).IsAlive())
		{
			TestTrue(TEXT("Bitten twice and still in the fight"), Stage->Person(1).IsBitten() && Stage->Person(1).CanAct());

			Hold(*Stage, 1);
			Stage->Person(1).EndGrab(ENightGrabEnd::Killed);
		}

		Stage->Player().Input_Survivor(1);

		TestTrue(TEXT("The dead cannot be controlled"), Stage->Player().GetControlled() == &Stage->Person(0));
	});

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightTurningTest, "Nevergone.Night.Grab.TurningTakesControlAway", NightLevelFlags)

bool FNightTurningTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Do([this, Stage]()
	{
		TestTrue(TEXT("Until the first sign they are the player's"), Stage->Player().GetControlled() == &Stage->Person(0) && Stage->Person(0).CanAct());

		Stage->Person(0).UpdateTurning(0.05f);

		TestTrue(TEXT("Turning"), Stage->Person(0).IsTurning() && !Stage->Person(0).CanAct());
		TestTrue(TEXT("Control goes to another at once"), Stage->Player().GetControlled() != &Stage->Person(0));

		Stage->Player().Input_Survivor(0);
		TestTrue(TEXT("And cannot come back"), Stage->Player().GetControlled() != &Stage->Person(0));

		TestFalse(TEXT("Not over in two seconds"), Stage->Person(0).UpdateTurning(2.0f));
		TestTrue(TEXT("Over in five"), Stage->Person(0).UpdateTurning(3.0f));

		// The last one turning is a defeat, and nobody waits for it to end.
		for (const int32 Index : { 1, 2 })
		{
			Hold(*Stage, Index);

			if (Index == 1)
			{
				Stage->Person(Index).EndGrab(ENightGrabEnd::Killed);
			}
			else
			{
				Stage->Person(Index).EndGrab(ENightGrabEnd::Rescued);
			}
		}

		Stage->Person(2).UpdateTurning(0.05f);
	});
	Stage->Until(TEXT("the night is lost"), 1.0, [Stage]() { return Stage->Mode().IsOver(); });

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightLastTurnTest, "Nevergone.Night.Grab.TheLastOneDoesNotTurn", NightLevelFlags)

bool FNightLastTurnTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Do([Stage]()
	{
		Stage->Mode().SetAlliesActive(false);

		// All three run out tonight, and the time has come.
		for (int32 Index = 0; Index < 3; ++Index)
		{
			Stage->Person(Index).SetDueToTurn(true);
		}

		Stage->Mode().SetTurnAtShare(0.0f);
	});
	Stage->Wait(13.0);
	Stage->Do([this, Stage]()
	{
		int32 Turned = 0;
		int32 Standing = 0;

		for (const UNightSurvivorComponent* Person : Stage->Mode().GetSurvivors())
		{
			Turned += Person->HasTurned() ? 1 : 0;
			Standing += Person->CanAct() ? 1 : 0;
		}

		TestEqual(TEXT("Two turn in the same night"), Turned, 2);
		TestEqual(TEXT("The last one does not"), Standing, 1);
		TestFalse(TEXT("And the night goes on"), Stage->Mode().IsOver());
	});

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightGrabLastTest, "Nevergone.Night.Grab.LastAliveAndDefeat", NightLevelFlags)

bool FNightGrabLastTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Do([this, Stage]()
	{
		for (const int32 Index : { 1, 2 })
		{
			Hold(*Stage, Index);

			Stage->Person(Index).EndGrab(ENightGrabEnd::Killed);
		}

		TestFalse(TEXT("Two dead are not a defeat"), Stage->Mode().IsOver());

		Hold(*Stage, 0);

		TestTrue(TEXT("With nobody else the view stays"), Stage->Player().GetControlled() == &Stage->Person(0) && Stage->Person(0).IsGrabbed());
	});

	Stage->Until(TEXT("the grab ends"), 4.0, [Stage]() { return !Stage->Person(0).IsGrabbed(); });

	Stage->Do([this, Stage]()
	{
		if (Stage->Person(0).IsAlive())
		{
			TestTrue(TEXT("Bitten, and in control again"), Stage->Person(0).IsBitten() && Stage->Person(0).CanAct());
		}

		Stage->Zombie->TakeRawDamage(100000.0f, TEXT("Test"));
	});

	Stage->Wait(4.0);
	Stage->Do([Stage]()
	{
		if (Stage->Person(0).IsAlive())
		{
			Hold(*Stage, 0);
			Stage->Person(0).EndGrab(ENightGrabEnd::Killed);
		}
	});
	Stage->Until(TEXT("the night is lost"), 5.0, [Stage]() { return Stage->Mode().IsOver(); });

	Stage->Do([this, Stage]()
	{
		TestEqual(TEXT("Defeat"), Stage->Mode().GetReport().Outcome, ENightOutcome::Defeat);
	});

	return true;
}

// ---------------------------------------------------------------------------
// Orders
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightOrderFocusTest, "Nevergone.Night.Order.Focus", NightLevelFlags)

bool FNightOrderFocusTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Do([Stage]()
	{
		// Before the second one's post: a near one and, further out, the target.
		Stage->Mode().SpawnZombie(ENightZombieType::Brute, Stage->Before(*Stage->Person(1).Post, 8.0f, -2.0f));

		Stage->Zombie = Stage->Mode().SpawnZombie(ENightZombieType::Common, Stage->Before(*Stage->Person(1).Post, 15.0f, 2.0f));

		// Given with the button, pointing from where the player is not: the pick
		// itself is what the next check is about.
		NightOrders::Give(Stage->Mode(), { ENightOrder::Focus, Stage->Zombie, Stage->Zombie->GetChestLocation() }, &Stage->Person(0));
	});

	Stage->Do([this, Stage]()
	{
		TestTrue(TEXT("The nearest to it takes the order"), UNightAllyComponent::Of(&Stage->Person(1))->GetOrder() == ENightOrder::Focus);
	});

	Stage->Until(TEXT("the target dies first"), 14.0, [Stage]() { return !Stage->Zombie->IsAlive(); });

	Stage->Do([this, Stage]()
	{
		TestEqual(TEXT("Only it died"), Stage->Mode().GetReport().Kills(), 1);
		TestTrue(TEXT("The order is over"), UNightAllyComponent::Of(&Stage->Person(1))->GetOrder() == ENightOrder::None);
	});

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightOrderPointTest, "Nevergone.Night.Order.PointAndRelease", NightLevelFlags)

bool FNightOrderPointTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Do([Stage]()
	{
		Stage->Mode().SetAlliesActive(true);

		Stage->Zombie = Stage->Mode().SpawnZombie(ENightZombieType::Brute, Stage->Before(Stage->Post(0), 12.0f));

		Stage->Player().Input_Order(true);
	});

	Stage->Until(TEXT("the zombie under the crosshair is what would be ordered"), 3.0, [Stage]()
	{
		Stage->LookAt(Stage->Zombie->GetChestLocation());

		return Stage->Player().GetOrderPreview().Kind == ENightOrder::Focus && Stage->Player().GetOrderPreview().Actor == Stage->Zombie;
	});

	Stage->Do([this, Stage]()
	{
		Stage->Player().Input_Order(false);

		TestTrue(TEXT("Somebody took it"), Stage->Player().GetLastExecutor() != nullptr);
		TestEqual(TEXT("It is counted"), Stage->Mode().GetReport().Orders, 1);
	});

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightOrderRepairTest, "Nevergone.Night.Order.Repair", NightLevelFlags)

bool FNightOrderRepairTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Do([this, Stage]()
	{
		ANightBarrier* Boards = Stage->Person(1).Post->Barrier;

		while (Boards->GetHealthShare() > 0.4f)
		{
			Boards->TakeHit(10.0f, nullptr);
		}

		Stage->Barrier = Boards;
		Stage->Number = Boards->GetHealthShare();
		Stage->Count = Stage->Mode().GetMaterial();

		TestTrue(TEXT("The one at the post takes it"),
			NightOrders::Give(Stage->Mode(), { ENightOrder::Repair, Boards, Boards->GetActorLocation() }, &Stage->Person(0)) == &Stage->Person(1));
	});

	Stage->Until(TEXT("the boards are better"), 15.0, [Stage]() { return Stage->Barrier->GetHealthShare() > Stage->Number + 0.05f; });

	Stage->Do([this, Stage]()
	{
		TestTrue(TEXT("It cost material"), Stage->Mode().GetMaterial() < Stage->Count);
	});

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightOrderEndsTest, "Nevergone.Night.Order.SaysHowItEnded", NightLevelFlags)

bool FNightOrderEndsTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	TSharedRef<TArray<ENightOrderEnd>> Ends = MakeShared<TArray<ENightOrderEnd>>();

	const auto Shoot = [Stage]()
	{
		Stage->Zombie = Stage->Mode().SpawnZombie(ENightZombieType::Common, Stage->Before(*Stage->Person(1).Post, 15.0f));

		NightOrders::Give(Stage->Mode(), { ENightOrder::Focus, Stage->Zombie, Stage->Zombie->GetChestLocation() }, &Stage->Person(0));
	};

	Stage->Do([Stage, Ends, Shoot]()
	{
		Stage->Mode().OnOrderEnded.AddLambda([Ends](UNightSurvivorComponent*, const FNightOrderTarget&, ENightOrderEnd End) { Ends->Add(End); });

		Shoot();

		// Another one for the same person, before the first is over.
		Shoot();
	});

	Stage->Do([this, Stage, Ends]()
	{
		TestTrue(TEXT("A new order drops the one before"), Ends->Num() == 1 && Ends->Last() == ENightOrderEnd::Cancelled);

		Stage->Zombie->TakeRawDamage(100000.0f, TEXT("Test"));
	});

	Stage->Until(TEXT("the target is down and the order done"), 3.0, [Ends]() { return Ends->Num() == 2 && Ends->Last() == ENightOrderEnd::Done; });

	Stage->Do([Stage]()
	{
		ANightBarrier* Boards = Stage->Person(1).Post->Barrier;

		Boards->TakeHit(60.0f, nullptr);

		NightOrders::Give(Stage->Mode(), { ENightOrder::Repair, Boards, Boards->GetActorLocation() }, &Stage->Person(0));

		// Nothing left to repair it with.
		Stage->Mode().SpendMaterial(Stage->Mode().GetMaterial());
	});

	Stage->Until(TEXT("the order proves impossible"), 5.0, [Ends]() { return Ends->Num() == 3 && Ends->Last() == ENightOrderEnd::Impossible; });

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightOrderOwnPostTest, "Nevergone.Night.Order.AtItsOwnPost", NightLevelFlags)

bool FNightOrderOwnPostTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	TSharedRef<TArray<ENightOrderEnd>> Ends = MakeShared<TArray<ENightOrderEnd>>();

	const auto Gunner = [Stage]() -> UNightSurvivorComponent&
	{
		return Stage->Person(Stage->Person(1).Post->Turret ? 1 : 2);
	};

	Stage->Until(TEXT("the gunner is at the gun"), 5.0, [Gunner]() { return Gunner().GetMounted() != nullptr; });

	Stage->Do([this, Stage, Ends, Gunner]()
	{
		Stage->Mode().OnOrderEnded.AddLambda([Ends](UNightSurvivorComponent*, const FNightOrderTarget&, ENightOrderEnd End) { Ends->Add(End); });

		ANightBarrier* Boards = Gunner().Post->Barrier;

		Boards->TakeHit(20.0f, nullptr);

		TestTrue(TEXT("The gunner takes it"),
			NightOrders::Give(Stage->Mode(), { ENightOrder::Repair, Boards, Boards->GetActorLocation() }, &Stage->Person(0)) == &Gunner());
	});

	Stage->Until(TEXT("the gunner lets go of the gun and mends the boards"), 20.0, [Ends]() { return Ends->Num() == 1 && Ends->Last() == ENightOrderEnd::Done; });

	Stage->Do([Stage, Gunner]()
	{
		ANightPost& Post = *Gunner().Post;

		NightOrders::Give(Stage->Mode(), { ENightOrder::Move, &Post, Post.GetSignPoint() }, &Stage->Person(0));
	});

	Stage->Until(TEXT("already there is done at once"), 3.0, [Ends]() { return Ends->Num() == 2 && Ends->Last() == ENightOrderEnd::Done; });

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightOrderMoveTest, "Nevergone.Night.Order.MovePost", NightLevelFlags)

bool FNightOrderMoveTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Do([this, Stage]()
	{
		// A post nobody is at.
		for (int32 Index = 0; Index < 5; ++Index)
		{
			Stage->Count = Stage->Mode().FindOccupant(Stage->Post(Index)) ? Stage->Count : Index;
		}

		ANightPost& Post = Stage->Post(Stage->Count);

		TestNotNull(TEXT("Somebody goes"), NightOrders::Give(Stage->Mode(), { ENightOrder::Move, &Post, Post.GetSignPoint() }, &Stage->Person(0)));
	});

	Stage->Until(TEXT("somebody defends it"), 20.0, [Stage]()
	{
		const UNightSurvivorComponent* Who = Stage->Mode().FindOccupant(Stage->Post(Stage->Count));

		return Who && Who != &Stage->Person(0) && Who->Post == &Stage->Post(Stage->Count) && Stage->Post(Stage->Count).Contains(Who->GetFeet());
	});

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightOrderTriggerTest, "Nevergone.Night.Order.TriggerExplosive", NightLevelFlags)

bool FNightOrderTriggerTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Do([this, Stage]()
	{
		ANightExplosive* Charge = Stage->Mode().GetExplosives()[0];

		for (int32 Index = 0; Index < 5; ++Index)
		{
			Stage->Mode().SpawnZombie(ENightZombieType::Common, Charge->GetActorLocation() + FVector(-160.0f + Index * 80.0f, 0.0f, 0.0f)
				+ Charge->GetActorLocation().GetSafeNormal2D() * 260.0f);
		}

		TestNotNull(TEXT("Somebody goes"), NightOrders::Give(Stage->Mode(), { ENightOrder::Trigger, Charge, Charge->GetActorLocation() }, &Stage->Person(0)));
	});

	Stage->Until(TEXT("it goes off"), 25.0, [Stage]() { return Stage->Mode().GetExplosives()[0]->IsSpent(); });

	Stage->Do([this, Stage]()
	{
		TestTrue(FString::Printf(TEXT("It killed %d"), Stage->Mode().GetReport().ExplosiveKills), Stage->Mode().GetReport().ExplosiveKills >= 3);
		TestTrue(TEXT("Nobody of ours"), Stage->Person(0).IsAlive() && Stage->Person(1).IsAlive() && Stage->Person(2).IsAlive());
	});

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightBlastTest, "Nevergone.Night.Defence.ExplosiveHurtsPeople", NightLevelFlags)

bool FNightBlastTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Do([this, Stage]()
	{
		Stage->Mode().SetAlliesActive(false);

		ANightExplosive* Charge = Stage->Mode().GetExplosives()[0];

		TestFalse(TEXT("With everybody in the shelter it is safe"), Charge->IsAnybodyNear());

		const FVector At = Charge->GetActorLocation() + FVector(0.0f, 0.0f, 92.0f);

		// Towards the yard, where the ground is clear.
		const FVector In = (-Charge->GetActorLocation()).GetSafeNormal2D();
		const FVector Side = FVector::CrossProduct(In, FVector::UpVector);

		Stage->Person(0).GetBody()->SetActorLocation(At + In * 380.0f);
		Stage->Person(1).GetBody()->SetActorLocation(At + In * 150.0f);
		Stage->Person(2).GetBody()->SetActorLocation(At + In * 300.0f + Side * 180.0f);

		// As near as the second one, behind something solid.
		AStaticMeshActor* Wall = Stage->World()->SpawnActor<AStaticMeshActor>(At + In * 200.0f + Side * 120.0f, In.Rotation());

		Wall->SetMobility(EComponentMobility::Movable);
		Wall->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		Wall->SetActorScale3D(FVector(0.2f, 1.2f, 4.0f));

		TestTrue(TEXT("Not now"), Charge->IsAnybodyNear());
		TestTrue(TEXT("The player still can"), Charge->Trigger());
	});

	Stage->Until(TEXT("it goes off"), 3.0, [Stage]() { return Stage->Mode().GetExplosives()[0]->IsSpent(); });

	Stage->Do([this, Stage]()
	{
		TestTrue(TEXT("Far: on the ground"), Stage->Person(0).IsAlive() && Stage->Person(0).IsDown());
		TestFalse(TEXT("Near: dead"), Stage->Person(1).IsAlive());
		TestTrue(TEXT("Behind a wall: nothing"), Stage->Person(2).CanAct());
	});

	Stage->Wait(2.5);
	Stage->Do([this, Stage]() { TestTrue(TEXT("Still down"), Stage->Person(0).IsDown()); });
	Stage->Until(TEXT("and up again"), 1.0, [Stage]() { return Stage->Person(0).CanAct(); });

	return true;
}

// ---------------------------------------------------------------------------
// Brute, Leaper and the defences
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightBruteTest, "Nevergone.Night.Types.BruteIgnoresPeople", NightLevelFlags)

bool FNightBruteTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Do([Stage]()
	{
		Stage->Mode().SetAlliesActive(false);

		// Somebody in the open, right on its way.
		Stage->Person(1).GetBody()->SetActorLocation(Stage->Before(Stage->Post(0), 5.0f, 1.2f) + FVector(0.0f, 0.0f, 92.0f));

		Stage->Zombie = Stage->Mode().SpawnZombie(ENightZombieType::Brute, Stage->Before(Stage->Post(0), 9.0f));
	});

	Stage->Until(TEXT("it hits the boards"), 25.0, [this, Stage]()
	{
		if (Stage->Zombie->GetTargetPerson() || Stage->Person(1).IsGrabbed())
		{
			AddError(TEXT("The Brute went for a person"));
		}

		return Stage->Zombie->GetTargetBarrier() && Stage->Zombie->GetTargetBarrier()->GetHealthShare() < 1.0f;
	});

	return true;
}

// One before each post, with every barricade gone: all of them get in.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightBruteEntersTest, "Nevergone.Night.Types.BruteGetsInside", NightLevelFlags)

bool FNightBruteEntersTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Do([Stage]()
	{
		Stage->Mode().SetAlliesActive(false);

		for (ANightBarrier* Barrier : TArray<TObjectPtr<ANightBarrier>>(Stage->Mode().GetPostBarriers()))
		{
			Barrier->TakeHit(100000.0f, nullptr);
		}

		for (int32 Index = 0; Index < 3; ++Index)
		{
			// In the middle: nobody to stop for at the openings.
			Stage->Person(Index).GetBody()->SetActorLocation(FVector(-250.0f, -150.0f + Index * 150.0f, 92.0f));
		}

		for (int32 Index = 0; Index < Stage->Mode().GetPosts().Num(); ++Index)
		{
			Stage->Mode().SpawnZombie(ENightZombieType::Brute, Stage->Before(Stage->Post(Index), 5.0f));
		}
	});
	Stage->Wait(11.0);
	Stage->Do([this, Stage]()
	{
		TestEqual(TEXT("Nobody was moved"), Stage->Mode().GetReport().Repositioned, 0);

		for (const ANightZombie* Zombie : Stage->Mode().GetZombies())
		{
			TestTrue(FString::Printf(TEXT("%s is inside, not at %s"), *Zombie->GetName(), *Zombie->GetFeet().ToCompactString()),
				Stage->Mode().GetShelter()->GetZone(Zombie->GetFeet()) == ENightZone::Interior);
		}
	});

	return true;
}

namespace
{
	void BreakPosts(FNightStage& Stage)
	{
		for (ANightBarrier* Barrier : TArray<TObjectPtr<ANightBarrier>>(Stage.Mode().GetPostBarriers()))
		{
			Barrier->TakeHit(100000.0f, nullptr);
		}
	}

	// Nothing left to break, somebody alone and a Brute in front of them.
	void FaceBrute(FNightStage& Stage, int32 Index)
	{
		Stage.Mode().SetAlliesActive(false);

		BreakPosts(Stage);

		for (int32 Other = 0; Other < 3; ++Other)
		{
			Stage.Person(Other).GetBody()->SetActorLocation(Other == Index ? FVector(-250.0f, 150.0f, 92.0f) : FVector(450.0f, -500.0f + Other * 120.0f, 92.0f));
		}

		Stage.Zombie = Stage.Mode().SpawnZombie(ENightZombieType::Brute, FVector(-250.0f, 550.0f, 0.0f));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightBlowTest, "Nevergone.Night.Types.BruteStrikesPeople", NightLevelFlags)

bool FNightBlowTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Do([Stage]()
	{
		FaceBrute(*Stage, 0);

		Stage->Person(0).SetSafeguard(true);
	});
	Stage->Until(TEXT("it raises its arms"), 12.0, [Stage]()
	{
		Stage->Number = Stage->World()->GetTimeSeconds();

		return Stage->Zombie->GetState() == ENightZombieState::Winding;
	});
	Stage->Until(TEXT("it knocks them down"), 3.0, [Stage]() { return Stage->Person(0).IsDown(); });
	Stage->Do([this, Stage]()
	{
		const float Warned = Stage->World()->GetTimeSeconds() - Stage->Number;

		TestTrue(FString::Printf(TEXT("After %.1f s to walk away"), Warned), Warned > 1.0f);
		TestTrue(TEXT("Alive, and nobody can drive them"), Stage->Person(0).IsAlive() && !Stage->Person(0).CanAct());
		TestTrue(TEXT("The safeguard does nothing"), Stage->Person(0).HasSafeguard());
		TestTrue(TEXT("Control went to another"), Stage->Player().GetControlled() != &Stage->Person(0));
	});
	Stage->Until(TEXT("the next blow kills"), 5.0, [Stage]() { return !Stage->Person(0).IsAlive(); });

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightBlowHelpTest, "Nevergone.Night.Types.BruteIsDrawnAway", NightLevelFlags)

bool FNightBlowHelpTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Do([Stage]() { FaceBrute(*Stage, 0); });
	Stage->Until(TEXT("it knocks them down"), 15.0, [Stage]() { return Stage->Person(0).IsDown(); });
	Stage->Do([this, Stage]()
	{
		Stage->Zombie->Notice(&Stage->Person(1));
	});
	Stage->Until(TEXT("it leaves them for who shot it"), 2.0, [Stage]() { return Stage->Zombie->GetTargetPerson() == &Stage->Person(1); });
	Stage->Until(TEXT("they get up"), 4.0, [Stage]() { return Stage->Person(0).CanAct(); });
	Stage->Do([this, Stage]()
	{
		TestEqual(TEXT("One fall"), Stage->Mode().GetReport().Downs, 1);

		const float Health = Stage->Zombie->GetHealth();
		const FVector From = Stage->Zombie->GetFeet();

		Stage->Zombie->Daze(FVector::ForwardVector);

		TestTrue(TEXT("A charge leaves it lost, not dead"), Stage->Zombie->GetState() == ENightZombieState::Staggered && Stage->Zombie->GetHealth() == Health);
		TestTrue(TEXT("After nobody"), Stage->Zombie->GetTargetPerson() == nullptr);

		Stage->Number = From.X;
	});
	Stage->Wait(1.0);
	Stage->Do([this, Stage]()
	{
		TestTrue(TEXT("And thrown back"), Stage->Zombie->GetFeet().X > Stage->Number + 100.0f);
	});

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightBlowDodgeTest, "Nevergone.Night.Types.AlliesStepOutOfTheBlow", NightLevelFlags)

bool FNightBlowDodgeTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Do([Stage]()
	{
		FaceBrute(*Stage, 1);

		// Already upon them, with no shotgun: they are not to kill it before it
		// strikes.
		Stage->Person(1).SetSecondWeapon(NAME_None);
		Stage->Zombie->SetActorLocation(Stage->Person(1).GetBody()->GetActorLocation() + FVector(0.0f, 210.0f, 20.0f));

		Stage->Mode().SetAlliesActive(true);

		UNightAllyComponent::Of(&Stage->Person(2))->SetComponentTickEnabled(false);

		Stage->Number = 0.0f;
	});

	// Four blows raised at somebody the AI drives.
	Stage->Until(TEXT("it strikes at them again and again"), 40.0, [Stage]()
	{
		const bool bWinding = Stage->Zombie->GetState() == ENightZombieState::Winding;

		Stage->Count += bWinding && Stage->Number == 0.0f ? 1 : 0;
		Stage->Number = bWinding ? 1.0f : 0.0f;

		return Stage->Count >= 4 || !Stage->Zombie->IsAlive();
	});
	Stage->Do([this, Stage]()
	{
		TestTrue(TEXT("It did strike"), Stage->Count > 0);
		TestEqual(TEXT("Nobody was hit"), Stage->Mode().GetReport().Downs, 0);
	});

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightPatrolTest, "Nevergone.Night.Level.PatrolGoesWhereItIsWorst", NightLevelFlags)

bool FNightPatrolTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Do([Stage]()
	{
		Stage->Person(1).Post = nullptr;
		Stage->Person(1).SetPatrol(true);

		for (int32 Index = 0; Index < 2; ++Index)
		{
			Stage->Mode().SpawnZombie(ENightZombieType::Brute, Stage->Before(Stage->Post(2), 7.0f, Index - 0.5f));
		}
	});
	Stage->Until(TEXT("it goes to the post under attack"), 25.0, [Stage]()
	{
		return FVector::Dist2D(Stage->Person(1).GetFeet(), Stage->Post(2).GetStandPoint()) < 300.0f;
	});
	Stage->Wait(3.0);
	Stage->Do([this, Stage]()
	{
		TestTrue(TEXT("And stays there"), FVector::Dist2D(Stage->Person(1).GetFeet(), Stage->Post(2).GetStandPoint()) < 350.0f);
		TestTrue(TEXT("Owning no post"), Stage->Person(1).Post == nullptr && Stage->Person(1).IsOnPatrol());
		TestFalse(TEXT("And mending nothing"), Stage->Person(1).IsRepairing());
	});

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightLeaperTest, "Nevergone.Night.Types.LeaperJumpsThePerimeter", NightLevelFlags)

bool FNightLeaperTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Do([Stage]()
	{
		Stage->Mode().SetAlliesActive(false);

		for (int32 Index = 0; Index < 3; ++Index)
		{
			Stage->Person(Index).SetSafeguard(false);
		}

		Stage->Zombie = Stage->Mode().SpawnZombie(ENightZombieType::Leaper, Stage->Before(Stage->Post(0), 22.0f));
	});

	Stage->Until(TEXT("it is in the yard"), 15.0, [Stage]()
	{
		return Stage->Mode().GetShelter()->GetZone(Stage->Zombie->GetFeet()) == ENightZone::Yard && Stage->Zombie->GetState() != ENightZombieState::Leaping;
	});

	Stage->Do([this, Stage]()
	{
		TestEqual(TEXT("With the perimeter whole"), Stage->Mode().GetReport().PerimeterLost, 0);
	});

	Stage->Until(TEXT("it crouches before the boards of somebody"), 15.0, [Stage]()
	{
		const ANightBarrier* Boards = Stage->Zombie->GetTargetBarrier();

		Stage->Number = Stage->World()->GetTimeSeconds();

		return Stage->Zombie->GetState() == ENightZombieState::Crouching && Boards && Boards->Post && Stage->Mode().FindOccupant(*Boards->Post);
	});
	Stage->Until(TEXT("it jumps"), 3.0, [Stage]() { return Stage->Zombie->GetState() == ENightZombieState::Leaping; });
	Stage->Do([this, Stage]()
	{
		const float Warned = Stage->World()->GetTimeSeconds() - Stage->Number;

		TestTrue(FString::Printf(TEXT("After %.1f s to shoot it"), Warned), Warned > 0.7f);
	});
	Stage->Until(TEXT("and has them, the boards whole"), 2.0, [Stage]()
	{
		const UNightSurvivorComponent* Held = Stage->Zombie->GetTargetPerson();

		return Held && Held->IsGrabbed() && Held->Post && Held->Post->Barrier->GetHealthShare() >= 1.0f;
	});

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightTrapTest, "Nevergone.Night.Defence.Trap", NightLevelFlags)

bool FNightTrapTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Do([Stage]()
	{
		Stage->Mode().SetAlliesActive(false);

		const ANightTrap* Trap = Stage->Mode().GetTraps()[0];

		Stage->Count = Trap->GetUsesLeft();

		Stage->Zombie = Stage->Mode().SpawnZombie(ENightZombieType::Common, Trap->GetActorLocation() + Trap->GetActorLocation().GetSafeNormal2D() * 220.0f);
		Stage->Number = Stage->Zombie->GetHealth();
	});

	Stage->Until(TEXT("the spikes hurt it"), 10.0, [Stage]() { return Stage->Zombie->GetHealth() < Stage->Number; });

	Stage->Do([this, Stage]()
	{
		TestEqual(TEXT("And wear out"), Stage->Mode().GetTraps()[0]->GetUsesLeft(), Stage->Count - 1);
	});

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightTurretTest, "Nevergone.Night.Defence.FixedGun", NightLevelFlags)

bool FNightTurretTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	Stage->Do([this, Stage]()
	{
		Stage->Mode().SetAlliesActive(false);
		Stage->Player().Input_Survivor(2);

		ANightTurret* Gun = Stage->Mode().GetTurrets()[0];

		Stage->Person(2).GetBody()->SetActorLocation(Gun->GetGunnerPoint() + FVector(0.0f, 0.0f, 92.0f));

		if (!Stage->Person(2).GetMounted())
		{
			Stage->Player().Input_Interact(true);
			Stage->Player().Input_Interact(false);
		}

		TestTrue(TEXT("A tap mounts it"), Stage->Person(2).GetMounted() == Gun);

		Stage->Count = Gun->GetBelt();

		for (int32 Index = 0; Index < 4; ++Index)
		{
			Stage->Zombie = Stage->Mode().SpawnZombie(ENightZombieType::Common, Stage->Before(*Stage->Person(2).Post, 10.0f + Index, 0.5f * Index));
		}
	});

	Stage->Until(TEXT("it kills them all"), 12.0, [Stage]()
	{
		for (const ANightZombie* Zombie : Stage->Mode().GetZombies())
		{
			if (Zombie->IsAlive())
			{
				Stage->LookAt(Zombie->GetChestLocation());

				Stage->Player().Input_Trigger(true);

				return false;
			}
		}

		return true;
	});

	Stage->Do([this, Stage]()
	{
		const ANightTurret* Gun = Stage->Mode().GetTurrets()[0];

		TestTrue(TEXT("The belt went down"), Gun->GetBelt() < Stage->Count);
		TestTrue(TEXT("It is hot"), Gun->GetHeat() > 0.0f);
		TestTrue(TEXT("The kills are its own"), Stage->Mode().GetReport().TurretKills >= 4);

		Stage->Player().Input_Trigger(false);
		Stage->Player().Input_Move(0.0f, -1.0f);

		TestNull(TEXT("Stepping back leaves it"), Stage->Person(2).GetMounted());
	});

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightDepotTest, "Nevergone.Night.Shelter.DepotShowsTheStock", NightLevelFlags)

bool FNightDepotTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	auto Bench = [Stage]() -> const ANightDepot*
	{
		TActorIterator<ANightDepot> It(Stage->World());

		return It ? *It : nullptr;
	};

	Stage->Do([Stage]() { Stage->Mode().SetDepot({ { TEXT("Shells"), 16 } }, 7, 1); });
	Stage->Wait(0.2);

	Stage->Do([this, Bench]()
	{
		const ANightDepot* Depot = Bench();

		if (TestNotNull(TEXT("The level has a depot"), Depot))
		{
			TestEqual(TEXT("Boxes"), Depot->GetShownBoxes(), 4);
			TestEqual(TEXT("Planks"), Depot->GetShownPlanks(), 7);
			TestEqual(TEXT("Crowbars"), Depot->GetShownBars(), 1);
		}
	});

	Stage->Do([Stage]() { Stage->Mode().SetDepot({ { TEXT("Shells"), 500 } }, 500, 500); });
	Stage->Wait(0.2);

	Stage->Do([this, Bench]()
	{
		if (const ANightDepot* Depot = Bench())
		{
			TestTrue(TEXT("Past the room there is, it shows full"), Depot->GetShownBoxes() == 12 && Depot->GetShownPlanks() == 15 && Depot->GetShownBars() == 4);
		}
	});

	return true;
}

// Both doors: each has its own way round.
IMPLEMENT_COMPLEX_AUTOMATION_TEST(FNightDoorWayTest, "Nevergone.Night.Shelter.DoorNeverTraps", NightLevelFlags)

void FNightDoorWayTest::GetTests(TArray<FString>& OutBeautifiedNames, TArray<FString>& OutTestCommands) const
{
	for (const TCHAR* Which : { TEXT("0"), TEXT("1") })
	{
		OutBeautifiedNames.Add(Which);
		OutTestCommands.Add(Which);
	}
}

bool FNightDoorWayTest::RunTest(const FString& Parameters)
{
	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	const int32 Which = FCString::Atoi(*Parameters);

	auto Door = [Stage, Which]() -> ANightDoor*
	{
		int32 Index = 0;

		for (TActorIterator<ANightDoor> It(Stage->World()); It; ++It)
		{
			if (Index++ == Which)
			{
				return *It;
			}
		}

		return nullptr;
	};

	// One ally against the inside wall where the leaf runs, another in front of
	// the door to open it.
	Stage->Do([Stage, Door]()
	{
		Stage->Mode().SetAlliesActive(false);

		const FTransform Way = Door()->GetActorTransform();

		Stage->Person(1).GetBody()->SetActorLocation(Way.TransformPositionNoScale(FVector(-40.0f, 150.0f, -38.0f)));
		Stage->Person(2).GetBody()->SetActorLocation(Way.TransformPositionNoScale(FVector(-130.0f, 0.0f, -38.0f)));
	});

	Stage->Until(TEXT("the door is open"), 5.0, [Door]() { return Door()->GetOpen() >= 1.0f; });
	Stage->Wait(1.0);

	Stage->Do([this, Stage, Door]()
	{
		const FVector Local = Door()->GetActorTransform().InverseTransformPositionNoScale(Stage->Person(1).GetBody()->GetActorLocation());

		AddInfo(FString::Printf(TEXT("The ally ended at %s from the door"), *Local.ToString()));

		const float Radius = CastChecked<ACharacter>(Stage->Person(1).GetOwner())->GetCapsuleComponent()->GetScaledCapsuleRadius();

		// The leaf's inner face is 32 cm in from the middle of the wall.
		TestTrue(TEXT("Out of the leaf's way, into the room"), Local.X <= -31.0f - Radius);
		TestTrue(TEXT("Still inside the wall"), Local.X > -160.0f);
	});

	return true;
}

#endif
