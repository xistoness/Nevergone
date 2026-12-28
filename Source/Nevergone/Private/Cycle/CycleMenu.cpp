// Copyright Xyzto Works

#include "Cycle/CycleMenu.h"

#include "Cycle/CycleConfig.h"
#include "Cycle/CycleSubsystem.h"

#define LOCTEXT_NAMESPACE "Cycle"

void UCycleMenu::Setup(UCycleSubsystem* InCycle, const UCycleConfig* InConfig)
{
	Cycle = InCycle;
	Config = InConfig;
}

void UCycleMenu::Open(ECycleScreen InScreen, int32 Survivor)
{
	const bool bNew = Screen != InScreen || Subject != Survivor;

	Screen = InScreen;
	Subject = Survivor;
	bAskedNew = false;
	bBeforeNight &= Screen == ECycleScreen::Person;

	Write();

	if (bNew)
	{
		Cursor = 0;

		// Never on a row that does nothing.
		if (Rows.IsValidIndex(0) && !Rows[0].bEnabled)
		{
			Move(1);
		}

		OnScreen.Broadcast(Screen);
	}
}

// ---------------------------------------------------------------------------
// What the player does
// ---------------------------------------------------------------------------

void UCycleMenu::Move(int32 Down)
{
	for (int32 Step = 0; Step < Rows.Num(); ++Step)
	{
		Cursor = (Cursor + Down + Rows.Num()) % Rows.Num();

		if (Rows[Cursor].bEnabled)
		{
			return;
		}
	}
}

void UCycleMenu::Turn(int32 Right)
{
	if (Rows.IsValidIndex(Cursor) && Rows[Cursor].bEnabled && Rows[Cursor].Turn)
	{
		// A copy: the rows are written again inside.
		const TFunction<void(int32)> Act = Rows[Cursor].Turn;
		Act(Right);
	}
}

void UCycleMenu::Use()
{
	if (Rows.IsValidIndex(Cursor) && Rows[Cursor].bEnabled && Rows[Cursor].Use)
	{
		const TFunction<void()> Act = Rows[Cursor].Use;
		Act();
	}
}

void UCycleMenu::Hover(int32 Row)
{
	if (Rows.IsValidIndex(Row) && Rows[Row].bEnabled)
	{
		Cursor = Row;
	}
}

void UCycleMenu::Click(int32 Row, int32 Column)
{
	if (!Rows.IsValidIndex(Row) || !Rows[Row].bEnabled)
	{
		return;
	}

	Cursor = Row;

	if (Column != INDEX_NONE && Rows[Row].Pick)
	{
		const TFunction<void(int32)> Act = Rows[Row].Pick;
		Act(Column);
	}
	else if (Column != INDEX_NONE)
	{
		Turn(Column > 0 ? 1 : -1);
	}
	else if (Rows[Row].Use)
	{
		Use();
	}
	else
	{
		Turn(1);
	}
}

void UCycleMenu::Back()
{
	switch (Screen)
	{
	case ECycleScreen::Backpack:
		Open(ECycleScreen::Board);
		break;

	case ECycleScreen::Person:
		Open(bBeforeNight ? ECycleScreen::StartNight : ECycleScreen::None);
		break;

	// These are left by choosing.
	case ECycleScreen::Title:
	case ECycleScreen::Over:
		break;

	default:
		Close();
		break;
	}
}

void UCycleMenu::Tried(bool bDone)
{
	(bDone ? OnConfirm : OnRefuse).Broadcast();

	Write();
}

// ---------------------------------------------------------------------------
// Rows
// ---------------------------------------------------------------------------

FCycleRow& UCycleMenu::Add(const FText& Label, TFunction<void()> InUse)
{
	FCycleRow& Row = Rows.AddDefaulted_GetRef();
	Row.Label = Label;
	Row.Use = MoveTemp(InUse);
	return Row;
}

