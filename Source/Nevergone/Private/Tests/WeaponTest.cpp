// Copyright Xyzto Works

#include "Tests/NightTestStage.h"

#include "Cycle/CycleConfig.h"
#include "Cycle/CycleNightLink.h"
#include "Cycle/CycleRules.h"
#include "Cycle/CycleSaveGame.h"
#include "Cycle/CycleSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Weapons/WeaponDefinition.h"
#include "Weapons/WeaponRules.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace NevergoneWeapons
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	const FName Shotgun(TEXT("Shotgun"));

	const FName Darts(TEXT("Darts"));
}

// ---------------------------------------------------------------------------
// Every definition is whole
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWeaponDefinitionsTest, "Nevergone.Weapon.DefinitionsAreWhole", NevergoneWeapons::Flags)

bool FWeaponDefinitionsTest::RunTest(const FString&)
{
	const UNightConfig* Config = UNightConfig::DefaultAsset().LoadSynchronous();

	if (!TestNotNull(TEXT("The night's config"), Config) || !TestNotNull(TEXT("The sidearm"), Config->Sidearm.Get()) || !TestNotNull(TEXT("The fixed gun"), Config->FixedGun.Get()))
	{
		return false;
	}

	TestTrue(TEXT("The sidearm goes out by day, and never runs dry"), Config->Sidearm->bByDay && Config->Sidearm->bByNight && Config->Sidearm->Spec.bInfiniteAmmo);
	TestTrue(TEXT("The fixed gun stays at its post"), Config->FixedGun->bAtPost && !Config->FixedGun->bByNight && !Config->FixedGun->bByDay);
	TestNotNull(TEXT("What a night starts with is there"), Config->FindWeapon(Config->StartWeapon));
	TestNull(TEXT("None is no weapon"), Config->FindWeapon(NAME_None));

	TSet<FName> Ids;

	for (const UWeaponDefinition* Each : Config->Weapons)
	{
		const FString Name = GetNameSafe(Each);

		if (!TestNotNull(Name, Each))
		{
			continue;
		}

		TestFalse(Name + TEXT(": a name of its own"), Each->Id.IsNone() || Ids.Contains(Each->Id));

		Ids.Add(Each->Id);

		TestTrue(Name + TEXT(": fires and is heard"), Each->Spec.ShotsPerSecond > 0.0f && Each->FireSound && Each->Case);

		if (Each->bAtPost)
		{
			continue;
		}

		TestTrue(Name + TEXT(": loads, and out of something"), Each->Spec.Magazine > 0 && Each->Spec.bInfiniteAmmo == Each->Ammo.IsNone());
		TestTrue(Name + TEXT(": every animation"), Each->Hold && Each->Aim && Each->Fire && Each->Reload && Each->ReloadSound);
		TestTrue(Name + TEXT(": a body with its sockets"), Each->Body && Each->Body->FindSocket(TEXT("Muzzle")) && Each->Body->FindSocket(TEXT("Eject")));

		for (const FWeaponPart& Part : Each->Parts)
		{
			TestNotNull(Name + TEXT(": every part"), Part.Mesh.Get());
			TestTrue(Name + TEXT(": the socket of every part"), Part.Socket.IsNone() || (Each->Body && Each->Body->FindSocket(Part.Socket)));
		}
	}

	return true;
}

// The three there were before they were data fire as they did.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWeaponSameTest, "Nevergone.Weapon.TheOldOnesAreTheSame", NevergoneWeapons::Flags)

bool FWeaponSameTest::RunTest(const FString&)
{
	const UNightConfig* Config = UNightConfig::DefaultAsset().LoadSynchronous();

	const auto Is = [this, Config](const TCHAR* Id, const FWeaponSpec& Was)
	{
		const UWeaponDefinition* Weapon = Config->FindWeapon(Id);

		if (TestNotNull(Id, Weapon))
		{
			for (TFieldIterator<FProperty> It(FWeaponSpec::StaticStruct()); It; ++It)
			{
				TestTrue(FString::Printf(TEXT("%s: %s"), Id, *It->GetName()), It->Identical_InContainer(&Was, &Weapon->Spec));
			}
		}
	};

	FWeaponSpec Pistol;
	Pistol.HeadMultiplier = 4.0f;
	Pistol.BruteMultiplier = 0.45f;
	Is(TEXT("Pistol"), Pistol);

	FWeaponSpec Shotgun;
	Shotgun.Damage = 28.0f;
	Shotgun.Pellets = 9;
	Shotgun.HeadMultiplier = 1.6f;
	Shotgun.HipSpread = 4.2f;
	Shotgun.AimSpread = 2.8f;
	Shotgun.ShotsPerSecond = 1.1f;
	Shotgun.Magazine = 5;
	Shotgun.ReloadSeconds = 2.8f;
	Shotgun.Recoil = 2.6f;
	Shotgun.Range = 2600.0f;
	Shotgun.FalloffStart = 800.0f;
	Shotgun.Push = 110.0f;
	Shotgun.MaxTargets = 3;
	Shotgun.bInfiniteAmmo = false;
	Is(TEXT("Shotgun"), Shotgun);

	FWeaponSpec Fixed;
	Fixed.Damage = 30.0f;
	Fixed.HeadMultiplier = 1.8f;
	Fixed.HipSpread = 1.7f;
	Fixed.AimSpread = 1.2f;
	Fixed.ShotsPerSecond = 9.0f;
	Fixed.Magazine = 0;
	Fixed.Recoil = 0.12f;
	Fixed.FalloffStart = 4000.0f;
	Fixed.Push = 25.0f;
	Fixed.MaxTargets = 2;
	Fixed.bAutomatic = true;
	Fixed.bInfiniteAmmo = false;
	Is(TEXT("FixedGun"), Fixed);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWeaponWorthTest, "Nevergone.Weapon.WhenOthersChangeToIt", NevergoneWeapons::Flags)

