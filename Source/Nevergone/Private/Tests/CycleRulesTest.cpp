// Copyright Xyzto Works

#include "Misc/AutomationTest.h"

#include "Cycle/CycleRules.h"
#include "Cycle/CycleSaveGame.h"
#include "Night/NightConfig.h"

#include "Kismet/GameplayStatics.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags CycleFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	const FName Shotgun(TEXT("Shotgun"));

	FCycleNightResult QuietNight(const FCycleState& State)
	{
		FCycleNightResult Result;
		Result.AmmoLeft = { { CycleItems::Shells, State.Stock.Get(CycleItems::Shells) } };
		Result.MaterialLeft = State.Stock.Get(CycleItems::Material);
		Result.SafeguardsLeft = State.Stock.Get(CycleItems::Safeguard);
		Result.Barriers = State.Barriers;
		Result.Mounted = State.Mounted;

		for (const FCycleSurvivor& Each : State.Group)
		{
			if (Each.bSafeguard)
			{
				Result.Safeguarded.Add(Each.Id);
			}
		}

		return Result;
	}

	bool WasTold(const FCycleState& State, ECycleNote Note)
	{
		return State.Lines.ContainsByPredicate([Note](const FCycleLine& Line) { return Line.Note == Note; });
	}

	// A day where everybody rests, and its night.
	void PassDay(FCycleState& State, const FCycleNumbers& Numbers)
	{
		CycleRules::StartDay(State, Numbers);
		CycleRules::StartNight(State);
		CycleRules::ApplyNight(State, QuietNight(State), Numbers);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCycleStockTest, "Nevergone.Cycle.Rules.Stock", CycleFlags)

bool FCycleStockTest::RunTest(const FString&)
{
	const FName Pan(TEXT("Pan"));

	FCycleStock Stock;
	Stock.Add(Pan, 3, { 1, 2 });

	TestEqual(TEXT("Three"), Stock.Get(Pan), 3);

	const FCycleItem First = Stock.Take(Pan, 1);
	TestTrue(TEXT("The most worn goes first"), First.Wear == TArray<int32>({ 2 }));

	const FCycleItem Rest = Stock.Take(Pan, 5);
	TestEqual(TEXT("Only what there is"), Rest.Count, 2);
	TestTrue(TEXT("One worn, one new"), Rest.Wear == TArray<int32>({ 1 }));
	TestTrue(TEXT("Nothing is left behind"), Stock.Items.IsEmpty());

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCycleMorningTest, "Nevergone.Cycle.Rules.Morning", CycleFlags)

bool FCycleMorningTest::RunTest(const FString&)
{
	const FCycleNumbers Numbers;

	FCycleState State = CycleRules::NewCampaign(Numbers);

	TestEqual(TEXT("Three start"), State.Group.Num(), 3);

	const int32 A = State.Group[0].Id, B = State.Group[1].Id;

	TestFalse(TEXT("Nobody leaves without a place"), CycleRules::SetTask(State, A, ECycleTask::Leave, Numbers));
	TestFalse(TEXT("Nor to one that is not there"), CycleRules::Send(State, A, TEXT("Castle"), Numbers));
	TestTrue(TEXT("One leaves"), CycleRules::Send(State, A, TEXT("School"), Numbers));
	TestTrue(TEXT("And is who the player goes as"), State.FindLeaver() == State.Find(A));
	TestTrue(TEXT("Another goes there instead"), CycleRules::Send(State, B, TEXT("School"), Numbers));
	TestTrue(TEXT("The first is back"), State.Find(A)->Task == ECycleTask::Rest);
	TestTrue(TEXT("And the player goes as the other"), State.FindLeaver() == State.Find(B));
	TestFalse(TEXT("Never as somebody who stays"), CycleRules::Control(State, A, Numbers));
	TestFalse(TEXT("No vehicle yet"), CycleRules::SetTask(State, A, ECycleTask::Vehicle, Numbers));

	TestTrue(TEXT("Packs a safeguard"), CycleRules::Pack(State, CycleItems::Safeguard, Numbers));
	TestFalse(TEXT("Never the food"), CycleRules::Pack(State, CycleItems::Food, Numbers));
	TestEqual(TEXT("It left the depot"), State.Stock.Get(CycleItems::Safeguard), Numbers.StartSafeguards - 1);
	TestTrue(TEXT("And goes back"), CycleRules::Unpack(State, CycleItems::Safeguard));

	State.Stock.Add(TEXT("Bottle"), 20);
	for (int32 Index = 0; Index < 20; ++Index) { CycleRules::Pack(State, TEXT("Bottle"), Numbers); }
	TestEqual(TEXT("The backpack has a limit"), CycleRules::CountPacked(State), CycleRules::GetBackpackLimit(State, Numbers));

	FCycleState Alone = State;
	CycleRules::SetTask(Alone, B, ECycleTask::Rest, Numbers);
	CycleRules::StartDay(Alone, Numbers);
	TestTrue(TEXT("Nobody leaves: straight to the preparation"), Alone.Phase == ECyclePhase::Preparation);
	TestEqual(TEXT("And the backpack is emptied"), Alone.Stock.Get(TEXT("Bottle")), 20);

	CycleRules::StartDay(State, Numbers);
	TestTrue(TEXT("Somebody leaves"), State.Phase == ECyclePhase::Excursion);
	TestFalse(TEXT("No tasks change now"), CycleRules::SetTask(State, A, ECycleTask::Heal, Numbers));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCycleTasksTest, "Nevergone.Cycle.Rules.Tasks", CycleFlags)

bool FCycleTasksTest::RunTest(const FString&)
{
	const FCycleNumbers Numbers;

	const auto RepairWith = [&Numbers](int32 Strength)
	{
		FCycleState State = CycleRules::NewCampaign(Numbers);
		State.Group[0].Strength = Strength;
		State.Stock.Take(CycleItems::Material, State.Stock.Get(CycleItems::Material) - 2);
		State.Barriers = { { TEXT("Wall"), false, 0.0f }, { TEXT("Post"), true, 0.5f } };
		CycleRules::SetTask(State, State.Group[0].Id, ECycleTask::Repair, Numbers);
		CycleRules::StartDay(State, Numbers);
		return State;
	};

	const FCycleState Weak = RepairWith(1), Strong = RepairWith(5);

	TestEqual(TEXT("The post comes first"), Weak.Barriers[1].Integrity, 1.0f);
	TestTrue(TEXT("Strength repairs more"), Strong.Barriers[0].Integrity > Weak.Barriers[0].Integrity);
	TestEqual(TEXT("It costs material"), Weak.Stock.Get(CycleItems::Material), 0);

	// The same work by day and by night, by somebody of common strength.
	const auto SpendOn = [&Numbers](float Left)
	{
		FCycleState State = CycleRules::NewCampaign(Numbers);
		State.Group[0].Strength = 2;
		State.Barriers = { { TEXT("Post"), true, Left } };
		CycleRules::SetTask(State, State.Group[0].Id, ECycleTask::Repair, Numbers);
		CycleRules::StartDay(State, Numbers);
		return TPair<int32, float>(Numbers.StartMaterial - State.Stock.Get(CycleItems::Material), State.Barriers[0].Integrity);
	};

	const UNightConfig* Night = GetDefault<UNightConfig>();

	TestEqual(TEXT("A unit by night"), Night->RepairFraction, 0.34f);
	TestEqual(TEXT("By day it does twice as much"), Numbers.RepairShare, Night->RepairFraction * 2.0f);
	TestEqual(TEXT("Two thirds back for one unit, not two"), SpendOn(0.33f).Key, 1);
	TestEqual(TEXT("All of it"), SpendOn(0.33f).Value, 1.0f);
	TestTrue(TEXT("Half the night's price stands a fallen post up as well as by night"),
		Numbers.RepairShare >= Night->RaiseFraction && Night->RaiseMaterial == 2 && RepairWith(2).Barriers[0].Integrity >= Night->RaiseFraction);

	const auto HealWith = [&Numbers](int32 Intelligence, int32 Doses)
	{
		FCycleState State = CycleRules::NewCampaign(Numbers);
		State.Group[0].Intelligence = Intelligence;
		State.Stock.Take(CycleItems::Medicine, 99);
		State.Stock.Add(CycleItems::Medicine, Doses);
		CycleRules::Bite(State, State.Group[1].Id, Numbers);
		CycleRules::SetTask(State, State.Group[0].Id, ECycleTask::Heal, Numbers);
		CycleRules::StartDay(State, Numbers);
		return State;
	};

	const float Untreated = HealWith(2, 0).Group[1].DaysLeft;
	TestEqual(TEXT("A dose buys a day"), HealWith(2, 1).Group[1].DaysLeft, Untreated + 1.0f);
	TestTrue(TEXT("Intelligence buys more"), HealWith(4, 1).Group[1].DaysLeft > Untreated + 1.0f);
	TestTrue(TEXT("No medicine"), WasTold(HealWith(4, 0), ECycleNote::NoMedicine));

	FCycleState State = CycleRules::NewCampaign(Numbers);
	CycleRules::SetTask(State, State.Group[2].Id, ECycleTask::Research, Numbers);
	CycleRules::StartDay(State, Numbers);
	TestEqual(TEXT("Research by Intelligence"), State.Research, State.Group[2].Intelligence * Numbers.ResearchPerIntelligence);
	TestTrue(TEXT("The board is clear again"), State.Group[2].Task == ECycleTask::Rest);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCycleExcursionTest, "Nevergone.Cycle.Rules.Excursion", CycleFlags)