void UCycleMenu::Write()
{
	Title = FText::GetEmpty();
	Text.Reset();
	Rows.Reset();

	switch (Screen)
	{
	case ECycleScreen::Title: WriteTitle(); break;
	case ECycleScreen::Summary: WriteSummary(); break;
	case ECycleScreen::Board: WriteBoard(); break;
	case ECycleScreen::Backpack: WriteBackpack(); break;
	case ECycleScreen::Person: WritePerson(); break;
	case ECycleScreen::StartNight: WriteStartNight(); break;
	case ECycleScreen::Pause: WritePause(); break;
	case ECycleScreen::Over: WriteOver(); break;
	default: break;
	}

	Cursor = FMath::Clamp(Cursor, 0, FMath::Max(0, Rows.Num() - 1));
}

void UCycleMenu::WriteTitle()
{
	Title = LOCTEXT("Title", "One day at a time");

	const bool bSaved = Cycle->HasSavedCampaign();

	Add(LOCTEXT("Continue", "Continue"), [this]()
	{
		if (Cycle->Continue())
		{
			OnTravel.ExecuteIfBound();
		}
		else
		{
			Text = { LOCTEXT("BadSave", "The saved campaign could not be read.") };
			OnRefuse.Broadcast();
		}
	}).bEnabled = bSaved;

	FCycleRow& New = Add(bAskedNew ? LOCTEXT("NewSure", "Erase the saved campaign and start again") : LOCTEXT("New", "New campaign"), [this]()
	{
		if (Cycle->HasSavedCampaign() && !bAskedNew)
		{
			bAskedNew = true;
			Tried(true);
			return;
		}

		Cycle->StartNew();
		OnTravel.ExecuteIfBound();
	});
	New.bAlarm = bAskedNew;

	Add(LOCTEXT("Quit", "Quit"), [this]() { OnQuit.ExecuteIfBound(); });
}

void UCycleMenu::WriteSummary()
{
	const FCycleState& State = Cycle->GetState();

	Title = State.Phase == ECyclePhase::Morning
		? FText::Format(LOCTEXT("DawnTitle", "Dawn of day {0}"), FText::AsNumber(State.Day))
		: FText::Format(LOCTEXT("DuskTitle", "Dusk of day {0}"), FText::AsNumber(State.Day));

	for (const FCycleLine& Line : State.Lines)
	{
		Text.Add(Say(Line));
	}

	Add(LOCTEXT("GoOn", "Go on"), [this]() { OnConfirm.Broadcast(); Close(); });
}

void UCycleMenu::WriteBoard()
{
	const FCycleState& State = Cycle->GetState();

	Title = FText::Format(LOCTEXT("BoardTitle", "Day {0}: who does what"), FText::AsNumber(State.Day));

	for (const FCycleSurvivor& Each : State.Group)
	{
		const int32 Id = Each.Id;
		const int32 Column = static_cast<int32>(Each.Task);

		FCycleRow& Row = Add(FText::FromString(Each.Name));
		Row.Value = TaskName(Each.Task);
		Row.Use = [this, Id]() { Tried(Cycle->ToggleSafeguard(Id)); };
		Row.Detail = FText::Format(LOCTEXT("Attributes", "Strength {0}   Dexterity {1}   Intelligence {2}   Skill {3}   {4}   {5}"),
			FText::AsNumber(Each.Strength), FText::AsNumber(Each.Dexterity), FText::AsNumber(Each.Intelligence), FText::AsNumber(Each.Skill),
			DescribeHealth(Each), CycleRules::HasSafeguard(State, Each) ? LOCTEXT("WithSafeguard", "Safeguard") : FText::GetEmpty());

		Row.bAlarm = Each.bInfected || Each.Hunger > 0;
		Row.Column = Column;
		Row.Pick = [this, Id](int32 To) { Tried(Cycle->SetTask(Id, static_cast<ECycleTask>(To))); };
		Row.Turn = [this, Id, Column](int32 Right)
		{
			constexpr int32 Columns = static_cast<int32>(ECycleTask::Rest) + 1;

			int32 To = Column;

			do
			{
				To = (To + Right + Columns) % Columns;
			}
			while (!CycleRules::IsTaskOpen(static_cast<ECycleTask>(To)));

			Tried(Cycle->SetTask(Id, static_cast<ECycleTask>(To)));
		};
	}

	const FCycleStock& Stock = State.Stock;

	Text.Add(FText::Format(LOCTEXT("StockLine", "Material {0}   Shells {1}   Medicine {2}   Food {3} (the group eats {4} a day)"),
		FText::AsNumber(Stock.Get(CycleItems::Material)), FText::AsNumber(Stock.Get(CycleItems::Shells)),
		FText::AsNumber(Stock.Get(CycleItems::Medicine)), FText::AsNumber(Stock.Get(CycleItems::Food)),
		FText::AsNumber(State.Group.Num() * Cycle->GetNumbers().FoodPerPerson)));

	int32 Hurt = 0;

	for (const FCycleBarrier& Barrier : State.Barriers)
	{
		Hurt += Barrier.Integrity < 1.0f ? 1 : 0;
	}

	Text.Add(FText::Format(LOCTEXT("BoardLine", "Barricades to repair: {0}   Research: {1}%, for later: it changes nothing yet"),
		FText::AsNumber(Hurt), FText::AsNumber(FMath::FloorToInt32(100.0f * State.Research / Cycle->GetNumbers().ResearchGoal))));

	const FCycleSurvivor* Leaver = State.FindLeaver();

	FCycleRow& Pack = Add(LOCTEXT("BackpackRow", "Backpack"), [this]() { OnConfirm.Broadcast(); Open(ECycleScreen::Backpack); });
	Pack.bEnabled = Leaver != nullptr;
	Pack.Value = FText::Format(INVTEXT("{0} / {1}"), FText::AsNumber(CycleRules::CountPacked(State)), FText::AsNumber(Cycle->GetNumbers().BackpackLimit));

	Add(Leaver ? FText::Format(LOCTEXT("SendOut", "Start the day: {0} goes out"), FText::FromString(Leaver->Name))
		: LOCTEXT("StayIn", "Start the day: nobody goes out"), [this]()
	{
		if (Cycle->StartDay())
		{
			OnConfirm.Broadcast();
			OnTravel.ExecuteIfBound();
		}
	});
}

