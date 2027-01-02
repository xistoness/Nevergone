// Copyright Xyzto Works

#include "Cycle/CycleRules.h"

#define LOCTEXT_NAMESPACE "Cycle"

namespace
{
	void Tell(FCycleState& State, ECycleNote Note, const FString& Name = FString(), float Amount = 0.0f, const FString& Other = FString())
	{
		FCycleLine& Line = State.Lines.AddDefaulted_GetRef();
		Line.Note = Note;
		Line.Name = Name;
		Line.Other = Other;
		Line.Amount = Amount;
	}

	void Repair(FCycleState& State, const FCycleSurvivor& Who, const FCycleNumbers& Numbers)
	{
		const float Share = Numbers.RepairShare * (1.0f + (Who.Strength - 2) * Numbers.RepairPerStrength);

		int32 Spent = 0;

		for (int32 Unit = 0; Unit < Numbers.RepairUnits + Who.Strength; ++Unit)
		{
			// Posts first, and among equals the one nearest to falling.
			FCycleBarrier* Worst = nullptr;

			for (FCycleBarrier& Barrier : State.Barriers)
			{
				if (Barrier.Integrity < 1.0f && (!Worst || (Barrier.bPost && !Worst->bPost)
					|| (Barrier.bPost == Worst->bPost && Barrier.Integrity < Worst->Integrity)))
				{
					Worst = &Barrier;
				}
			}

			if (!Worst)
			{
				break;
			}

			if (State.Stock.Take(CycleItems::Material, 1).Count == 0)
			{
				if (Spent == 0)
				{
					Tell(State, ECycleNote::NoMaterial, Who.Name);
					return;
				}

				break;
			}

			Worst->Integrity = FMath::Min(1.0f, Worst->Integrity + Share);

			// A sliver missing is not worth another plank.
			if (Worst->Integrity > 0.99f)
			{
				Worst->Integrity = 1.0f;
			}

			++Spent;
		}

		Tell(State, Spent > 0 ? ECycleNote::Repaired : ECycleNote::NothingToRepair, Who.Name, Spent);
	}

	void Heal(FCycleState& State, const FCycleSurvivor& Who, const FCycleNumbers& Numbers, TSet<int32>& Treated)
	{
		// Whoever was bitten first, once a day each. Not whoever is nearest to
		// the end: the choice would tell.
		FCycleSurvivor* Patient = nullptr;

		for (FCycleSurvivor& Each : State.Group)
		{
			if (Each.bInfected && !Treated.Contains(Each.Id) && (!Patient || Each.BittenOn < Patient->BittenOn))
			{
				Patient = &Each;
			}
		}

		if (!Patient)
		{
			Tell(State, ECycleNote::NobodyInfected, Who.Name);
			return;
		}

		if (State.Stock.Take(CycleItems::Medicine, 1).Count == 0)
		{
			Tell(State, ECycleNote::NoMedicine, Who.Name);
			return;
		}

		const float Days = FMath::Max(0.0f, Numbers.MedicineDays + (Who.Intelligence - 2) * Numbers.MedicinePerIntelligence);

		Patient->DaysLeft += Days;
		Treated.Add(Patient->Id);

		Tell(State, ECycleNote::Treated, Who.Name, 0.0f, Patient->Name);
	}

	// Everybody who stayed does what the board says, and is free again.
	void DoTasks(FCycleState& State, const FCycleNumbers& Numbers)
	{
		TSet<int32> Treated;

		// The board's order, whatever the group's: material and medicine never
		// depend on who joined first. Copies: healing changes the group.
		const TArray<FCycleSurvivor> Group = State.Group;

		for (const ECycleTask Task : { ECycleTask::Repair, ECycleTask::Heal, ECycleTask::Research, ECycleTask::Rest })
		{
			for (const FCycleSurvivor& Who : Group)
			{
				if (Who.Task != Task)
				{
					continue;
				}

				switch (Task)
				{
				case ECycleTask::Repair:
					Repair(State, Who, Numbers);
					break;

				case ECycleTask::Heal:
					Heal(State, Who, Numbers, Treated);
					break;

				case ECycleTask::Research:
				{
					const float Made = FMath::Min(Who.Intelligence * Numbers.ResearchPerIntelligence, Numbers.ResearchGoal - State.Research);
					State.Research += Made;
					Tell(State, ECycleNote::Researched, Who.Name, Made);
					break;
				}

				default:
					Tell(State, ECycleNote::Rested, Who.Name);
					break;
				}
			}
		}

		for (FCycleSurvivor& Each : State.Group)
		{
			Each.Task = ECycleTask::Rest;
			Each.Place = NAME_None;
		}

		State.Controlled = 0;

		State.Phase = ECyclePhase::Preparation;
	}

	// Back to the depot, from whoever wore it.
	void TakeOff(FCycleState& State, FCycleSurvivor& Who)
	{
		if (Who.bSafeguard)
		{
			State.Stock.Add(CycleItems::Safeguard, 1, Who.SafeguardWear);

			Who.bSafeguard = false;
			Who.SafeguardWear.Reset();
		}
	}

	bool PutOn(FCycleState& State, FCycleSurvivor& Who)
	{
		const FCycleItem Taken = Who.bSafeguard ? FCycleItem() : State.Stock.Take(CycleItems::Safeguard, 1);

		if (Taken.Count == 0)
		{
			return false;
		}

		Who.bSafeguard = true;
		Who.SafeguardWear = Taken.Wear;

		return true;
	}