bool FCycleExcursionTest::RunTest(const FString&)
{
	const FCycleNumbers Numbers;

	const auto Out = [&Numbers]()
	{
		FCycleState State = CycleRules::NewCampaign(Numbers);
		CycleRules::Send(State, State.Group[0].Id, TEXT("School"), Numbers);
		CycleRules::Pack(State, CycleItems::Safeguard, Numbers);
		CycleRules::StartDay(State, Numbers);
		return State;
	};

	FCycleExcursionResult Result;
	Result.Brought.Add(CycleItems::Food, 3);
	Result.Brought.Add(CycleItems::Safeguard, 1);
	Result.Rescued.Add({ TEXT("Ana") });

	FCycleState Home = Out();
	TestTrue(TEXT("Comes home"), CycleRules::ApplyExcursion(Home, Result, Numbers));
	TestEqual(TEXT("With the food"), Home.Stock.Get(CycleItems::Food), Numbers.StartFood + 3);
	TestTrue(TEXT("Still wearing what was not used"), Home.Group[0].bSafeguard && Home.Stock.Get(CycleItems::Safeguard) == Numbers.StartSafeguards - 1);
	TestEqual(TEXT("Somebody joined"), Home.Group.Num(), 4);
	TestFalse(TEXT("With an id of their own"), Home.Group[3].Id == Home.Group[0].Id);
	TestTrue(TEXT("To the preparation"), Home.Phase == ECyclePhase::Preparation);
	TestFalse(TEXT("Never twice"), CycleRules::ApplyExcursion(Home, Result, Numbers));

	FCycleState Dead = Out();
	FCycleExcursionResult Death = Result;
	Death.bDied = true;
	CycleRules::ApplyExcursion(Dead, Death, Numbers);
	TestEqual(TEXT("Leaves the group"), Dead.Group.Num(), 2);
	TestEqual(TEXT("With everything collected"), Dead.Stock.Get(CycleItems::Food), Numbers.StartFood);
	TestEqual(TEXT("And everything taken"), Dead.Stock.Get(CycleItems::Safeguard), Numbers.StartSafeguards - 1);

	FCycleExcursionResult Bitten;
	Bitten.bBitten = true;
	FCycleState Ill = Out();
	CycleRules::ApplyExcursion(Ill, Bitten, Numbers);
	TestTrue(TEXT("Bitten: infected"), Ill.Group[0].bInfected);

	FCycleState Twice = Out();
	CycleRules::Bite(Twice, Twice.Group[0].Id, Numbers);
	const float Days = Twice.Group[0].DaysLeft;
	CycleRules::ApplyExcursion(Twice, Bitten, Numbers);
	TestEqual(TEXT("Bitten again: home all the same"), Twice.Group.Num(), 3);
	TestEqual(TEXT("With no more and no fewer days"), Twice.Group[0].DaysLeft, Days);

	FCycleState Full = Out();
	while (Full.Group.Num() < Numbers.GroupLimit) { Full.Group.AddDefaulted_GetRef().Id = Full.NextId++; }
	CycleRules::ApplyExcursion(Full, Result, Numbers);
	TestEqual(TEXT("No room"), Full.Group.Num(), Numbers.GroupLimit);
	TestTrue(TEXT("And it says so"), WasTold(Full, ECycleNote::GroupFull));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCyclePreparationTest, "Nevergone.Cycle.Rules.Preparation", CycleFlags)

bool FCyclePreparationTest::RunTest(const FString&)
{
	const FCycleNumbers Numbers;

	FCycleState State = CycleRules::NewCampaign(Numbers);
	CycleRules::StartDay(State, Numbers);

	const FName Point(TEXT("Trap_South"));

	TestTrue(TEXT("Mounts"), CycleRules::Mount(State, Point, ECycleMount::Trap, 12, Numbers));
	TestEqual(TEXT("For its price"), State.Stock.Get(CycleItems::Material), Numbers.StartMaterial - Numbers.TrapCost);
	TestFalse(TEXT("Once"), CycleRules::Mount(State, Point, ECycleMount::Trap, 12, Numbers));
	TestTrue(TEXT("Takes it down"), CycleRules::Unmount(State, Point, 12, Numbers));
	TestEqual(TEXT("Unused: the material is back"), State.Stock.Get(CycleItems::Material), Numbers.StartMaterial);

	const int32 Marcus = State.Group[0].Id, Nolan = State.Group[1].Id, Elias = State.Group[2].Id;

	TestFalse(TEXT("No third shotgun"), CycleRules::ChangeWeapon(State, Elias));
	TestTrue(TEXT("Marcus gives his"), CycleRules::ChangeWeapon(State, Marcus));
	TestTrue(TEXT("Elias takes it"), CycleRules::ChangeWeapon(State, Elias));

	CycleRules::SetPost(State, Marcus, TEXT("Gate"));
	CycleRules::SetPost(State, Nolan, TEXT("Dock"));
	CycleRules::SetPost(State, Marcus, TEXT("Dock"));
	TestTrue(TEXT("They trade places"), State.Find(Nolan)->Post == TEXT("Gate") && State.Find(Marcus)->Post == TEXT("Dock"));

	CycleRules::SetPost(State, Elias, NAME_None);
	TestTrue(TEXT("No post: on patrol"), State.Find(Elias)->bPatrol);

	CycleRules::SetPost(State, Elias, TEXT("Dock"));
	TestTrue(TEXT("And they trade that too"), State.Find(Marcus)->bPatrol && State.Find(Marcus)->Post.IsNone() && !State.Find(Elias)->bPatrol);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCycleSafeguardTest, "Nevergone.Cycle.Rules.SafeguardPerPerson", CycleFlags)