void UCycleMenu::WriteBackpack()
{
	const FCycleState& State = Cycle->GetState();

	const int32 Packed = CycleRules::CountPacked(State);

	Title = FText::Format(LOCTEXT("BackpackTitle", "Backpack: {0} of {1}"), FText::AsNumber(Packed), FText::AsNumber(Cycle->GetNumbers().BackpackLimit));

	TArray<FName> Kinds;

	for (const FCycleStock* From : { &State.Backpack, &State.Stock })
	{
		for (const FCycleItem& Item : From->Items)
		{
			if (CycleRules::CanPack(Item.Id))
			{
				Kinds.AddUnique(Item.Id);
			}
		}
	}

	// In an order that does not change while things move.
	Kinds.Sort(FNameLexicalLess());

	for (const FName Kind : Kinds)
	{
		FCycleRow& Row = Add(Config->GetItemName(Kind), [this, Kind]() { Tried(Cycle->Pack(Kind)); });
		Row.Value = FText::Format(LOCTEXT("PackedOf", "{0} packed, {1} in the depot"), FText::AsNumber(State.Backpack.Get(Kind)), FText::AsNumber(State.Stock.Get(Kind)));
		Row.Turn = [this, Kind](int32 Right) { Tried(Right > 0 ? Cycle->Pack(Kind) : Cycle->Unpack(Kind)); };
	}

	Text.Add(Kinds.IsEmpty() ? LOCTEXT("NothingToPack", "Nothing in the depot is of use out there.")
		: LOCTEXT("PackHint", "Right packs one, left puts it back. What does not come home is lost."));

	Add(LOCTEXT("BackToBoard", "Back to the board"), [this]() { Back(); });
}

void UCycleMenu::TurnPost(int32 Survivor, int32 Right)
{
	const FCycleSurvivor* Who = Cycle->GetState().Find(Survivor);

	TArray<FName> Posts;
	PostNames.GenerateKeyArray(Posts);
	Posts.Sort(FNameLexicalLess());

	// The last choice: no post, on patrol.
	Posts.Add(NAME_None);

	if (Who)
	{
		const int32 At = Posts.IndexOfByKey(Who->Post);

		Tried(Cycle->SetPost(Survivor, Posts[(FMath::Max(At, 0) + Right + Posts.Num()) % Posts.Num()]));
	}
}