	// The player goes out as this person from now on, or as nobody with 0.
	void Drive(FCycleState& State, int32 Survivor, const FCycleNumbers& Numbers)
	{
		if (State.Controlled == Survivor)
		{
			return;
		}

		if (FCycleSurvivor* Before = State.Find(State.Controlled))
		{
			// What protects them goes back on.
			if (const FCycleItem Packed = Before->bSafeguard ? FCycleItem() : State.Backpack.Take(CycleItems::Safeguard, 1); Packed.Count > 0)
			{
				Before->bSafeguard = true;
				Before->SafeguardWear = Packed.Wear;
			}
		}

		State.Controlled = Survivor;

		// A weaker back leaves behind what does not fit.
		while (CycleRules::CountPacked(State) > CycleRules::GetBackpackLimit(State, Numbers) && CycleRules::Unpack(State, State.Backpack.Items.Last().Id))
		{
		}

		// What protects them goes along, where everybody can see it, before anything else.
		if (FCycleSurvivor* Now = State.Find(Survivor); Now && Now->bSafeguard)
		{
			while (CycleRules::CountPacked(State) >= CycleRules::GetBackpackLimit(State, Numbers) && CycleRules::Unpack(State, State.Backpack.Items.Last().Id))
			{
			}

			State.Backpack.Add(CycleItems::Safeguard, 1, Now->SafeguardWear);

			Now->bSafeguard = false;
			Now->SafeguardWear.Reset();
		}
	}

	// Somebody is back from the city, or lies there with Had. Whoever comes back
	// closes the place, with everything still in it.
	FCycleBody* ComeBack(FCycleState& State, int32 Id, bool bDied, bool bBitten, const FCycleStock& Had, const FCycleNumbers& Numbers)
	{
		FCycleSurvivor* Who = State.Find(Id);
		const FString Name = Who->Name;
		const FName Place = Who->Place;

		if (bDied)
		{
			FCycleBody& Body = State.OpenBuilding(Place).Bodies.AddDefaulted_GetRef();
			Body.Survivor = Id;
			Body.Name = Name;
			Body.Look = Who->Look;
			Body.Items = Had;

			if (Who->bSafeguard)
			{
				Body.Items.Add(CycleItems::Safeguard, 1, Who->SafeguardWear);
			}

			if (!Who->Weapon.IsNone())
			{
				Body.Items.Add(Who->Weapon, 1);
				State.Weapons.Take(Who->Weapon, 1);
			}

			State.Group.RemoveAll([Id](const FCycleSurvivor& Each) { return Each.Id == Id; });

			Tell(State, ECycleNote::DiedOutside, Name);
			return &Body;
		}

		// Whoever does not come back tells nobody what is there.
		if (!Place.IsNone())
		{
			State.Visited.AddUnique(Place);
			State.Buildings.RemoveAll([Place](const FCycleBuilding& Each) { return Each.Place == Place; });
		}

		if (bBitten)
		{
			CycleRules::Bite(State, Id, Numbers);
		}

		Tell(State, bBitten ? ECycleNote::BittenOutside : ECycleNote::Returned, Name);

		return nullptr;
	}

	// To the depot, but for the weapons, which are counted apart.
	void PutAway(FCycleState& State, FCycleStock Brought, const FCycleNumbers& Numbers)
	{
		for (const FName Weapon : Numbers.Weapons)
		{
			State.Weapons.Add(Weapon, Brought.Take(Weapon, Brought.Get(Weapon)).Count);
		}

		State.Stock.AddAll(Brought);
	}

	// Everybody who went without the player.
	void EndOutings(FCycleState& State, const FCycleNumbers& Numbers)
	{
		for (const FCycleOuting& Each : TArray<FCycleOuting>(MoveTemp(State.Outings)))
		{
			const FCycleSurvivor* Who = State.Find(Each.Survivor);

			if (!Who)
			{
				continue;
			}

			const FString Name = Who->Name;

			if (Each.bDied)
			{
				ComeBack(State, Each.Survivor, true, false, Each.Found, Numbers);

				// It is with them, and no longer in the crates.
				FCycleBuilding& Building = State.OpenBuilding(Each.Place);
				Building.Taken.AddAll(Each.Found);
				Building.Due.AddAll(Each.Found);

				continue;
			}

			FCycleStock Brought = Each.Found;

			if (const FCycleBuilding* Building = Each.bFoundBodies ? State.FindBuilding(Each.Place) : nullptr)
			{
				for (const FCycleBody& Body : TArray<FCycleBody>(Building->Bodies))
				{
					Brought.AddAll(Body.Items);

					Tell(State, ECycleNote::FoundBody, Name, 0, Body.Name);
				}
			}

			ComeBack(State, Each.Survivor, false, Each.bBitten, FCycleStock(), Numbers);

			if (FCycleSurvivor* Back = State.Find(Each.Survivor); Back && Each.bSaved)
			{
				Back->bSafeguard = false;
				Back->SafeguardWear.Reset();

				Tell(State, ECycleNote::Spent, FString(), 1, CycleItems::Safeguard.ToString());
			}

			PutAway(State, Brought, Numbers);

			for (const FCycleItem& Item : Brought.Items)
			{
				Tell(State, ECycleNote::Found, Name, Item.Count, Item.Id.ToString());
			}
		}

		State.Outings.Reset();
	}

	// Provisional, until the shelter can move to another city: with every place
	// visited, all of them are there again, and other buildings. One where
	// somebody lies is not renewed, nor waited for: it stays as it was left until
	// somebody comes back from it. This function and its one call are the whole of
	// the rule.
	void RenewCity(FCycleState& State, const FCycleNumbers& Numbers)
	{
		if (!Numbers.City.ContainsByPredicate([&State](const FCyclePlace& Each) { return !CycleRules::IsVisited(State, Each.Id) && !State.HasBody(Each.Id); }))
		{
			State.Visited.Reset();
		}
	}

	void EndCampaignIfAlone(FCycleState& State)
	{
		if (State.Group.IsEmpty())
		{
			State.Phase = ECyclePhase::Over;
		}
	}
}