bool FCycleSafeguardTest::RunTest(const FString&)
{
	FCycleNumbers Numbers;
	Numbers.StartSafeguards = 2;

	FCycleState State = CycleRules::NewCampaign(Numbers);
	const int32 A = State.Group[0].Id, B = State.Group[1].Id, C = State.Group[2].Id;

	const auto Depot = [&State]() { return State.Stock.Get(CycleItems::Safeguard); };

	TestTrue(TEXT("Put on at the board"), CycleRules::ToggleSafeguard(State, A, Numbers) && State.Find(A)->bSafeguard);
	TestEqual(TEXT("Out of the depot"), Depot(), 1);

	CycleRules::Send(State, A, TEXT("School"), Numbers);

	TestTrue(TEXT("Going out, it is in the backpack"), !State.Find(A)->bSafeguard && State.Backpack.Get(CycleItems::Safeguard) == 1 && CycleRules::HasSafeguard(State, *State.Find(A)));

	CycleRules::Send(State, B, TEXT("Market"), Numbers);
	CycleRules::Control(State, B, Numbers);
	TestTrue(TEXT("Staying after all, it is on them again"), State.Find(A)->bSafeguard && State.Backpack.Get(CycleItems::Safeguard) == 0);

	CycleRules::Control(State, A, Numbers);
	TestTrue(TEXT("And can be left"), CycleRules::ToggleSafeguard(State, A, Numbers) && Depot() == 2);

	CycleRules::SetTask(State, A, ECycleTask::Rest, Numbers);
	CycleRules::StartDay(State, Numbers);

	CycleRules::ToggleSafeguard(State, A, Numbers);
	CycleRules::ToggleSafeguard(State, B, Numbers);

	TestFalse(TEXT("No third one"), CycleRules::ToggleSafeguard(State, C, Numbers));

	CycleRules::StartNight(State);

	TestFalse(TEXT("Not from a menu at night"), CycleRules::ToggleSafeguard(State, A, Numbers));

	// A breaks theirs, B dies wearing it.
	FCycleNightResult Night = QuietNight(State);
	Night.Safeguarded = { B };
	Night.Dead = { B };

	CycleRules::ApplyNight(State, Night, Numbers);

	TestFalse(TEXT("Broken"), State.Find(A)->bSafeguard);
	TestEqual(TEXT("The other is back in the depot"), Depot(), 1);

	const FCycleLine* Spent = State.Lines.FindByPredicate([](const FCycleLine& Line) { return Line.Note == ECycleNote::Spent && Line.Other == CycleItems::Safeguard.ToString(); });

	TestTrue(TEXT("One spent"), Spent && FMath::RoundToInt32(Spent->Amount) == 1);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCycleDawnTest, "Nevergone.Cycle.Rules.Dawn", CycleFlags)

bool FCycleDawnTest::RunTest(const FString&)
{
	const FCycleNumbers Numbers;

	FCycleState State = CycleRules::NewCampaign(Numbers);
	const int32 First = State.Group[0].Id;

	CycleRules::StartDay(State, Numbers);
	CycleRules::StartNight(State);

	FCycleNightResult Night = QuietNight(State);
	Night.Bitten = { First };
	Night.AmmoLeft = { { CycleItems::Shells, 7 } };
	Night.Barriers = { { TEXT("Wall"), false, 0.0f } };
	CycleRules::ApplyNight(State, Night, Numbers);

	TestEqual(TEXT("The next day"), State.Day, 2);
	TestEqual(TEXT("Everybody ate"), State.Stock.Get(CycleItems::Food), Numbers.StartFood - 3);
	TestEqual(TEXT("The shells fired are gone"), State.Stock.Get(CycleItems::Shells), 7);
	TestEqual(TEXT("The wall stays down"), State.Barriers[0].Integrity, 0.0f);

	const float Days = State.Find(First)->DaysLeft;
	const int32 More = State.Find(First)->Resistance / Numbers.InfectionResistance;

	TestTrue(TEXT("A bite of tonight counts from tomorrow"), Days >= Numbers.InfectionDaysLeast + More && Days <= Numbers.InfectionDaysMost + More);

	// The infection wins in the last of its days, and hurts the same until then.
	int32 Nights = 0;
	State.Stock.Add(CycleItems::Food, 100);

	const float Ill = CycleRules::GetPace(*State.Find(First), Numbers);
	TestTrue(TEXT("Slower"), Ill < 1.0f);

	while (!CycleRules::TurnsTonight(*State.Find(First)) && Nights < 10)
	{
		TestEqual(TEXT("Never telling how long is left"), CycleRules::GetPace(*State.Find(First), Numbers), Ill);
		PassDay(State, Numbers);
		++Nights;
	}

	TestEqual(TEXT("As many nights as were drawn"), Nights + 1, FMath::RoundToInt32(Days));

	// Hunger.
	FCycleState Hungry = CycleRules::NewCampaign(Numbers);
	Hungry.Stock.Take(CycleItems::Food, 100);
	Hungry.Stock.Add(CycleItems::Food, 1);
	Hungry.Group[2].Hunger = 1;

	PassDay(Hungry, Numbers);
	TestEqual(TEXT("The hungriest eats"), Hungry.Group[2].Hunger, 0);
	TestEqual(TEXT("The others do not"), Hungry.Group[0].Hunger, 1);

	for (int32 Day = 0; Day < Numbers.StarvationDays - 1; ++Day) { PassDay(Hungry, Numbers); }
	TestTrue(TEXT("Four days without food kill, but not whoever resists more"), Hungry.Group.Num() == 2 && Hungry.Group[0].Resistance == 3);

	PassDay(Hungry, Numbers);
	TestTrue(TEXT("Nobody left: over"), Hungry.Phase == ECyclePhase::Over);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCycleInfectionTest, "Nevergone.Cycle.Rules.InfectionIsDrawnOnce", CycleFlags)

