// Copyright Xyzto Works

#include "Misc/AutomationTest.h"

#include "Night/NightConfig.h"
#include "Night/NightRules.h"
#include "Weapons/WeaponDefinition.h"
#include "Weapons/WeaponRules.h"

#if WITH_DEV_AUTOMATION_TESTS

constexpr EAutomationTestFlags NightRulesFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightDamageTest, "Nevergone.Night.Rules.Damage", NightRulesFlags)

bool FNightDamageTest::RunTest(const FString& Parameters)
{
	FWeaponSpec Weapon;

	Weapon.Damage = 30.0f;
	Weapon.HeadMultiplier = 3.0f;
	Weapon.BruteMultiplier = 0.5f;
	Weapon.FalloffStart = 1000.0f;
	Weapon.Range = 3000.0f;

	const float Body = NightRules::ShotDamage(Weapon, ENightZombieType::Common, 500.0f, false);

	TestEqual(TEXT("Body shot"), Body, 30.0f);
	TestEqual(TEXT("Head shot"), NightRules::ShotDamage(Weapon, ENightZombieType::Common, 500.0f, true), 90.0f);
	TestEqual(TEXT("Brute's hide"), NightRules::ShotDamage(Weapon, ENightZombieType::Brute, 500.0f, false), 15.0f);
	TestTrue(TEXT("Weaker from afar"), NightRules::ShotDamage(Weapon, ENightZombieType::Common, 2500.0f, false) < Body);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightProgressTest, "Nevergone.Night.Rules.WalkingIsNotGettingThere", NightRulesFlags)