void UCycleMenu::WritePerson()
{
	const FCycleState& State = Cycle->GetState();

	const FCycleSurvivor* Who = State.Find(Subject);

	if (!Who)
	{
		Screen = ECycleScreen::None;
		return;
	}

	const FText Name = FText::FromString(Who->Name);

	Title = Name;

	Text.Add(DescribeHealth(*Who));

	Text.Add(FText::Format(LOCTEXT("AttributesOnly", "Strength {0}   Dexterity {1}   Intelligence {2}   Skill {3}"),
		FText::AsNumber(Who->Strength), FText::AsNumber(Who->Dexterity), FText::AsNumber(Who->Intelligence), FText::AsNumber(Who->Skill)));

	// One thing on their mind: the worst.
	Text.Add(Who->bInfected && Who->DaysLeft <= 1.0f ? LOCTEXT("SaysLast", "\"I don't think I see tomorrow. Watch me tonight.\"")
		: Who->bInfected ? LOCTEXT("SaysInfected", "\"The bite burns. I can still hold a gun.\"")
		: Who->Hunger > 1 ? LOCTEXT("SaysStarving", "\"I can't remember what I ate last.\"")
		: Who->Hunger > 0 ? LOCTEXT("SaysHungry", "\"We need food. Soon.\"")
		: State.Phase == ECyclePhase::Preparation ? LOCTEXT("SaysReady", "\"Tell me where to stand.\"")
		: LOCTEXT("SaysFine", "\"I'm fine. What do we do today?\""));

	if (State.Phase == ECyclePhase::Preparation)
	{
		FCycleRow& Weapon = Add(LOCTEXT("WeaponRow", "Weapon"), [this]() { Tried(Cycle->ToggleShotgun(Subject)); });
		Weapon.Value = Who->bShotgun ? LOCTEXT("BothGuns", "Pistol and shotgun") : LOCTEXT("OnlyPistol", "Pistol");
		Weapon.Detail = FText::Format(LOCTEXT("FreeShotguns", "Shotguns free: {0}"), FText::AsNumber(CycleRules::CountFreeShotguns(State)));
		Weapon.Turn = [this](int32) { Tried(Cycle->ToggleShotgun(Subject)); };

		FCycleRow& Safeguard = Add(LOCTEXT("SafeguardRow", "Safeguard"), [this]() { Tried(Cycle->ToggleSafeguard(Subject)); });

		Safeguard.Value = CycleRules::HasSafeguard(State, *Who) ? LOCTEXT("SafeguardOn", "Equipped") : LOCTEXT("SafeguardOff", "None");
		Safeguard.Detail = FText::Format(LOCTEXT("FreeSafeguards", "In the depot: {0}"), FText::AsNumber(State.Stock.Get(CycleItems::Safeguard)));
		Safeguard.Turn = [this](int32) { Tried(Cycle->ToggleSafeguard(Subject)); };

		FCycleRow& Post = Add(LOCTEXT("PostRow", "Post"));
		Post.Value = PostNames.Contains(Who->Post) ? PostNames[Who->Post] : LOCTEXT("Patrol", "Patrol");
		Post.Turn = [this](int32 Right) { TurnPost(Subject, Right); };
	}

	Add(LOCTEXT("Done", "Done"), [this]() { Back(); });
}