bool FCycleInfectionTest::RunTest(const FString&)
{
	const FCycleNumbers Numbers;

	TMap<int32, int32> Seen;

	for (int32 Luck = 0; Luck < 300; ++Luck)
	{
		FCycleState State = CycleRules::NewCampaign(Numbers, Luck);
		State.Group[0].Resistance = 2;

		// Loaded just before the bite, it is the same bite.
		UCycleSaveGame* Saved = NewObject<UCycleSaveGame>();
		Saved->State = State;

		TArray<uint8> Bytes;
		UGameplayStatics::SaveGameToMemory(Saved, Bytes);

		FCycleState Again = CastChecked<UCycleSaveGame>(UGameplayStatics::LoadGameFromMemory(Bytes))->State;

		CycleRules::Bite(State, State.Group[0].Id, Numbers);
		CycleRules::Bite(Again, Again.Group[0].Id, Numbers);

		if (!(State == Again))
		{
			AddError(FString::Printf(TEXT("Seed %d was drawn again"), Luck));
		}

		Seen.FindOrAdd(FMath::RoundToInt32(State.Group[0].DaysLeft))++;
	}

	TestTrue(TEXT("Two, three and four days, all of them common"), Seen.Num() == 3 && Seen.FindRef(2) > 60 && Seen.FindRef(3) > 60 && Seen.FindRef(4) > 60);

	FCycleState Tough = CycleRules::NewCampaign(Numbers, 5), Soft = Tough;
	Tough.Group[0].Resistance = 3;
	Soft.Group[0].Resistance = 1;

	CycleRules::Bite(Tough, Tough.Group[0].Id, Numbers);
	CycleRules::Bite(Soft, Soft.Group[0].Id, Numbers);

	TestEqual(TEXT("Three of Resistance are a day"), Tough.Group[0].DaysLeft, Soft.Group[0].DaysLeft + 1.0f);
	TestEqual(TEXT("And stamina"), CycleRules::GetStamina(3, Numbers), 115.0f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCycleBackpackTest, "Nevergone.Cycle.Rules.StrengthCarriesMore", CycleFlags)

bool FCycleBackpackTest::RunTest(const FString&)
{
	const FCycleNumbers Numbers;
	const FName Bottle(TEXT("Bottle"));

	FCycleState State = CycleRules::NewCampaign(Numbers);
	State.Stock.Add(Bottle, 20);

	const int32 Strong = State.Group[0].Id, Weak = State.Group[1].Id;

	const auto Fill = [&]() { while (CycleRules::Pack(State, Bottle, Numbers)) {} return CycleRules::CountPacked(State); };

	CycleRules::Send(State, Strong, TEXT("School"), Numbers);
	TestEqual(TEXT("One more"), Fill(), Numbers.BackpackLimit + 1);

	CycleRules::Send(State, Weak, TEXT("School"), Numbers);
	TestEqual(TEXT("A weaker one leaves it behind"), CycleRules::CountPacked(State), Numbers.BackpackLimit);
	TestEqual(TEXT("In the depot"), State.Stock.Get(Bottle), 20 - Numbers.BackpackLimit);

	// What protects somebody comes before whatever fills the backpack.
	const int32 Safe = State.Group[2].Id;
	CycleRules::ToggleSafeguard(State, Safe, Numbers);
	CycleRules::Send(State, Safe, TEXT("Market"), Numbers);
	CycleRules::Control(State, Safe, Numbers);
	TestEqual(TEXT("Their safeguard is in it"), State.Backpack.Get(CycleItems::Safeguard), 1);
	TestTrue(TEXT("And it is not too full"), CycleRules::CountPacked(State) <= CycleRules::GetBackpackLimit(State, Numbers));

	return true;
}

namespace
{
	FCycleSurvivor MakeSomebody(int32 Strength, int32 Dexterity, int32 Intelligence = 2, int32 Skill = 2)
	{
		FCycleSurvivor Who;
		Who.Id = 1;
		Who.Name = TEXT("Ana");
		Who.Strength = Strength;
		Who.Dexterity = Dexterity;
		Who.Intelligence = Intelligence;
		Who.Skill = Skill;
		return Who;
	}

	struct FAlone
	{
		float Unharmed = 0.0f;
		float Dead = 0.0f;
		TMap<FName, float> Found;
		float Units = 0.0f;
	};

	// What two thousand outings come to, each. The yield is of those who came back.
	FAlone GoOften(const FCycleSurvivor& Who, const FCyclePlace& Place, const FCycleNumbers& Numbers)
	{
		constexpr int32 Times = 2000;

		FRandomStream Random(7);
		FAlone Told;
		int32 Back = 0;

		for (int32 Time = 0; Time < Times; ++Time)
		{
			const FCycleOuting Each = CycleRules::GoAlone(Who, Place, Numbers, Random);

			Told.Unharmed += !Each.bDied && !Each.bBitten ? 1.0f / Times : 0.0f;
			Told.Dead += Each.bDied ? 1.0f / Times : 0.0f;
			Back += Each.bDied ? 0 : 1;

			// What the dead had found is still there, with them.
			for (const FCycleItem& Item : Each.bDied ? TArray<FCycleItem>() : Each.Found.Items)
			{
				Told.Found.FindOrAdd(Item.Id) += Item.Count;
				Told.Units += Item.Count;
			}
		}

		Told.Units /= FMath::Max(1, Back);

		for (TPair<FName, float>& Each : Told.Found)
		{
			Each.Value /= FMath::Max(1, Back);
		}

		return Told;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCycleAloneTest, "Nevergone.Cycle.Rules.GoingAlone", CycleFlags)

bool FCycleAloneTest::RunTest(const FString&)
{
	const FCycleNumbers Numbers;

	TestEqual(TEXT("Six places"), Numbers.City.Num(), 6);

	for (const FCyclePlace& Place : Numbers.City)
	{
		const FString Name = Place.Id.ToString();

		const FAlone Weak = GoOften(MakeSomebody(1, 1), Place, Numbers);
		const FAlone Usual = GoOften(MakeSomebody(2, 2), Place, Numbers);
		const FAlone Strong = GoOften(MakeSomebody(5, 2), Place, Numbers);
		const FAlone Quick = GoOften(MakeSomebody(2, 4), Place, Numbers);

		TestTrue(Name + TEXT(": Dexterity keeps out of trouble"), Weak.Unharmed < Usual.Unharmed && Usual.Unharmed < Quick.Unharmed);
		TestTrue(Name + TEXT(": Strength brings more"), Weak.Units < Usual.Units && Usual.Units < Strong.Units);

		const FAlone Bright = GoOften(MakeSomebody(2, 2, 5), Place, Numbers);
		const FAlone Handy = GoOften(MakeSomebody(2, 2, 2, 3), Place, Numbers);
		const FAlone Able = GoOften(MakeSomebody(2, 2, 2, 4), Place, Numbers);
		const FAlone Best = GoOften(MakeSomebody(4, 4, 4, 4), Place, Numbers);

		TestTrue(Name + TEXT(": so does Intelligence"), Usual.Units < Bright.Units);
		TestTrue(Name + TEXT(": and Skill, at each lock"), Usual.Units < Handy.Units && Handy.Units < Able.Units);

		int32 Whole = 0;
		for (const TPair<FName, int32>& Each : Place.Holds) { Whole += Each.Value; }

		AddInfo(FString::Printf(TEXT("%s holds %d. Weak 1/1/1/1: %.0f%% unharmed, %.0f%% dead, %.1f home. Usual 2: %.0f%%, %.0f%%, %.1f. Good 4: %.0f%%, %.0f%%, %.1f"), *Name, Whole,
			100.0f * GoOften(MakeSomebody(1, 1, 1, 1), Place, Numbers).Unharmed, 100.0f * Weak.Dead, GoOften(MakeSomebody(1, 1, 1, 1), Place, Numbers).Units,
			100.0f * Usual.Unharmed, 100.0f * Usual.Dead, Usual.Units, 100.0f * Best.Unharmed, 100.0f * Best.Dead, Best.Units));

		for (const TPair<FName, int32>& Each : Place.Holds)
		{
			for (const FAlone* Told : { &Weak, &Strong })
			{
				const float Share = Told->Found.FindRef(Each.Key) / Each.Value;

				TestTrue(FString::Printf(TEXT("%s: %s, between a third and most of what is open (%.2f)"), *Name, *Each.Key.ToString(), Share), Share > 0.33f && Share < 0.58f);
			}
		}

		const int32 Heads = CycleRules::CountHeads(Place, Numbers);

		TestTrue(Name + TEXT(": one to three heads"), Heads >= 1 && Heads <= 3);
		TestTrue(Name + TEXT(": says what is most likely there"), !Place.Likely.IsEmpty() && Place.Holds.Contains(Place.Likely[0]));
	}

	// --- What the numbers are for ---

	const FCyclePlace& Worst = *CycleRules::FindPlace(TEXT("PoliceStation"), Numbers);
	const FCyclePlace& Calm = *CycleRules::FindPlace(TEXT("School"), Numbers);

	TestTrue(TEXT("Somebody weak where they swarm: badly, most of the time"), GoOften(MakeSomebody(1, 1), Worst, Numbers).Unharmed < 0.35f);
	TestTrue(TEXT("Somebody able where it is calm: well, nearly always"), GoOften(MakeSomebody(3, 4), Calm, Numbers).Unharmed > 0.85f);

	FCycleSurvivor Ill = MakeSomebody(2, 2);
	Ill.bInfected = true;

	// --- The safeguard ---

	FCycleSurvivor Safe = MakeSomebody(2, 2);
	Safe.bSafeguard = true;

	FRandomStream With(11), Without(11);
	int32 Saved = 0;

	for (int32 Time = 0; Time < 500; ++Time)
	{
		const FCycleOuting Guarded = CycleRules::GoAlone(Safe, Worst, Numbers, With);
		const FCycleOuting Bare = CycleRules::GoAlone(MakeSomebody(2, 2), Worst, Numbers, Without);

		if (Guarded.bDied || Guarded.bBitten || Guarded.bSaved != (Bare.bDied || Bare.bBitten) || Bare.bSaved)
		{
			AddError(TEXT("It takes the one capture that would have hurt, and no other"));
			break;
		}

		Saved += Guarded.bSaved ? 1 : 0;
	}

	TestTrue(TEXT("And it does happen"), Saved > 100);

	TestTrue(TEXT("A second bite kills more"), GoOften(Ill, Worst, Numbers).Dead > GoOften(MakeSomebody(2, 2), Worst, Numbers).Dead);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCycleAptitudeTest, "Nevergone.Cycle.Rules.WhatAttributesAreWorthOutThere", CycleFlags)

bool FCycleAptitudeTest::RunTest(const FString&)
{
	const FCycleNumbers Numbers;

	const auto Of = [&Numbers](int32 Dexterity, int32 Skill)
	{
		FCycleSurvivor Who;
		Who.Dexterity = Dexterity;
		Who.Skill = Skill;
		return CycleRules::GetAptitude(Who, Numbers);
	};

	// --- Average is the excursion opened by itself ---

	const FExcursionAptitude Alone;
	const FExcursionAptitude Usual = Of(2, 2);

	TestTrue(TEXT("Average changes nothing"), Usual.StepLoudness == Alone.StepLoudness && Usual.SightConfirm == Alone.SightConfirm
		&& Usual.DoorLoudness == Alone.DoorLoudness && Usual.ExtraStrikes == Alone.ExtraStrikes && Usual.Skill == Alone.Skill);
	TestEqual(TEXT("Nor what is found"), CycleRules::GetFindScale(2, true, Numbers), 1.0f);

	// --- Dexterity ---

	TestTrue(TEXT("Dexterity: quieter steps"), Of(5, 2).StepLoudness < Of(4, 2).StepLoudness && Of(4, 2).StepLoudness < 1.0f);
	TestTrue(TEXT("And seen later"), Of(5, 2).SightConfirm > Of(4, 2).SightConfirm && Of(4, 2).SightConfirm > 1.0f);
	TestTrue(TEXT("Clumsy: heard from further, seen sooner"), Of(1, 2).StepLoudness > 1.0f && Of(1, 2).SightConfirm < 1.0f);
	TestTrue(TEXT("Never past the most"), Of(99, 2).StepLoudness == 1.0f - Numbers.DexterityMost && Of(99, 2).SightConfirm == 1.0f + Numbers.DexterityMost);
	TestEqual(TEXT("And no door"), Of(5, 2).DoorLoudness, 1.0f);

	// --- Skill ---

	TestTrue(TEXT("Skill: quieter doors"), Of(2, 5).DoorLoudness < Of(2, 4).DoorLoudness && Of(2, 4).DoorLoudness < 1.0f);
	TestEqual(TEXT("Down to half"), Of(2, 99).DoorLoudness, 1.0f - Numbers.DoorMost);
	TestTrue(TEXT("Items last longer"), Of(2, 4).ExtraStrikes == 1 && Of(2, 5).ExtraStrikes == 2);
	TestEqual(TEXT("And never shorter"), Of(2, 1).ExtraStrikes, 0);

	// --- Intelligence, over many visits ---

	const FCyclePlace& Place = *CycleRules::FindPlace(TEXT("Pharmacy"), Numbers);

	FRandomStream Random(9);
	TMap<FName, float> Bright, Dull;

	for (int32 Time = 0; Time < 1000; ++Time)
	{
		for (const TPair<FName, int32>& Each : CycleRules::FindIn(Place, 5, Numbers, Random)) { Bright.FindOrAdd(Each.Key) += Each.Value / 1000.0f; }
		for (const TPair<FName, int32>& Each : CycleRules::FindIn(Place, 1, Numbers, Random)) { Dull.FindOrAdd(Each.Key) += Each.Value / 1000.0f; }

		if (Time == 0)
		{
			TestTrue(TEXT("The usual finds exactly what is there"), CycleRules::FindIn(Place, 2, Numbers, Random).OrderIndependentCompareEqual(Place.Holds));
		}
	}

	const float Food = Bright[CycleItems::Food] / Place.Holds[CycleItems::Food];
	const float Medicine = Bright[CycleItems::Medicine] / Place.Holds[CycleItems::Medicine];

	TestTrue(TEXT("Intelligence finds more"), Food > 1.2f && Food < 1.4f);
	TestTrue(TEXT("Of medicine above all"), Medicine > 1.5f && Medicine < 1.7f);
	TestTrue(TEXT("And without it, less"), Dull[CycleItems::Food] < Place.Holds[CycleItems::Food]);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCycleOutingsTest, "Nevergone.Cycle.Rules.OutingsAreDrawnOnLeaving", CycleFlags)

bool FCycleOutingsTest::RunTest(const FString&)
{
	FCycleNumbers Numbers;
	Numbers.City[0].Difficulty = 100.0f;
	Numbers.DeathShare = 1.0f;

	FCycleState State = CycleRules::NewCampaign(Numbers, 5);

	const int32 A = State.Group[0].Id, B = State.Group[1].Id, C = State.Group[2].Id;

	// Everybody at once, one of them with the player.
	TestTrue(TEXT("Everybody may go"), CycleRules::Send(State, A, TEXT("School"), Numbers) && CycleRules::Send(State, B, Numbers.City[0].Id, Numbers)
		&& CycleRules::Send(State, C, TEXT("Workshop"), Numbers));

	CycleRules::StartDay(State, Numbers);

	TestTrue(TEXT("Two are drawn, the player's is played"), State.Phase == ECyclePhase::Excursion && State.Outings.Num() == 2);
	TestTrue(TEXT("Nothing is told yet"), State.Lines.IsEmpty() && State.Group.Num() == 3);

	const int32 Material = State.Stock.Get(CycleItems::Material);
	const int32 Brought = State.Outings[1].Found.Get(CycleItems::Material);

	// Loaded again, whatever is drawn elsewhere: the same.
	FCycleState Again = State;

	FCycleExcursionResult Result;
	CycleRules::ApplyExcursion(State, Result, Numbers);
	CycleRules::ApplyExcursion(Again, Result, Numbers);

	TestTrue(TEXT("Loading changes nothing"), State == Again);
	TestTrue(TEXT("One did not come back"), !State.Find(B) && State.Find(C));
	TestTrue(TEXT("With nothing to show for it"), !CycleRules::IsVisited(State, Numbers.City[0].Id));
	TestEqual(TEXT("The other brought something"), State.Stock.Get(CycleItems::Material), Material + Brought);
	TestTrue(TEXT("Nobody is out"), State.Outings.IsEmpty() && State.Controlled == 0 && State.Phase == ECyclePhase::Preparation);

	// --- The same day with a safeguard ---

	FCycleState Guarded = CycleRules::NewCampaign(Numbers, 5);
	CycleRules::Send(Guarded, A, TEXT("School"), Numbers);
	CycleRules::Send(Guarded, B, Numbers.City[0].Id, Numbers);
	TestTrue(TEXT("Put on before leaving"), CycleRules::ToggleSafeguard(Guarded, B, Numbers) && Guarded.Find(B)->bSafeguard);
	CycleRules::StartDay(Guarded, Numbers);
	TestTrue(TEXT("Drawn and kept"), Guarded.Outings.Num() == 1 && Guarded.Outings[0].bSaved && !Guarded.Outings[0].bDied && !Guarded.Outings[0].Found.Items.IsEmpty());
	CycleRules::ApplyExcursion(Guarded, Result, Numbers);
	TestTrue(TEXT("Home and well"), Guarded.Find(B) && !Guarded.Find(B)->bInfected);
	TestTrue(TEXT("Without the safeguard, anywhere"), !Guarded.Find(B)->bSafeguard && Guarded.Stock.Get(CycleItems::Safeguard) == Numbers.StartSafeguards - 1);
	TestTrue(TEXT("And told"), Guarded.Lines.ContainsByPredicate([](const FCycleLine& Line) { return Line.Note == ECycleNote::Spent && Line.Other == CycleItems::Safeguard.ToString(); }));

	// Nothing happened to the one who wore it: still on them.
	FCycleState Calm = CycleRules::NewCampaign(FCycleNumbers(), 5);
	FCycleNumbers Peace;
	Peace.City[0].Difficulty = 0.0f;
	CycleRules::Send(Calm, B, Peace.City[0].Id, Peace);
	CycleRules::Control(Calm, B, Peace);
	CycleRules::ToggleSafeguard(Calm, B, Peace);
	CycleRules::StartDay(Calm, Peace);
	TestTrue(TEXT("Unused, it comes home"), Calm.Find(B)->bSafeguard);

	// What somebody dead carried is lost with them, safeguard and all.
	FCycleState Gone = CycleRules::NewCampaign(Numbers, 5);
	CycleRules::Send(Gone, A, TEXT("School"), Numbers);
	CycleRules::Send(Gone, B, Numbers.City[0].Id, Numbers);
	CycleRules::ToggleSafeguard(Gone, B, Numbers);
	CycleRules::StartDay(Gone, Numbers);
	Gone.Outings[0].bSaved = false;
	Gone.Outings[0].bDied = true;
	Gone.Outings[0].Found = FCycleStock();
	CycleRules::ApplyExcursion(Gone, Result, Numbers);
	TestTrue(TEXT("Nothing of theirs is back"), !Gone.Find(B) && Gone.Stock.Get(CycleItems::Safeguard) == Numbers.StartSafeguards - 1);

	// --- And with the player at home ---

	FCycleState Home = CycleRules::NewCampaign(Numbers, 5);
	CycleRules::Send(Home, A, TEXT("School"), Numbers);
	CycleRules::Control(Home, A, Numbers);
	CycleRules::StartDay(Home, Numbers);

	TestTrue(TEXT("The result at once"), Home.Phase == ECyclePhase::Preparation && Home.Outings.IsEmpty() && !Home.Lines.IsEmpty());

	// --- Everybody, to the place nobody comes back from ---

	FCycleState Last = CycleRules::NewCampaign(Numbers, 5);
	Last.Group.SetNum(1);
	CycleRules::Send(Last, A, Numbers.City[0].Id, Numbers);
	CycleRules::Control(Last, A, Numbers);
	CycleRules::StartDay(Last, Numbers);

	TestTrue(TEXT("The campaign is over"), Last.Phase == ECyclePhase::Over);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCycleVisitTest, "Nevergone.Cycle.Rules.OneVisitEach", CycleFlags)

bool FCycleVisitTest::RunTest(const FString&)
{
	FCycleNumbers Numbers;
	Numbers.StartFood = 500;

	// Quiet everywhere, but in the last one nobody comes back from alone.
	for (FCyclePlace& Each : Numbers.City) { Each.Difficulty = 0.0f; }
	const FName Deadly = Numbers.City.Last().Id;
	Numbers.City.Last().Difficulty = 100.0f;
	Numbers.DeathShare = 1.0f;

	const auto Sleep = [&Numbers](FCycleState& State)
	{
		CycleRules::StartNight(State);
		CycleRules::ApplyNight(State, QuietNight(State), Numbers);
	};

	FCycleState State = CycleRules::NewCampaign(Numbers, 5);
	const int32 A = State.Group[0].Id, B = State.Group[1].Id, C = State.Group[2].Id;

	// --- Spent on coming back, and only then ---

	CycleRules::Send(State, A, TEXT("School"), Numbers);
	CycleRules::Send(State, B, TEXT("Market"), Numbers);
	CycleRules::Send(State, C, Deadly, Numbers);
	CycleRules::StartDay(State, Numbers);

	TestTrue(TEXT("Nobody is back yet"), State.Visited.IsEmpty());

	FCycleState Lost = State;
	FCycleExcursionResult Death;
	Death.bDied = true;
	CycleRules::ApplyExcursion(Lost, Death, Numbers);
	TestTrue(TEXT("The player died there: still to visit"), !CycleRules::IsVisited(Lost, TEXT("School")) && CycleRules::IsVisited(Lost, TEXT("Market")));

	FCycleExcursionResult Bitten;
	Bitten.bBitten = true;
	CycleRules::ApplyExcursion(State, Bitten, Numbers);
	TestTrue(TEXT("Back, even bitten: visited"), CycleRules::IsVisited(State, TEXT("School")));
	TestTrue(TEXT("Visited by themselves too"), CycleRules::IsVisited(State, TEXT("Market")));
	TestFalse(TEXT("Not where somebody died alone"), CycleRules::IsVisited(State, Deadly) || State.Find(C));

	Sleep(State);
	TestTrue(TEXT("Still so the next day"), State.Visited.Num() == 2);
	TestFalse(TEXT("Nobody goes again"), CycleRules::Send(State, B, TEXT("School"), Numbers));
	TestTrue(TEXT("And stays with nothing to do"), State.Find(B)->Task == ECycleTask::Rest);
	TestTrue(TEXT("Elsewhere they do"), CycleRules::Send(State, B, TEXT("Houses"), Numbers));

	// --- All six, and all six again ---

	FCycleState Long = CycleRules::NewCampaign(Numbers, 5);

	for (int32 Index = 0; Index < Numbers.City.Num(); ++Index)
	{
		TestTrue(TEXT("One a day"), CycleRules::Send(Long, A, Numbers.City[Index].Id, Numbers));
		CycleRules::StartDay(Long, Numbers);
		CycleRules::ApplyExcursion(Long, FCycleExcursionResult(), Numbers);
		TestEqual(TEXT("Each stays visited until the day is over"), Long.Visited.Num(), Index + 1);
		Sleep(Long);
	}

	TestTrue(TEXT("The next day they are all back"), Long.Visited.IsEmpty() && CycleRules::Send(Long, A, Numbers.City[0].Id, Numbers));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCycleMendTest, "Nevergone.Cycle.Rules.OutWithNoPlace", CycleFlags)

bool FCycleMendTest::RunTest(const FString&)
{
	const FCycleNumbers Numbers;

	// Saved before there were places, and saved with one that is no more.
	for (const bool bOld : { true, false })
	{
		FCycleState State = CycleRules::NewCampaign(Numbers, 3);
		CycleRules::Send(State, State.Group[0].Id, TEXT("School"), Numbers);
		CycleRules::StartDay(State, Numbers);

		State.Visited.Add(TEXT("Castle"));
		State.Group[0].Place = bOld ? NAME_None : FName(TEXT("Castle"));
		State.Controlled = bOld ? 0 : State.Controlled;

		TestTrue(TEXT("Mended"), CycleRules::Mend(State, Numbers));
		TestTrue(TEXT("Nobody was ever there"), State.Visited.IsEmpty());
		TestTrue(TEXT("Somebody is out, somewhere"), State.FindLeaver() && CycleRules::FindPlace(State.FindLeaver()->Place, Numbers));
		TestTrue(TEXT("And can come back"), CycleRules::ApplyExcursion(State, FCycleExcursionResult(), Numbers));
		TestFalse(TEXT("Nothing left to mend"), CycleRules::Mend(State, Numbers));
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCycleShareOutTest, "Nevergone.Cycle.Rules.ContainersHoldThePlace", CycleFlags)

bool FCycleShareOutTest::RunTest(const FString&)
{
	const FCycleNumbers Numbers;

	for (const FCyclePlace& Place : Numbers.City)
	{
		FRandomStream Random(3);

		FCycleStock Sum;
		int32 Empty = 0;

		for (const FCycleStock& Each : CycleRules::ShareOut(Place.Holds, Numbers.Crates, Random))
		{
			Sum.AddAll(Each);
			Empty += Each.Items.IsEmpty() ? 1 : 0;
		}

		for (const TPair<FName, int32>& Each : Place.Holds)
		{
			TestEqual(Place.Id.ToString() + TEXT(": all of ") + Each.Key.ToString(), Sum.Get(Each.Key), Each.Value);
		}

		TestTrue(Place.Id.ToString() + TEXT(": hardly an empty one"), Empty <= 2);
	}

	// --- The locks ---

	const auto OpenTo = [&Numbers](int32 Skill)
	{
		return Numbers.Crates.FilterByPredicate([Skill](const FCycleCrate& Each) { return Each.Skill <= Skill; }).Num();
	};

	TestTrue(TEXT("Most open for anybody"), OpenTo(1) * 2 > Numbers.Crates.Num());
	TestTrue(TEXT("More with Skill, and the last for few"), OpenTo(2) < OpenTo(3) && OpenTo(3) < OpenTo(4) && OpenTo(4) == Numbers.Crates.Num());

	// How much of the city is in each, every kind counting the same.
	TArray<float> Parts;
	Parts.SetNumZeroed(Numbers.Crates.Num());

	for (int32 Time = 0; Time < 60; ++Time)
	{
		FRandomStream Random(Time);

		for (const FCyclePlace& Place : Numbers.City)
		{
			const TArray<FCycleStock> Shares = CycleRules::ShareOut(Place.Holds, Numbers.Crates, Random);

			for (int32 Index = 0; Index < Shares.Num(); ++Index)
			{
				for (const FCycleItem& Item : Shares[Index].Items) { Parts[Index] += static_cast<float>(Item.Count) / Place.Holds[Item.Id]; }
			}
		}
	}

	const float Open = (Parts[0] + Parts[1] + Parts[2] + Parts[3]) / 4.0f;

	TestTrue(FString::Printf(TEXT("Better the harder it is (%.0f, %.0f, %.0f)"), Open, Parts[4], Parts[5]), Open < Parts[4] && Parts[4] < Parts[5]);
	AddInfo(FString::Printf(TEXT("Open to anybody: %.0f%% of a place"), 400.0f * Open / (4.0f * Open + Parts[4] + Parts[5])));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCycleGatherTest, "Nevergone.Cycle.Rules.MainContainerHoldsHalf", CycleFlags)

bool FCycleGatherTest::RunTest(const FString&)
{
	const FName Pills(TEXT("Pills"));
	const FName Pan(TEXT("Pan"));

	TArray<FCycleStock> Shares;
	Shares.SetNum(4);
	Shares[1].Add(Pills, 3);
	Shares[2].Add(Pan, 2, { 4 });
	Shares[3].Add(Pills, 4);

	const auto Count = [&Shares](FName Item) { int32 All = 0; for (const FCycleStock& Each : Shares) { All += Each.Get(Item); } return All; };

	CycleRules::Gather(Shares, 0, { Pills }, 0.5f);

	TestEqual(TEXT("Half of it, rounded up"), Shares[0].Get(Pills), 4);
	TestEqual(TEXT("None made, none lost"), Count(Pills), 7);
	TestEqual(TEXT("What the place is not known for stays"), Shares[2].Get(Pan), 2);

	CycleRules::Gather(Shares, 0, { Pills }, 0.5f);
	TestEqual(TEXT("It has its part already"), Shares[0].Get(Pills), 4);

	CycleRules::Gather(Shares, 0, { Pan, TEXT("Nothing") }, 1.0f);
	TestEqual(TEXT("All of it"), Shares[0].Get(Pan), 2);
	TestEqual(TEXT("With its wear"), Shares[0].Take(Pan, 2).Wear, TArray<int32>({ 4 }));

	CycleRules::Gather(Shares, 9, { Pills }, 1.0f);
	TestEqual(TEXT("Nowhere to gather"), Count(Pills), 7);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCycleBuildingSeedTest, "Nevergone.Cycle.Rules.BuildingSeed", CycleFlags)

bool FCycleBuildingSeedTest::RunTest(const FString&)
{
	const FCycleNumbers Numbers;
	FCycleState State = CycleRules::NewCampaign(Numbers, 1234);

	const int32 School = CycleRules::GetBuildingSeed(State, TEXT("School"));

	TestTrue(TEXT("Asked again, the same"), School == CycleRules::GetBuildingSeed(State, TEXT("School")) && School >= 0);
	TestNotEqual(TEXT("Another place"), CycleRules::GetBuildingSeed(State, TEXT("Pharmacy")), School);

	++State.Day;
	TestNotEqual(TEXT("Another day"), CycleRules::GetBuildingSeed(State, TEXT("School")), School);

	TestNotEqual(TEXT("Another campaign"), CycleRules::GetBuildingSeed(CycleRules::NewCampaign(Numbers, 1235), TEXT("School")), School);

	return true;
}

// Whoever dies out there stays there, with everything, until somebody comes back.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCycleBodiesTest, "Nevergone.Cycle.Rules.TheDeadStayWithTheirThings", CycleFlags)

bool FCycleBodiesTest::RunTest(const FString&)
{
	FCycleNumbers Numbers;

	const FName School = TEXT("School");
	const FCyclePlace& Place = *CycleRules::FindPlace(School, Numbers);

	const auto NextMorning = [&](FCycleState& State)
	{
		State.Stock.Add(CycleItems::Food, 20);
		CycleRules::StartNight(State);
		CycleRules::ApplyNight(State, QuietNight(State), Numbers);
	};

	// --- With the player ---

	FCycleState State = CycleRules::NewCampaign(Numbers, 5);

	const int32 A = State.Group[0].Id, B = State.Group[1].Id, C = State.Group[2].Id;
	const FString Name = State.Group[0].Name;
	const int32 Shotguns = State.Weapons.Get(Shotgun);

	TestTrue(TEXT("Goes armed"), State.Group[0].Weapon == Shotgun);
	CycleRules::Send(State, A, School, Numbers);
	CycleRules::Pack(State, CycleItems::Safeguard, Numbers);
	CycleRules::StartDay(State, Numbers);

	FCycleExcursionResult Death;
	Death.bDied = true;
	Death.Brought = State.Backpack;
	Death.Brought.Add(CycleItems::Material, 3);
	Death.Building.Plan = { 1, 2, 3 };
	Death.Building.Left = { 4 };
	Death.At = FVector(100.0, 200.0, 0.0);
	Death.Yaw = 30.0f;

	const FCycleStock Before = State.Stock;
	CycleRules::ApplyExcursion(State, Death, Numbers);

	const FCycleBuilding* Kept = State.FindBuilding(School);

	TestTrue(TEXT("The place is kept as it was left"), Kept && Kept->Plan == Death.Building.Plan && Kept->Left == Death.Building.Left && !CycleRules::IsVisited(State, School));

	if (!Kept || Kept->Bodies.Num() != 1)
	{
		AddError(TEXT("Nobody lies there"));
		return false;
	}

	const FCycleBody Body = Kept->Bodies[0];

	TestTrue(TEXT("Whoever died, where they died"), Body.Survivor == A && Body.Name == Name && Body.bPlaced && Body.At == Death.At && Body.Yaw == Death.Yaw);
	TestTrue(TEXT("With everything"), Body.Items.Get(CycleItems::Safeguard) == 1 && Body.Items.Get(CycleItems::Material) == 3 && Body.Items.Get(Shotgun) == 1);
	TestEqual(TEXT("The shotgun is not at home"), State.Weapons.Get(Shotgun), Shotguns - 1);
	TestTrue(TEXT("Nor is anything else"), State.Stock == Before);
	TestTrue(TEXT("Only what they found is out of the crates"), Kept->Taken.Get(CycleItems::Material) == 3 && Kept->Taken.Get(CycleItems::Safeguard) == 0 && Kept->Due.Items.IsEmpty());

	NextMorning(State);
	TestTrue(TEXT("Somebody else may go"), CycleRules::Send(State, B, School, Numbers));
	CycleRules::StartDay(State, Numbers);

	// Two of them, one after the other: the second took something of the first.
	FCycleState Twice = State;
	FCycleExcursionResult Again = Death;
	Again.Building.Bodies = { Body };
	Again.Building.Bodies[0].Items.Take(CycleItems::Material, 2);
	Again.Brought = FCycleStock();
	Again.Brought.Add(CycleItems::Material, 2 + 4);
	CycleRules::ApplyExcursion(Twice, Again, Numbers);
	Kept = Twice.FindBuilding(School);
	TestTrue(TEXT("Both lie there"), Kept && Kept->Bodies.Num() == 2 && Kept->Bodies[0].Items.Get(CycleItems::Material) == 1 && Kept->Bodies[1].Items.Get(CycleItems::Material) == 6);
	TestEqual(TEXT("What was on the first one did not come out of a crate"), Kept ? Kept->Taken.Get(CycleItems::Material) : 0, 3 + 4);

	// And the other way round: what came out of a crate was left on the first one.
	FCycleState Left = State;
	Again.Building.Bodies = { Body };
	Again.Building.Bodies[0].Items.Add(CycleItems::Material, 5);
	Again.Brought = FCycleStock();
	CycleRules::ApplyExcursion(Left, Again, Numbers);
	Kept = Left.FindBuilding(School);
	TestEqual(TEXT("What was left on somebody is out of the crates"), Kept ? Kept->Taken.Get(CycleItems::Material) : 0, 3 + 5);

	// One comes back having found it, the other without.
	FCycleState Lost = State;

	FCycleExcursionResult Found;
	Found.Brought = Body.Items;
	CycleRules::ApplyExcursion(State, Found, Numbers);
	TestEqual(TEXT("The shotgun is home"), State.Weapons.Get(Shotgun), Shotguns);
	TestTrue(TEXT("And no thing of the depot"), State.Stock.Get(Shotgun) == 0);
	TestTrue(TEXT("The place is over"), CycleRules::IsVisited(State, School) && !State.FindBuilding(School));

	CycleRules::ApplyExcursion(Lost, FCycleExcursionResult(), Numbers);
	TestTrue(TEXT("Not found, lost with the place"), Lost.Weapons.Get(Shotgun) == Shotguns - 1 && CycleRules::IsVisited(Lost, School) && !Lost.FindBuilding(School));

	// --- Without the player ---

	FCycleNumbers Deadly;
	FCyclePlace& Worst = *Deadly.City.FindByPredicate([&](const FCyclePlace& Each) { return Each.Id == School; });
	Worst.Difficulty = 100.0f;
	Deadly.DeathShare = 1.0f;

	FCycleState Alone = CycleRules::NewCampaign(Deadly, 5);
	CycleRules::Send(Alone, A, School, Deadly);
	CycleRules::Control(Alone, A, Deadly);
	CycleRules::StartDay(Alone, Deadly);

	Kept = Alone.FindBuilding(School);

	if (!Kept || Kept->Bodies.Num() != 1)
	{
		AddError(TEXT("Nobody lies there, alone"));
		return false;
	}

	TestTrue(TEXT("Nobody knows where, nor what the building is like"), !Kept->Bodies[0].bPlaced && Kept->Plan.IsEmpty() && Kept->Left.IsEmpty());
	TestTrue(TEXT("They had taken something, still to come out of the crates"), !Kept->Due.Items.IsEmpty() && Kept->Due == Kept->Taken);
	TestTrue(TEXT("It is on them, with the shotgun"), Kept->Bodies[0].Items.Get(CycleItems::Material) == Kept->Due.Get(CycleItems::Material) && Kept->Bodies[0].Items.Get(Shotgun) == 1);

	// --- Sent alone after them ---

	NextMorning(Alone);

	const auto Look = [&](int32 Intelligence, int32 Zombies)
	{
		FCyclePlace There = Place;
		There.Difficulty = 0.0f;
		There.Zombies = Zombies;

		FCycleSurvivor Who = *Alone.Find(C);
		Who.Intelligence = Intelligence;

		FRandomStream Random(9);
		int32 Times = 0;

		for (int32 Index = 0; Index < 2000; ++Index)
		{
			Times += CycleRules::GoAlone(Who, There, Numbers, Random, Alone.FindBuilding(School)).bFoundBodies ? 1 : 0;
		}

		return Times;
	};

	const int32 Usual = Look(2, 4);
	TestTrue(TEXT("Not always, and not never"), Usual > 200 && Usual < 1800);
	TestTrue(TEXT("Intelligence helps"), Look(4, 4) > Usual + 100);
	TestTrue(TEXT("Zombies do not"), Look(2, 9) < Usual - 100);

	FRandomStream With(3), Without(3);
	FCyclePlace Calm = Place;
	Calm.Difficulty = 0.0f;
	TestTrue(TEXT("There is less left to bring"), CycleRules::GoAlone(*Alone.Find(C), Calm, Numbers, With, Kept = Alone.FindBuilding(School)).Found.Get(CycleItems::Material)
		<= CycleRules::GoAlone(*Alone.Find(C), Calm, Numbers, Without).Found.Get(CycleItems::Material));

	for (const bool bFinds : { true, false })
	{
		FCycleState Sent = Alone;
		const FCycleStock On = Sent.FindBuilding(School)->Bodies[0].Items;

		CycleRules::Send(Sent, C, School, Numbers);
		CycleRules::Send(Sent, B, TEXT("Workshop"), Numbers);
		CycleRules::Control(Sent, B, Numbers);
		CycleRules::StartDay(Sent, Numbers);

		FCycleOuting& Outing = Sent.Outings[0];
		Outing.bDied = Outing.bBitten = false;
		Outing.bFoundBodies = bFinds;
		Outing.Found = FCycleStock();

		const int32 Material = Sent.Stock.Get(CycleItems::Material);
		CycleRules::ApplyExcursion(Sent, FCycleExcursionResult(), Numbers);

		TestEqual(TEXT("What was on them comes home, or does not"), Sent.Stock.Get(CycleItems::Material), Material + (bFinds ? On.Get(CycleItems::Material) : 0));
		TestEqual(TEXT("And the shotgun"), Sent.Weapons.Get(Shotgun), Shotguns - (bFinds ? 0 : 1));
		TestTrue(TEXT("Either way the place is over"), CycleRules::IsVisited(Sent, School) && !Sent.FindBuilding(School));
		TestEqual(TEXT("Told by name"), Sent.Lines.ContainsByPredicate([&](const FCycleLine& Line) { return Line.Note == ECycleNote::FoundBody && Line.Other == Name; }), bFinds);
	}

	// --- The city is there again, but for the place where somebody lies ---

	for (const FCyclePlace& Each : Numbers.City)
	{
		if (Each.Id != School)
		{
			Alone.Visited.AddUnique(Each.Id);
		}
	}

	CycleRules::StartDay(Alone, Numbers);
	NextMorning(Alone);
	TestTrue(TEXT("The others are back"), Alone.Visited.IsEmpty());
	TestTrue(TEXT("That one waits"), Alone.HasBody(School));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCycleSaveTest, "Nevergone.Cycle.Rules.SaveKeepsEverything", CycleFlags)

bool FCycleSaveTest::RunTest(const FString&)
{
	const FCycleNumbers Numbers;

	const auto Check = [this](const FCycleState& State, const TCHAR* When)
	{
		UCycleSaveGame* Saved = NewObject<UCycleSaveGame>();
		Saved->State = State;

		TArray<uint8> Bytes;
		TestTrue(FString::Printf(TEXT("%s: written"), When), UGameplayStatics::SaveGameToMemory(Saved, Bytes));

		const UCycleSaveGame* Read = Cast<UCycleSaveGame>(UGameplayStatics::LoadGameFromMemory(Bytes));
		TestTrue(FString::Printf(TEXT("%s: the same state"), When), Read && Read->State == State);
	};

	FCycleState State = CycleRules::NewCampaign(Numbers);
	Check(State, TEXT("New"));

	State.Stock.Add(TEXT("/Game/Some/Pan.Pan"), 2, { 1 });
	State.Luck = 77;
	CycleRules::Bite(State, State.Group[1].Id, Numbers);
	CycleRules::Send(State, State.Group[0].Id, TEXT("School"), Numbers);
	CycleRules::Send(State, State.Group[2].Id, TEXT("Workshop"), Numbers);
	CycleRules::Pack(State, TEXT("/Game/Some/Pan.Pan"), Numbers);
	CycleRules::ToggleSafeguard(State, State.Group[2].Id, Numbers);
	CycleRules::StartDay(State, Numbers);
	State.Outings[0].bDied = State.Outings[0].bBitten = false;
	State.Outings[0].bSaved = true;
	Check(State, TEXT("Excursion"));

	FCycleState Dead = State;
	FCycleExcursionResult Death;
	Death.bDied = true;
	Death.Brought = State.Backpack;
	Death.Building.Plan = { 7, 7 };
	Death.Building.Left = { 1 };
	Death.At = FVector(10.0, 20.0, 30.0);
	CycleRules::ApplyExcursion(Dead, Death, Numbers);
	Check(Dead, TEXT("With somebody lying in the city"));

	FCycleExcursionResult Result;
	Result.Brought = State.Backpack;
	Result.Rescued.Add({ TEXT("Ana"), 1, 2, 3, 4 });
	CycleRules::ApplyExcursion(State, Result, Numbers);
	CycleRules::Mount(State, TEXT("Trap_South"), ECycleMount::Trap, 12, Numbers);
	CycleRules::SetPost(State, State.Group[0].Id, TEXT("Post_1_Gate"));
	Check(State, TEXT("Preparation"));

	CycleRules::StartNight(State);
	Check(State, TEXT("Night"));

	FCycleNightResult Night = QuietNight(State);
	Night.Barriers = { { TEXT("Wall"), false, 0.25f } };
	CycleRules::ApplyNight(State, Night, Numbers);
	Check(State, TEXT("Dawn"));

	TestEqual(TEXT("With where they have been"), State.Visited.Num(), 2);

	return true;
}

#endif