bool FNightProgressTest::RunTest(const FString& Parameters)
{
	constexpr uint32 One = 1;
	constexpr uint32 Other = 2;

	FNightProgress Straight;

	for (int32 Index = 0; Index < 100; ++Index)
	{
		Straight.Walk(One, 2000.0f - Index * 20.0f, 70.0f, 12.0f, 0.1f);
	}

	TestTrue(TEXT("Walking there is getting there"), Straight.Idle < 0.5f);

	// Two metres towards one, two metres back towards the other.
	FNightProgress Torn;

	for (int32 Index = 0; Index < 100; ++Index)
	{
		const float Off = FMath::Abs((Index % 20) - 10) * 20.0f;

		Torn.Walk(Index / 10 % 2 ? One : Other, 1000.0f + (Index / 10 % 2 ? -Off : Off), 70.0f, 12.0f, 0.1f);
	}

	TestTrue(FString::Printf(TEXT("Between two targets it is not: %.1f s"), Torn.Idle), Torn.Idle > 7.0f);

	// Nor when the way is measured anew at each change: the next target being
	// farther than the last is not that target walking away.
	FNightProgress Measured;

	for (int32 Index = 0; Index < 100; ++Index)
	{
		const float Off = FMath::Abs((Index % 20) - 10) * 20.0f;
		const bool bOne = Index / 10 % 2 != 0;

		if (Index % 10 == 0)
		{
			Measured.Shift(bOne ? One : Other, 400.0f);
		}

		Measured.Walk(bOne ? One : Other, 1000.0f + (bOne ? -Off : Off), 70.0f, 12.0f, 0.1f);
	}

	TestTrue(FString::Printf(TEXT("Nor with the way measured anew: %.1f s"), Measured.Idle), Measured.Idle > 7.0f);

	// The one it is after runs as fast as it does.
	FNightProgress Chase;

	for (int32 Index = 0; Index < 100; ++Index)
	{
		Chase.Shift(One, 30.0f);
		Chase.Walk(One, 500.0f, 70.0f, 12.0f, 0.1f);
	}

	TestTrue(TEXT("Nor is a chase being stuck"), Chase.Idle < 0.5f);

	Chase.Wait(3.0f);

	TestTrue(TEXT("Having no way is"), Chase.Idle >= 3.0f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightTargetRulesTest, "Nevergone.Night.Rules.BarrierChoice", NightRulesFlags)

bool FNightTargetRulesTest::RunTest(const FString& Parameters)
{
	auto Option = [](float Distance, bool bStanding, int32 Attackers, bool bManned)
	{
		FNightBarrierOption Out;

		Out.Distance = Distance;
		Out.bStanding = bStanding;
		Out.Attackers = Attackers;
		Out.bManned = bManned;

		return Out;
	};

	TestEqual(TEXT("The nearest stretch"), NightRules::PickPerimeter({ Option(900, true, 0, false), Option(400, true, 0, false), Option(700, true, 0, false) }, 6), 1);
	TestEqual(TEXT("A crowded one is left for another"), NightRules::PickPerimeter({ Option(400, true, 6, false), Option(700, true, 0, false) }, 6), 1);

	const TArray<FNightBarrierOption> Posts = { Option(400, true, 0, false), Option(600, true, 0, true) };

	TestEqual(TEXT("Common goes to the nearest post"), NightRules::PickPost(Posts, ENightZombieType::Common, 6), 0);
	TestEqual(TEXT("Leaper goes to somebody"), NightRules::PickPost(Posts, ENightZombieType::Leaper, 6), 1);

	const TArray<FNightBarrierOption> Shared = { { 100.0f, true, 2 }, { 900.0f, true, 1 }, { 500.0f, true, 1 }, { 50.0f, false, 0 } };

	TestEqual(TEXT("Who insists goes to the post with the fewest, the nearest of two alike"), NightRules::PickLeastPressed(Shared), 2);
	TestEqual(TEXT("And to none when none stands"), NightRules::PickLeastPressed(MakeArrayView(&Shared[3], 1)), int32(INDEX_NONE));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightGrabRulesTest, "Nevergone.Night.Rules.GrabAndExposure", NightRulesFlags)

bool FNightGrabRulesTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Unlucky"), NightRules::UnansweredGrab(0.1f, 0.3f), ENightGrabEnd::Killed);
	TestEqual(TEXT("Bitten"), NightRules::UnansweredGrab(0.9f, 0.3f), ENightGrabEnd::Bitten);

	using enum ENightZone;

	TestFalse(TEXT("Everything standing, nobody gets in"), NightRules::IsOpen(Outside, Interior, false, false));
	TestFalse(TEXT("The perimeter down opens only the yard"), NightRules::IsOpen(Outside, Interior, true, false));
	TestTrue(TEXT("The yard, then"), NightRules::IsOpen(Outside, Yard, true, false));
	TestFalse(TEXT("A post down is no use from outside"), NightRules::IsOpen(Outside, Interior, false, true));
	TestTrue(TEXT("One of each opens the way in"), NightRules::IsOpen(Outside, Interior, true, true));
	TestTrue(TEXT("From the yard, one post"), NightRules::IsOpen(Yard, Interior, false, true));
	TestTrue(TEXT("Somebody out there is always in reach"), NightRules::IsOpen(Yard, Yard, false, false));
	TestTrue(TEXT("Whoever is in stays in"), NightRules::IsOpen(Interior, Interior, false, false));

	TestEqual(TEXT("Beside the charge"), NightRules::BlastAt(199.0f, false, 200.0f, 500.0f), ENightBlast::Killed);
	TestEqual(TEXT("Farther"), NightRules::BlastAt(201.0f, false, 200.0f, 500.0f), ENightBlast::Down);
	TestEqual(TEXT("Out of it"), NightRules::BlastAt(501.0f, false, 200.0f, 500.0f), ENightBlast::None);
	TestEqual(TEXT("Behind a wall"), NightRules::BlastAt(50.0f, true, 200.0f, 500.0f), ENightBlast::None);

	TestFalse(TEXT("Not before the time"), NightRules::MayTurn(false, 0.2f, 0.5f, 2));
	TestTrue(TEXT("When it comes, with another standing"), NightRules::MayTurn(false, 0.5f, 0.5f, 1));
	TestFalse(TEXT("The last one waits"), NightRules::MayTurn(false, 1.0f, 0.5f, 0));
	TestTrue(TEXT("What began goes on"), NightRules::MayTurn(true, 0.5f, 0.5f, 0));

	TestFalse(TEXT("Two alike: it stays with the first"), NightRules::ShouldChangePrey(1000.0f, 900.0f));
	TestTrue(TEXT("Much nearer: it changes"), NightRules::ShouldChangePrey(1000.0f, 400.0f));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightPatrolRulesTest, "Nevergone.Night.Rules.PatrolAndBlow", NightRulesFlags)