FCycleNumbers::FCycleNumbers()
{
	const auto Starter = [this](const TCHAR* Name, int32 Look, int32 Strength, int32 Dexterity, int32 Intelligence, int32 Skill, int32 Resistance, FName Weapon)
	{
		FCycleStarter& New = Starters.AddDefaulted_GetRef();
		New.Name = Name;
		New.Look = Look;
		New.Strength = Strength;
		New.Dexterity = Dexterity;
		New.Intelligence = Intelligence;
		New.Skill = Skill;
		New.Resistance = Resistance;
		New.Weapon = Weapon;
	};

	const FName Shotgun(TEXT("Shotgun"));

	Starter(TEXT("Marcus"), 0, 4, 2, 2, 2, 3, Shotgun);
	Starter(TEXT("Nolan"), 1, 2, 4, 2, 2, 2, Shotgun);
	Starter(TEXT("Elias"), 2, 2, 2, 3, 4, 2, NAME_None);

	StartWeapons = { { Shotgun, 2 } };
	Weapons = { Shotgun };

	Crates.SetNum(4);
	Crates.Add({ 3, 1.25f, 1.5f });
	Crates.Add({ 4, 1.5f, 2.5f });

	const auto Place = [this](const TCHAR* Id, const FText& Name, double X, double Y, float Difficulty, int32 Zombies, const TArray<FName>& Likely, const TMap<FName, int32>& Holds)
	{
		FCyclePlace& New = City.AddDefaulted_GetRef();
		New.Id = Id;
		New.Name = Name;
		New.Map = FVector2D(X, Y);
		New.Difficulty = Difficulty;
		New.Zombies = Zombies;
		New.Likely = Likely;
		New.Holds = Holds;
	};

	using namespace CycleItems;

	Place(TEXT("Pharmacy"), LOCTEXT("Pharmacy", "Pharmacy"), 177.0, 168.0, 0.6f, 7, { Medicine }, { { Medicine, 3 }, { Food, 2 }, { Material, 2 } });
	Place(TEXT("Market"), LOCTEXT("Market", "Market"), 840.0, 325.0, 0.4f, 5, { Food, Material }, { { Food, 8 }, { Material, 6 }, { Shells, 2 } });
	Place(TEXT("Workshop"), LOCTEXT("Workshop", "Workshop"), 1147.0, 138.0, 0.2f, 2, { Material }, { { Material, 12 }, { Shells, 3 }, { Food, 1 } });
	Place(TEXT("School"), LOCTEXT("School", "School"), 140.0, 675.0, 0.15f, 3, { Material }, { { Material, 8 }, { Food, 3 }, { Medicine, 1 } });
	Place(TEXT("Houses"), LOCTEXT("Houses", "Houses"), 459.0, 820.0, 0.35f, 4, { Food }, { { Food, 6 }, { Material, 3 }, { Shells, 4 } });
	Place(TEXT("PoliceStation"), LOCTEXT("PoliceStation", "Police"), 995.0, 735.0, 0.65f, 9, { Shells }, { { Shells, 26 }, { Material, 3 }, { Medicine, 1 }, { Food, 1 } });
}

FCycleState CycleRules::NewCampaign(const FCycleNumbers& Numbers, int32 Luck)
{
	FCycleState State;

	State.Luck = Luck;

	for (const FCycleStarter& Starter : Numbers.Starters)
	{
		FCycleSurvivor& New = State.Group.AddDefaulted_GetRef();
		New.Id = State.NextId++;
		New.Name = Starter.Name;
		New.Look = Starter.Look;
		New.Strength = Starter.Strength;
		New.Dexterity = Starter.Dexterity;
		New.Intelligence = Starter.Intelligence;
		New.Skill = Starter.Skill;
		New.Resistance = Starter.Resistance;
		New.Weapon = Starter.Weapon;

		State.NamesUsed.Add(New.Name);
	}

	for (const TPair<FName, int32>& Each : Numbers.StartWeapons)
	{
		State.Weapons.Add(Each.Key, Each.Value);
	}

	State.Stock.Add(CycleItems::Material, Numbers.StartMaterial);
	State.Stock.Add(CycleItems::Shells, Numbers.StartShells);
	State.Stock.Add(CycleItems::Medicine, Numbers.StartMedicine);
	State.Stock.Add(CycleItems::Food, Numbers.StartFood);
	State.Stock.Add(CycleItems::Safeguard, Numbers.StartSafeguards);

	return State;
}

// ---------------------------------------------------------------------------
// Morning
// ---------------------------------------------------------------------------

bool CycleRules::IsTaskOpen(ECycleTask Task)
{
	return Task != ECycleTask::Vehicle;
}

const FCyclePlace* CycleRules::FindPlace(FName Place, const FCycleNumbers& Numbers)
{
	return Numbers.City.FindByPredicate([Place](const FCyclePlace& Each) { return Each.Id == Place; });
}

bool CycleRules::IsVisited(const FCycleState& State, FName Place)
{
	return State.Visited.Contains(Place);
}

bool CycleRules::Send(FCycleState& State, int32 Survivor, FName Place, const FCycleNumbers& Numbers)
{
	FCycleSurvivor* Who = State.Find(Survivor);

	if (State.Phase != ECyclePhase::Morning || !Who || !FindPlace(Place, Numbers) || IsVisited(State, Place))
	{
		return false;
	}

	bool bDrive = false;

	if (const FCycleSurvivor* There = State.FindAt(Place); There && There != Who)
	{
		// The player goes there all the same, as whoever goes instead.
		bDrive = There->Id == State.Controlled;

		SetTask(State, There->Id, ECycleTask::Rest, Numbers);
	}

	bDrive |= !State.Group.ContainsByPredicate([](const FCycleSurvivor& Each) { return Each.Task == ECycleTask::Leave; });

	Who->Task = ECycleTask::Leave;
	Who->Place = Place;

	if (bDrive)
	{
		Drive(State, Survivor, Numbers);
	}

	return true;
}

bool CycleRules::Control(FCycleState& State, int32 Survivor, const FCycleNumbers& Numbers)
{
	const FCycleSurvivor* Who = State.Find(Survivor);

	if (State.Phase != ECyclePhase::Morning || !Who || Who->Task != ECycleTask::Leave)
	{
		return false;
	}

	Drive(State, State.Controlled == Survivor ? 0 : Survivor, Numbers);

	return true;
}

bool CycleRules::SetTask(FCycleState& State, int32 Survivor, ECycleTask Task, const FCycleNumbers& Numbers)
{
	FCycleSurvivor* Who = State.Find(Survivor);

	if (State.Phase != ECyclePhase::Morning || !Who || !IsTaskOpen(Task) || Task == ECycleTask::Leave)
	{
		return false;
	}

	if (State.Controlled == Survivor)
	{
		Drive(State, 0, Numbers);
	}

	Who->Task = Task;
	Who->Place = NAME_None;

	return true;
}