void UCycleMenu::WriteStartNight()
{
	const FCycleState& State = Cycle->GetState();

	Title = FText::Format(LOCTEXT("NightTitle", "Night {0}"), FText::AsNumber(State.Day));

	for (const FCycleSurvivor& Each : State.Group)
	{
		// Here for whoever the player drives, too: nobody can walk up to themself.
		FCycleRow& Row = Add(FText::FromString(Each.Name), [this, Id = Each.Id]()
		{
			bBeforeNight = true;
			Open(ECycleScreen::Person, Id);
		});
		Row.Value = FText::Format(INVTEXT("{0}, {1}"), PostNames.Contains(Each.Post) ? PostNames[Each.Post] : LOCTEXT("Patrol", "Patrol"),
			Each.bShotgun ? LOCTEXT("BothGuns", "Pistol and shotgun") : LOCTEXT("OnlyPistol", "Pistol"));
		Row.Detail = DescribeHealth(Each);
		Row.bAlarm = CycleRules::TurnsTonight(Each);
	}

	int32 Traps = 0;

	for (const FCycleMounted& Each : State.Mounted)
	{
		Traps += Each.Kind == ECycleMount::Trap ? 1 : 0;
	}

	Text.Add(FText::Format(LOCTEXT("NightDefences", "Traps {0}   Charges {1}   Shells {2}   Material for repairs {3}   Safeguards {4}"),
		FText::AsNumber(Traps), FText::AsNumber(State.Mounted.Num() - Traps), FText::AsNumber(State.Stock.Get(CycleItems::Shells)),
		FText::AsNumber(State.Stock.Get(CycleItems::Material)), FText::AsNumber(State.Stock.Get(CycleItems::Safeguard))));

	Add(LOCTEXT("NotYet", "Not yet"), [this]() { Back(); });

	Add(LOCTEXT("BeginNight", "Let the night come"), [this]()
	{
		if (Cycle->StartNight())
		{
			OnConfirm.Broadcast();
			OnTravel.ExecuteIfBound();
		}
	});
}

void UCycleMenu::WritePause()
{
	Title = LOCTEXT("Paused", "Paused");

	Text.Add(LOCTEXT("PauseNote", "The campaign is saved when each part of the day begins. Quitting now comes back to where this one began."));

	Add(LOCTEXT("GoOn", "Go on"), [this]() { Close(); });
	Add(LOCTEXT("Quit", "Quit"), [this]() { OnQuit.ExecuteIfBound(); });
}

void UCycleMenu::WriteOver()
{
	Title = LOCTEXT("OverTitle", "Nobody is left");

	for (const FCycleLine& Line : Cycle->GetState().Lines)
	{
		Text.Add(Say(Line));
	}

	Text.Add(FText::Format(LOCTEXT("OverLine", "The group lasted until day {0}."), FText::AsNumber(Cycle->GetState().Day)));

	Add(LOCTEXT("New", "New campaign"), [this]()
	{
		Cycle->StartNew();
		OnTravel.ExecuteIfBound();
	});

	Add(LOCTEXT("Quit", "Quit"), [this]() { OnQuit.ExecuteIfBound(); });
}

// ---------------------------------------------------------------------------
// Words
// ---------------------------------------------------------------------------

FText UCycleMenu::TaskName(ECycleTask Task)
{
	switch (Task)
	{
	case ECycleTask::Leave: return LOCTEXT("TaskLeave", "Go out");
	case ECycleTask::Repair: return LOCTEXT("TaskRepair", "Repair");
	case ECycleTask::Vehicle: return LOCTEXT("TaskVehicle", "Vehicle");
	case ECycleTask::Heal: return LOCTEXT("TaskHeal", "Treat");
	case ECycleTask::Research: return LOCTEXT("TaskResearch", "Research");
	default: return LOCTEXT("TaskRest", "Rest");
	}
}

FText UCycleMenu::DescribeHealth(const FCycleSurvivor& Survivor) const
{
	const FText Ill = Survivor.bInfected
		? CycleRules::TurnsTonight(Survivor) ? LOCTEXT("InfectedLast", "Infected: will not last the night.")
			: FText::Format(LOCTEXT("Infected", "Infected: {0} {0}|plural(one=day,other=days) left."), FText::AsNumber(FMath::CeilToInt32(Survivor.DaysLeft)))
		: FText::GetEmpty();

	const FText Hungry = Survivor.Hunger > 0
		? FText::Format(LOCTEXT("Hungry", "Without food for {0} {0}|plural(one=day,other=days)."), FText::AsNumber(Survivor.Hunger)) : FText::GetEmpty();

	return Ill.IsEmpty() && Hungry.IsEmpty() ? LOCTEXT("Healthy", "Healthy.") : FText::TrimPrecedingAndTrailing(FText::Format(INVTEXT("{0} {1}"), Ill, Hungry));
}

