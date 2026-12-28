// Copyright Xyzto Works

#include "Cycle/CycleRules.h"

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
		}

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
	const auto Starter = [this](const TCHAR* Name, int32 Look, int32 Strength, int32 Dexterity, int32 Intelligence, int32 Skill, int32 Resistance, bool bShotgun)
	{
		FCycleStarter& New = Starters.AddDefaulted_GetRef();
		New.Name = Name;
		New.Look = Look;
		New.Strength = Strength;
		New.Dexterity = Dexterity;
		New.Intelligence = Intelligence;
		New.Skill = Skill;
		New.Resistance = Resistance;
		New.bShotgun = bShotgun;
	};

	Starter(TEXT("Marcus"), 0, 4, 2, 2, 2, 3, true);
	Starter(TEXT("Nolan"), 1, 2, 4, 2, 2, 2, true);
	Starter(TEXT("Elias"), 2, 2, 2, 3, 4, 2, false);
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
		New.bShotgun = Starter.bShotgun;

		State.NamesUsed.Add(New.Name);
	}

	State.Shotguns = Numbers.StartShotguns;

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

bool CycleRules::SetTask(FCycleState& State, int32 Survivor, ECycleTask Task, const FCycleNumbers& Numbers)
{
	FCycleSurvivor* Who = State.Find(Survivor);

	if (State.Phase != ECyclePhase::Morning || !Who || !IsTaskOpen(Task))
	{
		return false;
	}

	for (FCycleSurvivor& Each : State.Group)
	{
		if (Each.Task == ECycleTask::Leave && (Task == ECycleTask::Leave) != (Each.Id == Survivor))
		{
			Each.Task = ECycleTask::Rest;

			// Staying after all: what protects them goes back on.
			if (const FCycleItem Packed = Each.bSafeguard ? FCycleItem() : State.Backpack.Take(CycleItems::Safeguard, 1); Packed.Count > 0)
			{
				Each.bSafeguard = true;
				Each.SafeguardWear = Packed.Wear;
			}
		}
	}

	Who->Task = Task;

	// A weaker back leaves behind what does not fit.
	while (CountPacked(State) > GetBackpackLimit(State, Numbers) && Unpack(State, State.Backpack.Items.Last().Id))
	{
	}

	// What protects them goes along, where everybody can see it.
	if (Task == ECycleTask::Leave && Who->bSafeguard && CountPacked(State) < GetBackpackLimit(State, Numbers))
	{
		State.Backpack.Add(CycleItems::Safeguard, 1, Who->SafeguardWear);

		Who->bSafeguard = false;
		Who->SafeguardWear.Reset();
	}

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

	if (State.FindLeaver())
	{
		State.Phase = ECyclePhase::Excursion;

		return true;
	}

	// Nobody goes: what was packed stays.
	State.Stock.AddAll(State.Backpack);
	State.Backpack = FCycleStock();

	DoTasks(State, Numbers);

	return true;
}

// ---------------------------------------------------------------------------
// Excursion
// ---------------------------------------------------------------------------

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

	const FCycleStock Taken = State.Backpack;
	State.Backpack = FCycleStock();

	if (!Result.bDied && Result.bBitten)
	{
		Bite(State, Id, Numbers);
	}

	if (Result.bDied)
	{
		TakeOff(State, *State.Find(Id));

		State.Group.RemoveAll([Id](const FCycleSurvivor& Each) { return Each.Id == Id; });

		Tell(State, ECycleNote::DiedOutside, Name);
	}
	else
	{
		Tell(State, Result.bBitten ? ECycleNote::BittenOutside : ECycleNote::Returned, Name);

		State.Stock.AddAll(Result.Brought);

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

int32 CycleRules::CountFreeShotguns(const FCycleState& State)
{
	int32 Free = State.Shotguns;

	for (const FCycleSurvivor& Each : State.Group)
	{
		Free -= Each.bShotgun ? 1 : 0;
	}

	return FMath::Max(0, Free);
}

bool CycleRules::ToggleShotgun(FCycleState& State, int32 Survivor)
{
	FCycleSurvivor* Who = State.Find(Survivor);

	if (State.Phase != ECyclePhase::Preparation || !Who || (!Who->bShotgun && CountFreeShotguns(State) == 0))
	{
		return false;
	}

	Who->bShotgun = !Who->bShotgun;

	return true;
}

bool CycleRules::HasSafeguard(const FCycleState& State, const FCycleSurvivor& Survivor)
{
	return Survivor.bSafeguard || (Survivor.Task == ECycleTask::Leave && State.Phase == ECyclePhase::Morning && State.Backpack.Get(CycleItems::Safeguard) > 0);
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

	if (State.Phase == ECyclePhase::Morning && Who->Task == ECycleTask::Leave)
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

	Leave(CycleItems::Shells, Result.ShellsLeft);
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

	EndCampaignIfAlone(State);

	return true;
}