bool CycleRules::CanPack(FName Item)
{
	return Item != CycleItems::Material && Item != CycleItems::Shells && Item != CycleItems::Medicine && Item != CycleItems::Food;
}

int32 CycleRules::CountPacked(const FCycleState& State)
{
	int32 Count = 0;

	for (const FCycleItem& Item : State.Backpack.Items)
	{
		Count += Item.Count;
	}

	return Count;
}

int32 CycleRules::GetBackpackLimit(const FCycleState& State, const FCycleNumbers& Numbers)
{
	const FCycleSurvivor* Who = State.FindLeaver();

	return Numbers.BackpackLimit + (Who && Who->Strength >= Numbers.BackpackStrength ? 1 : 0);
}

bool CycleRules::Pack(FCycleState& State, FName Item, const FCycleNumbers& Numbers)
{
	if (State.Phase != ECyclePhase::Morning || !CanPack(Item) || CountPacked(State) >= GetBackpackLimit(State, Numbers))
	{
		return false;
	}

	const FCycleItem Taken = State.Stock.Take(Item, 1);

	State.Backpack.Add(Item, Taken.Count, Taken.Wear);

	return Taken.Count > 0;
}

bool CycleRules::Unpack(FCycleState& State, FName Item)
{
	if (State.Phase != ECyclePhase::Morning)
	{
		return false;
	}

	const FCycleItem Taken = State.Backpack.Take(Item, 1);

	State.Stock.Add(Item, Taken.Count, Taken.Wear);

	return Taken.Count > 0;
}

bool CycleRules::StartDay(FCycleState& State, const FCycleNumbers& Numbers)
{
	if (State.Phase != ECyclePhase::Morning)
	{
		return false;
	}

	State.Lines.Reset();
	State.Outings.Reset();

	// Once, and saved: loading does not change what happens to them.
	FRandomStream Random(State.Luck);

	for (const FCycleSurvivor& Each : State.Group)
	{
		const FCyclePlace* Place = Each.Task == ECycleTask::Leave && Each.Id != State.Controlled ? FindPlace(Each.Place, Numbers) : nullptr;

		if (Place)
		{
			State.Outings.Add(GoAlone(Each, *Place, Numbers, Random, State.FindBuilding(Place->Id)));
		}
	}

	State.Luck = Random.GetCurrentSeed();

	if (State.FindLeaver())
	{
		State.Phase = ECyclePhase::Excursion;

		return true;
	}

	// The player stays, and what was packed too.
	State.Stock.AddAll(State.Backpack);
	State.Backpack = FCycleStock();

	EndOutings(State, Numbers);
	DoTasks(State, Numbers);
	EndCampaignIfAlone(State);

	return true;
}

// ---------------------------------------------------------------------------
// Excursion
// ---------------------------------------------------------------------------

namespace
{
	// Above the usual, on the excursion's scale. Below it, negative.
	float GetPoints(int32 Attribute, const FCycleNumbers& Numbers)
	{
		return (Attribute - 2) * Numbers.ExcursionAttributeScale;
	}

	bool IsRare(FName Item)
	{
		return Item == CycleItems::Medicine || Item == CycleItems::Safeguard;
	}
}

FExcursionAptitude CycleRules::GetAptitude(const FCycleSurvivor& Survivor, const FCycleNumbers& Numbers)
{
	const float Dexterity = GetPoints(Survivor.Dexterity, Numbers);
	const float Skill = GetPoints(Survivor.Skill, Numbers);

	FExcursionAptitude Aptitude;
	Aptitude.StepLoudness = 1.0f - FMath::Min(Numbers.DexterityMost, Dexterity * Numbers.StepPerDexterity);
	Aptitude.SightConfirm = 1.0f + FMath::Min(Numbers.DexterityMost, Dexterity * Numbers.ConfirmPerDexterity);
	Aptitude.DoorLoudness = 1.0f - FMath::Min(Numbers.DoorMost, Skill * Numbers.DoorPerSkill);
	Aptitude.ExtraStrikes = FMath::Max(0, FMath::FloorToInt32(Skill / FMath::Max(1, Numbers.SkillPerStrike)));
	Aptitude.Skill = Survivor.Skill;

	return Aptitude;
}

float CycleRules::GetFindScale(int32 Intelligence, bool bRare, const FCycleNumbers& Numbers)
{
	return FMath::Max(0.0f, 1.0f + GetPoints(Intelligence, Numbers) * Numbers.FindPerIntelligence * (bRare ? Numbers.FindRare : 1.0f));
}

TMap<FName, int32> CycleRules::FindIn(const FCyclePlace& Place, int32 Intelligence, const FCycleNumbers& Numbers, FRandomStream& Random)
{
	TMap<FName, int32> Found;

	for (const TPair<FName, int32>& Each : Place.Holds)
	{
		const float Scaled = Each.Value * GetFindScale(Intelligence, IsRare(Each.Key), Numbers);

		// Rounded one way or the other as often as makes it fair. The usual
		// comes out whole: exactly what the place holds.
		Found.Add(Each.Key, FMath::FloorToInt32(Scaled + Random.FRand() * 0.999f));
	}

	return Found;
}

float CycleRules::GetOpenShare(int32 Skill, const FCycleNumbers& Numbers)
{
	float Open = 0.0f;
	float All = 0.0f;

	for (const FCycleCrate& Each : Numbers.Crates)
	{
		All += Each.Share;
		Open += Skill >= Each.Skill ? Each.Share : 0.0f;
	}

	return All > 0.0f ? Open / All : 1.0f;
}

float CycleRules::GetBodyOdds(int32 Intelligence, const FCyclePlace& Place, const FCycleNumbers& Numbers)
{
	return FMath::Clamp(Numbers.BodyOdds + (Intelligence - 2) * Numbers.BodyOddsPerIntelligence - Place.Zombies * Numbers.BodyOddsPerZombie, 0.05f, 0.95f);
}