bool FWeaponWorthTest::RunTest(const FString&)
{
	FWeaponTactics Near;
	Near.BruteTo = 900.0f;
	Near.Crowd = 4;
	Near.CrowdRange = 420.0f;

	TestTrue(TEXT("A Brute this near"), WeaponRules::IsWorthIt(Near, true, false, 800.0f, 1));
	TestFalse(TEXT("Not further"), WeaponRules::IsWorthIt(Near, true, false, 1000.0f, 1));
	TestTrue(TEXT("Four upon them"), WeaponRules::IsWorthIt(Near, false, false, 300.0f, 4));
	TestFalse(TEXT("Not three"), WeaponRules::IsWorthIt(Near, false, false, 300.0f, 3));
	TestFalse(TEXT("Nor for one that is far"), WeaponRules::IsWorthIt(Near, false, false, 600.0f, 4));

	FWeaponTactics Far;
	Far.BruteFrom = 1200.0f;
	Far.BruteTo = 6000.0f;
	Far.LeaperFrom = 900.0f;
	Far.LeaperTo = 6000.0f;

	TestTrue(TEXT("From afar"), WeaponRules::IsWorthIt(Far, true, false, 2000.0f, 9) && WeaponRules::IsWorthIt(Far, false, true, 2000.0f, 9));
	TestFalse(TEXT("And not at hand"), WeaponRules::IsWorthIt(Far, true, false, 500.0f, 9) || WeaponRules::IsWorthIt(Far, false, true, 500.0f, 9));

	TestFalse(TEXT("One with no tactics never"), WeaponRules::IsWorthIt(FWeaponTactics(), true, true, 100.0f, 20));

	return true;
}

// ---------------------------------------------------------------------------
// A new one enters by data alone
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWeaponNewTest, "Nevergone.Weapon.ANewOneIsOnlyData", NevergoneWeapons::Flags)

bool FWeaponNewTest::RunTest(const FString&)
{
	using namespace NevergoneWeapons;

	TSharedRef<FNightStage> Stage = FNightStage::Open(*this);

	TSharedRef<TStrongObjectPtr<UWeaponDefinition>> Made = MakeShared<TStrongObjectPtr<UWeaponDefinition>>();

	Stage->Do([Stage, Made]()
	{
		UNightConfig* Config = const_cast<UNightConfig*>(Stage->Mode().GetConfig());

		UWeaponDefinition* Gun = DuplicateObject(Config->FindWeapon(Shotgun), GetTransientPackage());

		Gun->Id = TEXT("DartGun");
		Gun->Ammo = Darts;
		Gun->Spec.Magazine = 3;
		Gun->Spec.Pellets = 1;
		Gun->Spec.Damage = 500.0f;
		Gun->Spec.ShotsPerSecond = 3.0f;
		Gun->Spec.ReloadSeconds = 0.5f;

		Made->Reset(Gun);
		Config->Weapons.Add(Gun);

		Stage->Mode().SetAlliesActive(false);
		Stage->Mode().SetDepot({ { Darts, 4 } }, 0, 0);
		Stage->Person(0).SetSecondWeapon(Gun->Id);
		Stage->Player().Input_Swap();
		Stage->Player().Input_Aim(true);

		Stage->Zombie = Stage->Mode().SpawnZombie(ENightZombieType::Common, Stage->Before(Stage->Post(0), 8.0f));
	});

	Stage->Until(TEXT("it loads from its own kind in the depot"), 4.0, [Stage]() { return Stage->Person(0).GetLoaded() == 3; });

	Stage->Do([this, Stage]()
	{
		TestEqual(TEXT("It is in the hand"), Stage->Person(0).GetWeapon()->Id, FName(TEXT("DartGun")));
		TestEqual(TEXT("The depot is a magazine shorter"), Stage->Mode().GetAmmo(Darts), 1);
	});

	Stage->Until(TEXT("it kills"), 20.0, [Stage]()
	{
		if (Stage->Zombie.IsValid() && Stage->Zombie->IsAlive())
		{
			Stage->LookAt(Stage->Zombie->GetChestLocation());
			Stage->Player().Input_Trigger(FMath::Fmod(Stage->World()->GetTimeSeconds(), 0.6) > 0.4);

			return false;
		}

		return true;
	});

	Stage->Do([this, Stage]()
	{
		Stage->Player().Input_Trigger(false);

		TestTrue(TEXT("And spends its rounds"), Stage->Person(0).GetLoaded() < 3 || Stage->Mode().GetAmmo(Darts) < 1);

		// Home, as of any other: the depot and what is loaded. In a night opened by
		// itself everybody has the same id, and is read as the same person.
		TestEqual(TEXT("The campaign gets back what is left of it"), CycleNightLink::ReadResult(Stage->Mode()).AmmoLeft.FindRef(Darts),
			Stage->Mode().GetAmmo(Darts) + Stage->Person(0).GetLoadedOf(Stage->Person(0).GetSecondWeapon()) * Stage->Mode().GetSetup().People.Num());
	});

	// Even when a step above failed.
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Made]()
	{
		if (UNightConfig* Config = UNightConfig::DefaultAsset().Get())
		{
			Config->Weapons.Remove(Made->Get());
		}

		return true;
	}));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWeaponListTest, "Nevergone.Weapon.TheGroupCountsEachKind", NevergoneWeapons::Flags)