FText UCycleMenu::Say(const FCycleLine& Line) const
{
	FFormatNamedArguments Args;
	Args.Add(TEXT("Who"), FText::FromString(Line.Name));

	// Days left count as they do everywhere else: a day begun is a day.
	Args.Add(TEXT("N"), Line.Note == ECycleNote::InfectionLeft ? FMath::CeilToInt32(Line.Amount) : FMath::RoundToInt32(Line.Amount));

	const auto Write = [&Args](const FText& Format) { return FText::Format(Format, Args); };

	switch (Line.Note)
	{
	case ECycleNote::Rested: return Write(LOCTEXT("Rested", "{Who} rested."));
	case ECycleNote::Repaired: return Write(LOCTEXT("Repaired", "{Who} repaired the barricades with {N} material."));
	case ECycleNote::NothingToRepair: return Write(LOCTEXT("NothingToRepair", "{Who} found nothing to repair."));
	case ECycleNote::NoMaterial: return Write(LOCTEXT("NoMaterial", "{Who} had no material to repair with."));
	case ECycleNote::Treated:
		Args.Add(TEXT("Other"), FText::FromString(Line.Other));
		Args.Add(TEXT("Days"), FText::AsNumber(Line.Amount));
		return Write(LOCTEXT("Treated", "{Who} treated {Other}: {Days} more days."));
	case ECycleNote::NobodyInfected: return Write(LOCTEXT("NobodyInfected", "{Who} had nobody to treat."));
	case ECycleNote::NoMedicine: return Write(LOCTEXT("NoMedicine", "{Who} had no medicine left."));
	case ECycleNote::Researched: return Write(LOCTEXT("Researched", "{Who} worked on the research. It changes nothing yet."));
	case ECycleNote::Returned: return Write(LOCTEXT("Returned", "{Who} came back unharmed."));
	case ECycleNote::DiedOutside: return Write(LOCTEXT("DiedOutside", "{Who} did not come back. What they carried is lost."));
	case ECycleNote::BittenOutside: return Write(LOCTEXT("BittenOutside", "{Who} came back bitten."));
	case ECycleNote::Found:
		Args.Add(TEXT("Item"), Config->GetItemName(FName(*Line.Other)));
		return Write(LOCTEXT("Found", "Found: {Item}, {N}."));
	case ECycleNote::Joined: return Write(LOCTEXT("Joined", "{Who} joined the group."));
	case ECycleNote::GroupFull: return Write(LOCTEXT("GroupFull", "There is no room for {Who}: the group is full."));
	case ECycleNote::Survived: return Write(LOCTEXT("Survived", "The shelter held through night {N}."));
	case ECycleNote::DiedTonight: return Write(LOCTEXT("DiedTonight", "{Who} died in the night."));
	case ECycleNote::BittenTonight: return Write(LOCTEXT("BittenTonight", "{Who} was bitten."));
	case ECycleNote::Turned: return Write(LOCTEXT("Turned", "The infection took {Who}."));
	case ECycleNote::BarrierFell: return Write(LOCTEXT("BarrierFell", "{N} {N}|plural(one=barricade is,other=barricades are) down."));
	case ECycleNote::Spent:
		Args.Add(TEXT("Item"), Config->GetItemName(FName(*Line.Other)));
		return Write(LOCTEXT("Spent", "Spent in the night: {Item}, {N}."));
	case ECycleNote::Ate: return Write(LOCTEXT("Ate", "The group ate {N} food."));
	case ECycleNote::WentHungry: return Write(LOCTEXT("WentHungry", "{Who} went without food: {N} {N}|plural(one=day,other=days) now."));
	case ECycleNote::Starved: return Write(LOCTEXT("Starved", "{Who} starved."));
	case ECycleNote::FoodLeft:
		Args.Add(TEXT("Need"), FCString::Atoi(*Line.Other));
		return Line.Amount < FCString::Atoi(*Line.Other)
			? Write(LOCTEXT("FoodShort", "Food left: {N}. Not enough: the next dawn takes {Need}."))
			: Write(LOCTEXT("FoodLeft", "Food left: {N}. The next dawn takes {Need}."));
	case ECycleNote::InfectionLeft: return Write(LOCTEXT("InfectionLeft", "{Who} is infected: {N} {N}|plural(one=day,other=days) left."));
	}

	return FText::GetEmpty();
}

#undef LOCTEXT_NAMESPACE