FCycleOuting CycleRules::GoAlone(const FCycleSurvivor& Survivor, const FCyclePlace& Place, const FCycleNumbers& Numbers, FRandomStream& Random, const FCycleBuilding* Before)
{
	FCycleOuting Outing;
	Outing.Survivor = Survivor.Id;
	Outing.Place = Place.Id;

	// As many draws whatever happens.
	const float Trouble = Random.FRand();
	const float Fate = Random.FRand();
	const float Fortune = Random.FRand();

	if (Trouble < Place.Difficulty * ScaleByAttribute(Survivor.Dexterity, Numbers.RiskAtFourDexterity))
	{
		Outing.bSaved = Survivor.bSafeguard;
		Outing.bDied = !Outing.bSaved && Fate < Numbers.DeathShare + (Survivor.bInfected ? Numbers.DeathShareInfected : 0.0f);
		Outing.bBitten = !Outing.bSaved && !Outing.bDied;
	}

	const float Way = FMath::Lerp(Fortune, (FMath::Clamp(Survivor.Strength, 1, 5) - 1) / 4.0f, Numbers.YieldByStrength);
	const float Share = FMath::Lerp(Numbers.YieldLeast, Numbers.YieldMost, Way) * GetOpenShare(Survivor.Skill, Numbers);

	for (const TPair<FName, int32>& Each : Place.Holds)
	{
		// Rounded one way or the other as often as makes it fair.
		const int32 Left = Before ? FMath::Max(0, Each.Value - Before->Taken.Get(Each.Key)) : Each.Value;
		const int32 Count = FMath::FloorToInt32(Left * Share * GetFindScale(Survivor.Intelligence, IsRare(Each.Key), Numbers) + Random.FRand());

		if (Count > 0 && Left > 0)
		{
			Outing.Found.Add(Each.Key, Count);
		}
	}

	if (Before && !Before->Bodies.IsEmpty())
	{
		const bool bFound = Random.FRand() < GetBodyOdds(Survivor.Intelligence, Place, Numbers);

		Outing.bFoundBodies = bFound && !Outing.bDied;
	}

	return Outing;
}

int32 CycleRules::CountHeads(const FCyclePlace& Place, const FCycleNumbers& Numbers)
{
	return FMath::Clamp(FMath::DivideAndRoundUp(Place.Zombies, FMath::Max(1, Numbers.ZombiesPerHead)), 1, 3);
}

TArray<FCycleStock> CycleRules::ShareOut(const TMap<FName, int32>& Holds, TConstArrayView<FCycleCrate> Crates, FRandomStream& Random)
{
	TArray<FCycleStock> Shares;
	Shares.SetNum(Crates.Num());

	// How full each one is, every kind counting the same, against its share.
	TArray<float> Full;
	Full.SetNumZeroed(Crates.Num());

	for (const TPair<FName, int32>& Each : Shares.IsEmpty() ? TMap<FName, int32>() : Holds)
	{
		// In a few handfuls, each in the emptiest: none is left with nothing
		// while there are enough of them.
		const int32 Handful = FMath::Max(1, FMath::DivideAndRoundUp(Each.Value, FMath::Max(1, Crates.Num() - 1)));

		for (int32 Left = Each.Value; Left > 0;)
		{
			const int32 Count = FMath::Min(Left, Random.RandRange(FMath::Max(1, Handful - 1), Handful + 1));

			int32 Best = 0;

			for (int32 Index = 1; Index < Crates.Num(); ++Index)
			{
				if (Full[Index] < Full[Best] || (Full[Index] == Full[Best] && Crates[Index].Share > Crates[Best].Share))
				{
					Best = Index;
				}
			}

			Shares[Best].Add(Each.Key, Count);
			Full[Best] += static_cast<float>(Count) / Each.Value / FMath::Max(0.01f, Crates[Best].Share);

			Left -= Count;
		}
	}

	return Shares;
}

void CycleRules::Gather(TArray<FCycleStock>& Shares, int32 Into, TConstArrayView<FName> Likely, float Part)
{
	if (!Shares.IsValidIndex(Into))
	{
		return;
	}

	for (const FName Item : Likely)
	{
		int32 All = 0;

		for (const FCycleStock& Each : Shares)
		{
			All += Each.Get(Item);
		}

		int32 Missing = FMath::CeilToInt32(All * Part) - Shares[Into].Get(Item);

		for (int32 Index = Shares.Num() - 1; Index >= 0 && Missing > 0; --Index)
		{
			if (Index != Into)
			{
				const FCycleItem Moved = Shares[Index].Take(Item, Missing);

				Missing -= Moved.Count;

				if (Moved.Count > 0)
				{
					Shares[Into].Add(Item, Moved.Count, Moved.Wear);
				}
			}
		}
	}
}

int32 CycleRules::GetBuildingSeed(const FCycleState& State, FName Place)
{
	return static_cast<int32>(HashCombineFast(HashCombineFast(GetTypeHash(State.Luck), FCrc::StrCrc32(*Place.ToString())), GetTypeHash(State.Day)) & 0x7fffffff);
}

TArray<FCycleRescued> CycleRules::MakeRescued(const FCycleState& State, const TArray<FString>& Names)
{
	static const TCHAR* const Pool[] = { TEXT("Ruth"), TEXT("Owen"), TEXT("Clara"), TEXT("Victor"), TEXT("Irene"), TEXT("Samuel"),
		TEXT("Dora"), TEXT("Hugo"), TEXT("Nina"), TEXT("Walter"), TEXT("Lena"), TEXT("Oscar"), TEXT("Edith"), TEXT("Felix"), TEXT("Greta"), TEXT("Arthur") };

	TArray<FString> Used = State.NamesUsed;
	TArray<FCycleRescued> Rescued;

	for (const FString& Asked : Names)
	{
		FCycleRescued& New = Rescued.AddDefaulted_GetRef();
		New.Name = Asked;

		for (int32 Index = 0; New.Name.IsEmpty() || Used.Contains(New.Name); ++Index)
		{
			// Past the end of the pool there are namesakes.
			New.Name = Index < UE_ARRAY_COUNT(Pool) ? FString(Pool[Index])
				: FString::Printf(TEXT("%s %d"), Pool[Index % UE_ARRAY_COUNT(Pool)], Index / UE_ARRAY_COUNT(Pool) + 1);
		}

		Used.Add(New.Name);

		// Good at one thing and fair at another, as the first three are.
		FRandomStream Random(FCrc::StrCrc32(*New.Name));

		int32* const Attributes[] = { &New.Strength, &New.Dexterity, &New.Intelligence, &New.Skill, &New.Resistance };

		const int32 First = Random.RandRange(0, 4);

		*Attributes[First] += 2;
		*Attributes[(First + Random.RandRange(1, 4)) % 5] += Random.RandRange(0, 1);
	}

	return Rescued;
}