bool FWeaponListTest::RunTest(const FString&)
{
	using namespace NevergoneWeapons;

	const FName DartGun(TEXT("DartGun"));

	FCycleNumbers Numbers;
	Numbers.Weapons.Add(DartGun);

	FCycleState State = CycleRules::NewCampaign(Numbers);

	State.Weapons.Add(DartGun, 1);

	const int32 First = State.Group[0].Id;
	const int32 Last = State.Group[2].Id;

	CycleRules::StartDay(State, Numbers);

	TestEqual(TEXT("Nobody has it"), CycleRules::CountFree(State, DartGun), 1);

	TestTrue(TEXT("The one with nothing takes what is free"), CycleRules::ChangeWeapon(State, Last) && State.Find(Last)->Weapon == DartGun);
	TestTrue(TEXT("The one with a shotgun has no other: to nothing"), CycleRules::ChangeWeapon(State, First) && State.Find(First)->Weapon.IsNone());
	TestTrue(TEXT("And back"), CycleRules::ChangeWeapon(State, First) && State.Find(First)->Weapon == Shotgun);
	TestTrue(TEXT("Past the last one: nothing"), CycleRules::ChangeWeapon(State, Last) && State.Find(Last)->Weapon.IsNone());

	return true;
}

// ---------------------------------------------------------------------------
// A campaign from before
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWeaponOldCampaignTest, "Nevergone.Weapon.AnOldCampaignOpens", NevergoneWeapons::Flags)

bool FWeaponOldCampaignTest::RunTest(const FString&)
{
	using namespace NevergoneWeapons;

	const FString Name = TEXT("Automation_Cycle_Old");

	UCycleSubsystem* Cycle = UCycleSubsystem::Get(AutomationCommon::GetAnyGameWorld());

	TArray<uint8> Bytes;

	// Written by the game as it was: day 3, three shotguns, two of them carried,
	// and a fourth on somebody who lies in the school.
	if (!TestNotNull(TEXT("A game running"), Cycle)
		|| !TestTrue(TEXT("The old file"), FFileHelper::LoadFileToArray(Bytes, *(FPaths::ProjectDir() / TEXT("Source/Nevergone/Private/Tests/Data/Campaign_v1.sav")))))
	{
		return false;
	}

	Cycle->SetSlots(Name);
	Cycle->DeleteAll();

	// A slot of this test's, whatever they are called, then the old bytes over it.
	Cycle->StartNew();
	Cycle->Leave();

	// The first slot has the plain name.
	TestTrue(TEXT("It is on the disk"), UGameplayStatics::SaveDataToSlot(Bytes, Name, 0));

	if (TestTrue(TEXT("It opens"), Cycle->Continue(0)))
	{
		const FCycleState& State = Cycle->GetState();

		TestEqual(TEXT("On its day"), State.Day, 3);
		TestEqual(TEXT("With its three shotguns"), State.Weapons.Get(Shotgun), 3);
		TestEqual(TEXT("Two people have one"), State.Group.FilterByPredicate([](const FCycleSurvivor& Each) { return Each.Weapon == Shotgun; }).Num(), 2);
		TestTrue(TEXT("The same two"), State.Group[0].Weapon == Shotgun && State.Group[1].Weapon == Shotgun);
		TestEqual(TEXT("One is free"), CycleRules::CountFree(State, Shotgun), 1);

		const FCycleBuilding* School = State.FindBuilding(TEXT("School"));

		TestTrue(TEXT("And one lies in the school"), School && School->Bodies.Num() == 1 && School->Bodies[0].Items.Get(Shotgun) == 1);

		// Saved again, it is one of today's.
		UCycleSaveGame* New = NewObject<UCycleSaveGame>();
		New->State = State;

		TArray<uint8> Again;
		UGameplayStatics::SaveGameToMemory(New, Again);

		const UCycleSaveGame* Saved = Cast<UCycleSaveGame>(UGameplayStatics::LoadGameFromMemory(Again));

		TestTrue(TEXT("In today's version, with the same in it"), Saved && Saved->Version == UCycleSaveGame::CurrentVersion && Saved->State == State);
	}

	Cycle->DeleteAll();

	return true;
}

#endif