bool FNightPatrolRulesTest::RunTest(const FString& Parameters)
{
	const auto Pick = [](TArray<float> Pressure, int32 Current, float Seconds) { return NightRules::PickPatrol(Pressure, Current, Seconds, 6.0f, 1.6f); };

	TestEqual(TEXT("Starts where it is worst"), Pick({ 1.0f, 5.0f, 2.0f }, INDEX_NONE, 0.0f), 1);
	TestEqual(TEXT("Not before its time"), Pick({ 1.0f, 9.0f }, 0, 3.0f), 0);
	TestEqual(TEXT("Then where it is worse"), Pick({ 1.0f, 9.0f }, 0, 7.0f), 1);
	TestEqual(TEXT("No posts, nowhere"), Pick({}, INDEX_NONE, 0.0f), INDEX_NONE);

	// Two alike, each a little worse in its turn: it stays at the first.
	int32 At = 0, Moves = 0;

	for (int32 Second = 0; Second < 60; ++Second)
	{
		const int32 To = Pick({ 6.0f + (Second % 2) * 2.0f, 6.0f + (Second % 3) * 1.5f }, At, 7.0f);

		Moves += To != At ? 1 : 0;
		At = To;
	}

	TestEqual(TEXT("Never back and forth between two alike"), Moves, 0);

	const auto Under = [](const FVector& Point) { return NightRules::IsUnderBlow(FVector::ZeroVector, FVector::ForwardVector, Point, 200.0f, 55.0f); };

	TestTrue(TEXT("In front of it"), Under(FVector(150.0f, 30.0f, 0.0f)));
	TestFalse(TEXT("Out of reach"), Under(FVector(240.0f, 0.0f, 0.0f)));
	TestFalse(TEXT("Beside it"), Under(FVector(10.0f, 150.0f, 0.0f)));
	TestFalse(TEXT("Behind it"), Under(FVector(-100.0f, 0.0f, 0.0f)));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightSpotRulesTest, "Nevergone.Night.Rules.AllySpots", NightRulesFlags)

bool FNightSpotRulesTest::RunTest(const FString& Parameters)
{
	FNightSpot Good;

	Good.bClearLine = true;

	FNightSpot Blind = Good;
	FNightSpot InTheWay = Good;
	FNightSpot AtHand = Good;
	FNightSpot Shared = Good;
	FNightSpot Far = Good;

	Blind.bClearLine = false;
	InTheWay.bInTheWay = true;
	AtHand.Threat = 100.0f;
	Shared.Company = 40.0f;
	Far.Walk = 300.0f;

	for (const FNightSpot& Worse : { Blind, InTheWay, AtHand, Shared, Far })
	{
		TestTrue(TEXT("Seeing, safe, alone and near is best"), NightRules::SpotScore(Good) > NightRules::SpotScore(Worse));
	}

	TestTrue(TEXT("Seeing matters more than the walk"), NightRules::SpotScore(Far) > NightRules::SpotScore(Blind));

	TestFalse(TEXT("Not before its time"), NightRules::ShouldChangeSpot(0.0f, 100.0f, 1.0f, 3.0f, 25.0f, false));
	TestFalse(TEXT("Not for a little better"), NightRules::ShouldChangeSpot(80.0f, 100.0f, 5.0f, 3.0f, 25.0f, false));
	TestTrue(TEXT("For a clearly better one"), NightRules::ShouldChangeSpot(60.0f, 100.0f, 5.0f, 3.0f, 25.0f, false));
	TestTrue(TEXT("In danger at once, for anything better"), NightRules::ShouldChangeSpot(80.0f, 100.0f, 0.1f, 3.0f, 25.0f, true));
	TestFalse(TEXT("And never for a worse one"), NightRules::ShouldChangeSpot(100.0f, 80.0f, 9.0f, 3.0f, 25.0f, true));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightWaveRulesTest, "Nevergone.Night.Rules.WavesSkyAndLoading", NightRulesFlags)