bool CycleRules::ApplyExcursion(FCycleState& State, const FCycleExcursionResult& Result, const FCycleNumbers& Numbers)
{
	const FCycleSurvivor* Leaver = State.FindLeaver();

	if (State.Phase != ECyclePhase::Excursion || !Leaver)
	{
		return false;
	}

	State.Lines.Reset();

	const int32 Id = Leaver->Id;
	const FString Name = Leaver->Name;

	const FName Place = Leaver->Place;

	const FCycleStock Taken = State.Backpack;
	State.Backpack = FCycleStock();

	if (Result.bDied)
	{
		FCycleBuilding& Building = State.OpenBuilding(Place);

		// Of what they found, what came out of the crates and not from whoever lay there.
		FCycleStock Collected = Result.Brought.Without(Taken);

		if (!Result.Building.Plan.IsEmpty())
		{
			FCycleStock Before, After;

			for (const FCycleBody& Each : Building.Bodies)
			{
				Before.AddAll(Each.Items);
			}

			for (const FCycleBody& Each : Result.Building.Bodies)
			{
				After.AddAll(Each.Items);
			}

			// Some of it may have ended on whoever lay there.
			FCycleStock Found = Result.Brought;
			Found.AddAll(After.Without(Before));

			Collected = Found.Without(Taken).Without(Before.Without(After));

			Building.Plan = Result.Building.Plan;
			Building.Left = Result.Building.Left;
			Building.Bodies = Result.Building.Bodies;
			Building.Due = FCycleStock();
		}
		else
		{
			Building.Due.AddAll(Collected);
		}

		Building.Taken.AddAll(Collected);
	}

	if (FCycleBody* Body = ComeBack(State, Id, Result.bDied, Result.bBitten, Result.Brought, Numbers); Body && !Result.Building.Plan.IsEmpty())
	{
		Body->bPlaced = true;
		Body->At = Result.At;
		Body->Yaw = Result.Yaw;
	}

	if (!Result.bDied)
	{
		PutAway(State, Result.Brought, Numbers);

		// What protected them out there stays on them.
		if (Result.Brought.Get(CycleItems::Safeguard) > 0)
		{
			PutOn(State, *State.Find(Id));
		}

		for (const FCycleItem& Item : Result.Brought.Items)
		{
			// What went out and came back was not found.
			if (const int32 Found = Item.Count - Taken.Get(Item.Id); Found > 0)
			{
				Tell(State, ECycleNote::Found, Name, Found, Item.Id.ToString());
			}
		}
	}

	// Before anybody new: a place left empty has room.
	EndOutings(State, Numbers);

	if (!Result.bDied)
	{
		for (const FCycleRescued& Each : Result.Rescued)
		{
			if (State.Group.Num() >= Numbers.GroupLimit)
			{
				Tell(State, ECycleNote::GroupFull, Each.Name);
				continue;
			}

			FCycleSurvivor& New = State.Group.AddDefaulted_GetRef();
			New.Id = State.NextId++;
			New.Name = Each.Name;
			New.Look = New.Id - 1;

			State.NamesUsed.AddUnique(New.Name);
			New.Strength = FMath::Clamp(Each.Strength, 1, 5);
			New.Dexterity = FMath::Clamp(Each.Dexterity, 1, 5);
			New.Intelligence = FMath::Clamp(Each.Intelligence, 1, 5);
			New.Skill = FMath::Clamp(Each.Skill, 1, 5);
			New.Resistance = FMath::Clamp(Each.Resistance, 1, 5);

			// Did not have a turn at the board.
			New.Task = ECycleTask::Leave;

			Tell(State, ECycleNote::Joined, Each.Name);
		}
	}

	DoTasks(State, Numbers);
	EndCampaignIfAlone(State);

	return true;
}

// ---------------------------------------------------------------------------
// Preparation
// ---------------------------------------------------------------------------

int32 CycleRules::MountCost(ECycleMount Kind, const FCycleNumbers& Numbers)
{
	return Kind == ECycleMount::Trap ? Numbers.TrapCost : Numbers.ChargeCost;
}

bool CycleRules::Mount(FCycleState& State, FName Point, ECycleMount Kind, int32 Uses, const FCycleNumbers& Numbers)
{
	const int32 Cost = MountCost(Kind, Numbers);

	if (State.Phase != ECyclePhase::Preparation || State.FindMounted(Point) || State.Stock.Get(CycleItems::Material) < Cost)
	{
		return false;
	}

	State.Stock.Take(CycleItems::Material, Cost);

	FCycleMounted& New = State.Mounted.AddDefaulted_GetRef();
	New.Point = Point;
	New.Kind = Kind;
	New.UsesLeft = Uses;

	return true;
}

bool CycleRules::Unmount(FCycleState& State, FName Point, int32 FullUses, const FCycleNumbers& Numbers)
{
	const FCycleMounted* Mounted = State.FindMounted(Point);

	if (State.Phase != ECyclePhase::Preparation || !Mounted)
	{
		return false;
	}

	if (Mounted->UsesLeft >= FullUses)
	{
		State.Stock.Add(CycleItems::Material, MountCost(Mounted->Kind, Numbers));
	}

	State.Mounted.RemoveAll([Point](const FCycleMounted& Each) { return Each.Point == Point; });

	return true;
}

int32 CycleRules::CountFree(const FCycleState& State, FName Weapon)
{
	int32 Free = State.Weapons.Get(Weapon);

	for (const FCycleSurvivor& Each : State.Group)
	{
		Free -= Each.Weapon == Weapon ? 1 : 0;
	}

	return FMath::Max(0, Free);
}

bool CycleRules::ChangeWeapon(FCycleState& State, int32 Survivor)
{
	FCycleSurvivor* Who = State.Find(Survivor);

	if (State.Phase != ECyclePhase::Preparation || !Who)
	{
		return false;
	}

	const TArray<FCycleItem>& Owned = State.Weapons.Items;

	const int32 At = Owned.IndexOfByPredicate([Who](const FCycleItem& Each) { return Each.Id == Who->Weapon; });

	FName Next;

	for (int32 Index = At + 1; Index < Owned.Num() && Next.IsNone(); ++Index)
	{
		Next = CountFree(State, Owned[Index].Id) > 0 ? Owned[Index].Id : FName();
	}

	if (Next == Who->Weapon)
	{
		return false;
	}

	Who->Weapon = Next;

	return true;
}

bool CycleRules::HasSafeguard(const FCycleState& State, const FCycleSurvivor& Survivor)
{
	return Survivor.bSafeguard || (Survivor.Id == State.Controlled && State.Phase == ECyclePhase::Morning && State.Backpack.Get(CycleItems::Safeguard) > 0);
}

bool CycleRules::ToggleSafeguard(FCycleState& State, int32 Survivor, const FCycleNumbers& Numbers)
{
	FCycleSurvivor* Who = State.Find(Survivor);

	if (!Who || (State.Phase != ECyclePhase::Morning && State.Phase != ECyclePhase::Preparation))
	{
		return false;
	}

	if (Who->bSafeguard)
	{
		TakeOff(State, *Who);
		return true;
	}

	if (State.Phase == ECyclePhase::Morning && Who->Id == State.Controlled)
	{
		return HasSafeguard(State, *Who) ? Unpack(State, CycleItems::Safeguard) : Pack(State, CycleItems::Safeguard, Numbers);
	}

	return PutOn(State, *Who);
}

bool CycleRules::SetPost(FCycleState& State, int32 Survivor, FName Post)
{
	FCycleSurvivor* Who = State.Find(Survivor);

	if (State.Phase != ECyclePhase::Preparation || !Who)
	{
		return false;
	}

	for (FCycleSurvivor& Each : State.Group)
	{
		if (Each.Id != Survivor && !Post.IsNone() && Each.Post == Post)
		{
			Each.Post = Who->Post;
			Each.bPatrol = Who->bPatrol;
		}
	}

	Who->Post = Post;
	Who->bPatrol = Post.IsNone();

	return true;
}

bool CycleRules::StartNight(FCycleState& State)
{
	if (State.Phase != ECyclePhase::Preparation)
	{
		return false;
	}

	State.Phase = ECyclePhase::Night;
	State.Lines.Reset();

	return true;
}

// ---------------------------------------------------------------------------
// Night and dawn
// ---------------------------------------------------------------------------

bool CycleRules::TurnsTonight(const FCycleSurvivor& Survivor)
{
	return Survivor.bInfected && Survivor.DaysLeft <= 1.0f;
}

namespace
{
	float GetShareLeft(const FCycleSurvivor& Survivor, const FCycleNumbers& Numbers, float InfectionLoss, float HungerLoss)
	{

		return FMath::Max(Numbers.LeastPace, 1.0f - (Survivor.bInfected ? InfectionLoss : 0.0f) - Survivor.Hunger * HungerLoss);
	}
}

void CycleRules::Upgrade(FCycleState& State)
{
	// Version 1 knew the shotgun by these two, and by this same name on a body.
	const FName Shotgun(TEXT("Shotgun"));

	State.Weapons.Add(Shotgun, State.Shotguns_DEPRECATED);
	State.Shotguns_DEPRECATED = 0;

	for (FCycleSurvivor& Each : State.Group)
	{
		if (Each.bShotgun_DEPRECATED)
		{
			Each.Weapon = Shotgun;
			Each.bShotgun_DEPRECATED = false;
		}
	}
}

bool CycleRules::Mend(FCycleState& State, const FCycleNumbers& Numbers)
{
	// Places that are no more do not count.
	bool bMended = State.Visited.RemoveAll([&Numbers](FName Each) { return !FindPlace(Each, Numbers); }) > 0;

	for (FCycleSurvivor& Each : State.Group)
	{
		if (Each.Task != ECycleTask::Leave || FindPlace(Each.Place, Numbers))
		{
			continue;
		}

		bMended = true;

		// The player is out as them: there was only one, or the place is no more.
		if (State.Phase == ECyclePhase::Excursion && (State.Controlled == 0 || State.Controlled == Each.Id) && !Numbers.City.IsEmpty())
		{
			Each.Place = Numbers.City[0].Id;
			State.Controlled = Each.Id;
			continue;
		}

		Each.Task = ECycleTask::Rest;
		Each.Place = NAME_None;

		if (State.Controlled == Each.Id)
		{
			State.Controlled = 0;
		}
	}

	return bMended;
}

float CycleRules::GetPace(const FCycleSurvivor& Survivor, const FCycleNumbers& Numbers)
{
	return GetShareLeft(Survivor, Numbers, Numbers.InfectionMoveLoss, Numbers.HungerMoveLoss);
}

float CycleRules::GetHandling(const FCycleSurvivor& Survivor, const FCycleNumbers& Numbers)
{
	return GetShareLeft(Survivor, Numbers, Numbers.InfectionReloadLoss, Numbers.HungerReloadLoss);
}

float CycleRules::Draw(FCycleState& State)
{
	FRandomStream Random(State.Luck);

	const float Drawn = Random.FRand();

	State.Luck = Random.GetCurrentSeed();

	return Drawn;
}

void CycleRules::Bite(FCycleState& State, int32 Survivor, const FCycleNumbers& Numbers)
{
	FCycleSurvivor* Who = State.Find(Survivor);

	if (!Who || Who->bInfected)
	{
		return;
	}

	const int32 Kinds = FMath::Max(0, Numbers.InfectionDaysMost - Numbers.InfectionDaysLeast) + 1;

	Who->bInfected = true;
	Who->BittenOn = State.Day;
	Who->DaysLeft = Numbers.InfectionDaysLeast + FMath::Min(Kinds - 1, FMath::FloorToInt32(Draw(State) * Kinds))
		+ Who->Resistance / FMath::Max(1, Numbers.InfectionResistance);
}