bool FNightWaveRulesTest::RunTest(const FString& Parameters)
{
	const UNightConfig* Config = GetDefault<UNightConfig>();

	FRandomStream Random(3);

	int32 Before = 0;
	float SpecialBefore = 0.0f;

	for (int32 Night = 1; Night <= 12; ++Night)
	{
		const TArray<FNightWave> Waves = NightRules::PlanNight(Config->Growth, Night);

		const FString Which = FString::Printf(TEXT("Night %d: "), Night);

		int32 Total = 0;
		int32 Brutes = 0;
		int32 Leapers = 0;
		int32 Peak = 0;
		int32 PeakAt = 0;
		int32 Sides = 0;

		for (int32 Index = 0; Index < Waves.Num(); ++Index)
		{
			const FNightWave& Wave = Waves[Index];

			TestEqual(Which + TEXT("a wave has all its zombies"), NightRules::BuildWave(Wave, Random).Num(), Wave.Total());
			TestTrue(Which + TEXT("no wave is empty"), Wave.Total() > 0 && Wave.Common >= 0 && Wave.Brute >= 0 && Wave.Leaper >= 0);

			TestTrue(Which + TEXT("pairs from the third night on, whenever there are two"), (Wave.LeaperPairs > 0) == (Night >= 3 && Wave.Leaper >= 2));

			Total += Wave.Total();
			Brutes += Wave.Brute;
			Leapers += Wave.Leaper;
			Sides = FMath::Max(Sides, Wave.Sides);

			if (Wave.Total() > Peak)
			{
				Peak = Wave.Total();
				PeakAt = Index;
			}
		}

		AddInfo(FString::Printf(TEXT("%s%d zombies in %d waves, %d brutes, %d leapers, %d sides"), *Which, Total, Waves.Num(), Brutes, Leapers, Sides));

		const float Leaping[] = { 0.04f, 0.05f, 0.10f, 0.13f, 0.16f, 0.18f, 0.20f };

		TestEqual(Which + TEXT("the leapers it should have"), float(Leapers) / Total, Leaping[FMath::Min(Night, 7) - 1], 0.01f);

		// Up to the sixth there are more each night. From there on a night takes
		// all it may, and what grows is how many of them are special.
		const float Special = float(Brutes + Leapers) / Total;

		TestTrue(Which + TEXT("more than the one before"), Night > 6 || Total > Before);
		TestTrue(Which + TEXT("more of the special ones"), Night <= 6 || Special > SpecialBefore || Special > 0.39f);

		float Minutes = 0.0f;
		for (const FNightWave& Wave : Waves) { Minutes += Wave.Total() * Wave.SpawnInterval / 60.0f; }

		TestTrue(FString::Printf(TEXT("%sall out in time for nine minutes (%.1f)"), *Which, Minutes), Minutes < 9.0f);

		SpecialBefore = Special;
		TestTrue(Which + TEXT("it grows before it thins out"), PeakAt == Waves.Num() - 2);
		TestTrue(Which + TEXT("the last ones are few"), Waves.Last().Total() < Peak / 2);
		TestTrue(Which + TEXT("never more than four sides"), Sides >= 1 && Sides <= 4);
		TestFalse(Which + TEXT("not every kind on the first"), Night == 1 && Brutes > 0 && Leapers > 0);
		TestTrue(Which + TEXT("every kind from the second on"), Night == 1 || (Brutes > 0 && Leapers > 0));
		TestTrue(Which + TEXT("it tightens until the worst of it"), Waves[Waves.Num() - 2].SpawnInterval < Waves[0].SpawnInterval);

		int32 Light = 0;

		for (const FNightWave& Wave : NightRules::PlanNight(Config->Growth, Night, 0.5f))
		{
			Light += Wave.Total();
		}

		TestEqual(Which + TEXT("half a horde is half"), Light, FMath::RoundToInt(Total * 0.5f));

		Before = Total;
	}

	const auto PrepOf = [Config](int32 Night) { const FNightPrep* Prep = NightRules::FindPrep(Config->GoodPreps, Night); return Prep ? Prep->Night : 0; };

	TestTrue(TEXT("What a good campaign has: from the sixth night on, and the last one after that"), PrepOf(5) == 0 && PrepOf(6) == 6 && PrepOf(8) == 8 && PrepOf(20) == 8);

	FNightWave Paired;

	Paired.Common = 20;
	Paired.Leaper = 2;
	Paired.LeaperPairs = 1;

	for (int32 Round = 0; Round < 20; ++Round)
	{
		const TArray<ENightZombieType> Queue = NightRules::BuildWave(Paired, Random);
		const int32 First = Queue.Find(ENightZombieType::Leaper);

		TestTrue(TEXT("The two of a pair one after the other"), Queue[First + 1] == ENightZombieType::Leaper);
		TestTrue(TEXT("In the middle of the wave"), First >= 5 && First <= 15);
	}

	TestEqual(TEXT("Dark at the start"), NightRules::DawnAlpha(0.0f), 0.0f);
	TestEqual(TEXT("Day at the end"), NightRules::DawnAlpha(1.0f), 1.0f);
	TestTrue(TEXT("Lighter as they die"), NightRules::DawnAlpha(0.7f) > NightRules::DawnAlpha(0.3f));

	FWeaponSpec Shotgun;

	Shotgun.Magazine = 5;
	Shotgun.bInfiniteAmmo = false;

	TestEqual(TEXT("Loads what is missing"), WeaponRules::RoundsToLoad(Shotgun, 2, 40), 3);
	TestEqual(TEXT("Never more than the depot has"), WeaponRules::RoundsToLoad(Shotgun, 0, 2), 2);

	TestEqual(TEXT("A box for every five shells"), WeaponRules::CountBoxes(40, 5), 8);
	TestEqual(TEXT("And one for what is left of five"), WeaponRules::CountBoxes(1, 5), 1);
	TestEqual(TEXT("None with none"), WeaponRules::CountBoxes(0, 5), 0);

	TestEqual(TEXT("The pump is home when the shot leaves"), WeaponRules::PumpTravel(0.0f), 0.0f);
	TestEqual(TEXT("It goes all the way back"), WeaponRules::PumpTravel(WeaponRules::PumpBack), 1.0f);
	TestEqual(TEXT("And is home before the next shot"), WeaponRules::PumpTravel(0.9f), 0.0f);
	TestEqual(TEXT("And stays there"), WeaponRules::PumpTravel(50.0f), 0.0f);

	TestEqual(TEXT("The slide starts at home"), WeaponRules::SlideTravel(0.0f), 0.0f);
	TestEqual(TEXT("It goes all the way back"), WeaponRules::SlideTravel(WeaponRules::SlideBack), 1.0f);
	TestEqual(TEXT("And is home before the next shot"), WeaponRules::SlideTravel(0.9f), 0.0f);

	TestEqual(TEXT("The magazine starts in the grip"), WeaponRules::MagazineTravel(0.0f), 0.0f);
	TestEqual(TEXT("It is all out half way through"), WeaponRules::MagazineTravel(0.5f), 1.0f);
	TestEqual(TEXT("And in again before the reload is done"), WeaponRules::MagazineTravel(0.95f), 0.0f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNightTurretHeatTest, "Nevergone.Night.Rules.FixedGunHeat", NightRulesFlags)

bool FNightTurretHeatTest::RunTest(const FString& Parameters)
{
	const UNightConfig* Config = UNightConfig::DefaultAsset().LoadSynchronous();

	const float Interval = 1.0f / Config->FixedGun->Spec.ShotsPerSecond;

	// The trigger held down for ten seconds.
	auto ShotsInTen = [Interval](float FrameRate)
	{
		FWeaponCadence Cadence;

		int32 Shots = 0;

		for (int32 Index = 0; Index < FMath::RoundToInt(FrameRate * 10.0f); ++Index)
		{
			for (Cadence.Advance(1.0f / FrameRate, true); Cadence.IsReady(); Cadence.Fired(Interval))
			{
				++Shots;
			}
		}

		return Shots;
	};

	// And until the gun stops.
	auto SecondsToOverheat = [Config, Interval](const FNightProfileSpec& Profile, float FrameRate)
	{
		const float Frame = 1.0f / FrameRate;

		FWeaponCadence Cadence;

		float Heat = 0.0f;
		float Since = Interval;

		for (int32 Index = 0; Index < 100000; ++Index)
		{
			Heat = FMath::Max(0.0f, Heat - Config->TurretCoolPerSecond * Frame);

			Since += Frame;

			for (Cadence.Advance(Frame, true); Cadence.IsReady(); Cadence.Fired(Interval))
			{
				Heat += NightRules::TurretShotHeat(Config->TurretHeatPerShot, Config->TurretCoolPerSecond, Index == 0 ? Interval : Since, Profile.TurretHeatClimb);

				Since = 0.0f;
			}

			if (Heat >= 1.0f)
			{
				return Index * Frame;
			}
		}

		return -1.0f;
	};

	const float Wanted = 10.0f * Config->FixedGun->Spec.ShotsPerSecond;
	const float Reference = SecondsToOverheat(Config->Strength, 144.0f);

	FWeaponCadence LetGo;

	LetGo.Fired(0.1f);
	LetGo.Advance(5.0f, false);
	LetGo.Fired(Interval);

	TestFalse(TEXT("Nothing is saved up while the trigger is up"), LetGo.IsReady());

	for (const float FrameRate : { 30.0f, 60.0f, 144.0f })
	{
		const int32 Shots = ShotsInTen(FrameRate);

		TestTrue(FString::Printf(TEXT("At %.0f fps it fires %d shots in 10 s"), FrameRate, Shots), FMath::Abs(Shots - Wanted) <= Wanted * 0.05f);
		TestTrue(TEXT("And takes as long to overheat as at any other"), FMath::Abs(SecondsToOverheat(Config->Strength, FrameRate) - Reference) <= Reference * 0.05f);

		const float Marcus = SecondsToOverheat(Config->Strength, FrameRate);
		const float Nolan = SecondsToOverheat(Config->Dexterity, FrameRate);
		const float Elias = SecondsToOverheat(Config->Skill, FrameRate);

		AddInfo(FString::Printf(TEXT("At %.0f fps: Marcus %.1f s, Nolan %.1f s, Elias %.1f s"), FrameRate, Marcus, Nolan, Elias));

		TestTrue(TEXT("It overheats with everybody"), Marcus > 0.0f && Nolan > 0.0f && Elias > 0.0f);
		TestTrue(TEXT("The skilled one takes about twice as long"), Elias > Marcus * 1.8f && Elias < Marcus * 2.2f && Elias > Nolan * 1.8f);
	}

	return true;
}

#endif