float CycleRules::GetStamina(int32 Resistance, const FCycleNumbers& Numbers)
{
	return Numbers.Stamina + Resistance * Numbers.StaminaPerResistance;
}

int32 CycleRules::GetStarvationDays(const FCycleSurvivor& Survivor, const FCycleNumbers& Numbers)
{
	return Numbers.StarvationDays + Survivor.Resistance / FMath::Max(1, Numbers.StarvationResistance);
}

float CycleRules::ScaleByAttribute(int32 Attribute, float AtFour)
{
	return FMath::Max(0.1f, 1.0f + (AtFour - 1.0f) * (FMath::Clamp(Attribute, 1, 5) - 2) * 0.5f);
}

bool CycleRules::ApplyNight(FCycleState& State, const FCycleNightResult& Result, const FCycleNumbers& Numbers)
{
	if (State.Phase != ECyclePhase::Night)
	{
		return false;
	}

	State.Lines.Reset();

	// Safeguards broken tonight, whoever wore them and wherever they came from.
	const auto CountSafeguards = [&State]()
	{
		int32 Count = State.Stock.Get(CycleItems::Safeguard);

		for (const FCycleSurvivor& Each : State.Group)
		{
			Count += Each.bSafeguard ? 1 : 0;
		}

		return Count;
	};

	const int32 SafeguardsBefore = CountSafeguards();

	TArray<int32> TakenWear = State.Stock.Take(CycleItems::Safeguard, State.Stock.Get(CycleItems::Safeguard) - Result.SafeguardsLeft).Wear;

	for (FCycleSurvivor& Each : State.Group)
	{
		const bool bSame = Each.bSafeguard && !Result.Replaced.Contains(Each.Id);

		Each.bSafeguard = Result.Safeguarded.Contains(Each.Id);

		// One out of the depot comes as worn as it was there.
		if (!Each.bSafeguard || !bSame)
		{
			Each.SafeguardWear.Reset();

			if (Each.bSafeguard && !TakenWear.IsEmpty())
			{
				Each.SafeguardWear.Add(TakenWear.Pop());
			}
		}
	}

	const int32 SafeguardsBroken = SafeguardsBefore - CountSafeguards();

	const auto Lose = [&State](int32 Id, ECycleNote Note)
	{
		if (FCycleSurvivor* Who = State.Find(Id))
		{
			Tell(State, Note, Who->Name);
			TakeOff(State, *Who);

			State.Group.RemoveAll([Id](const FCycleSurvivor& Each) { return Each.Id == Id; });
		}
	};

	for (const int32 Id : Result.Turned)
	{
		Lose(Id, ECycleNote::Turned);
	}

	for (const int32 Id : Result.Dead)
	{
		Lose(Id, ECycleNote::DiedTonight);
	}

	// The night went by for whoever was already ill. A bite of tonight starts
	// counting tomorrow.
	for (FCycleSurvivor& Each : State.Group)
	{
		if (Each.bInfected)
		{
			Each.DaysLeft -= 1.0f;
		}
	}

	for (const int32 Id : Result.Bitten)
	{
		if (const FCycleSurvivor* Who = State.Find(Id))
		{
			Tell(State, ECycleNote::BittenTonight, Who->Name);

			Bite(State, Id, Numbers);
		}
	}

	if (!State.Group.IsEmpty())
	{
		Tell(State, ECycleNote::Survived, FString(), State.Day);
	}

	// --- The depot, as the night left it ---

	const auto Leave = [&State](FName Item, int32 Left)
	{
		if (const int32 Spent = State.Stock.Get(Item) - Left; Spent > 0)
		{
			State.Stock.Take(Item, Spent);

			Tell(State, ECycleNote::Spent, FString(), Spent, Item.ToString());
		}
	};

	for (const TPair<FName, int32>& Each : Result.AmmoLeft)
	{
		Leave(Each.Key, Each.Value);
	}

	Leave(CycleItems::Material, Result.MaterialLeft);

	if (SafeguardsBroken > 0)
	{
		Tell(State, ECycleNote::Spent, FString(), SafeguardsBroken, CycleItems::Safeguard.ToString());
	}

	State.Barriers = Result.Barriers;
	State.Mounted = Result.Mounted;

	int32 Fallen = 0;

	for (const FCycleBarrier& Barrier : State.Barriers)
	{
		Fallen += Barrier.Integrity <= 0.0f ? 1 : 0;
	}

	if (Fallen > 0)
	{
		Tell(State, ECycleNote::BarrierFell, FString(), Fallen);
	}

	// --- Food: the hungriest first ---

	TArray<int32> Order;

	for (const FCycleSurvivor& Each : State.Group)
	{
		Order.Add(Each.Id);
	}

	Order.StableSort([&State](int32 A, int32 B) { return State.Find(A)->Hunger > State.Find(B)->Hunger; });

	int32 Eaten = 0;

	for (const int32 Id : Order)
	{
		FCycleSurvivor* Who = State.Find(Id);

		if (State.Stock.Get(CycleItems::Food) >= Numbers.FoodPerPerson)
		{
			State.Stock.Take(CycleItems::Food, Numbers.FoodPerPerson);
			Eaten += Numbers.FoodPerPerson;
			Who->Hunger = 0;
			continue;
		}

		++Who->Hunger;

		if (Who->Hunger >= GetStarvationDays(*Who, Numbers))
		{
			Lose(Id, ECycleNote::Starved);
		}
		else
		{
			Tell(State, ECycleNote::WentHungry, Who->Name, Who->Hunger);
		}
	}

	if (Eaten > 0)
	{
		Tell(State, ECycleNote::Ate, FString(), Eaten);
	}

	if (!State.Group.IsEmpty())
	{
		Tell(State, ECycleNote::FoodLeft, FString(), State.Stock.Get(CycleItems::Food), FString::FromInt(State.Group.Num() * Numbers.FoodPerPerson));
	}


	++State.Day;
	State.Phase = ECyclePhase::Morning;

	RenewCity(State, Numbers);

	EndCampaignIfAlone(State);

	return true;
}

#undef LOCTEXT_NAMESPACE
