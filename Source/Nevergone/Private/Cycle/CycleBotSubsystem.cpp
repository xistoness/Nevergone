// Copyright Xyzto Works

#include "Cycle/CycleBotSubsystem.h"

#include "Cycle/CycleConfig.h"
#include "Cycle/CycleScenes.h"
#include "Cycle/CyclePlayerController.h"
#include "Cycle/CycleShelterGameMode.h"
#include "Cycle/CycleSubsystem.h"
#include "Data/ItemDefinition.h"
#include "Data/LootTable.h"
#include "Nevergone.h"
#include "Night/NightDefences.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "JsonObjectConverter.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"

bool UCycleBotSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	FString Plan;

	return FParse::Value(FCommandLine::Get(), TEXT("CycleBot="), Plan);
}

void UCycleBotSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	UCycleSubsystem* Cycle = Collection.InitializeDependency<UCycleSubsystem>();

	const TCHAR* Line = FCommandLine::Get();

	FParse::Value(Line, TEXT("CycleBot="), Report.Plan);
	FParse::Value(Line, TEXT("CycleSeed="), Report.Seed);
	FParse::Value(Line, TEXT("CycleDays="), DaysToPlay);
	FParse::Value(Line, TEXT("CycleReport="), ReportPath);

	Random.Initialize(Report.Seed);

	// Never the player's campaign.
	Cycle->SetSlots(FString::Printf(TEXT("Automation_Cycle_%s%d"), *Report.Plan, Report.Seed));
	Cycle->DeleteAll();

	bPosing = CycleScenes::Arrange(*Cycle, Report.Plan);
}

void UCycleBotSubsystem::Deinitialize()
{
	UCycleSubsystem::DeleteAll(FString::Printf(TEXT("Automation_Cycle_%s%d"), *Report.Plan, Report.Seed));

	Super::Deinitialize();
}

UCycleBotSubsystem* UCycleBotSubsystem::Get(const UObject* Context)
{
	const UWorld* World = Context ? Context->GetWorld() : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;

	return GameInstance ? GameInstance->GetSubsystem<UCycleBotSubsystem>() : nullptr;
}

// ---------------------------------------------------------------------------
// The shelter
// ---------------------------------------------------------------------------

void UCycleBotSubsystem::PlayShelter(ACycleShelterGameMode& Mode)
{
	if (bPosing)
	{
		return;
	}

	UCycleSubsystem* Cycle = GetGameInstance()->GetSubsystem<UCycleSubsystem>();

	if (!Cycle->IsActive())
	{
		Cycle->StartNew();
		CheckSave();
	}

	const ECyclePhase Phase = Cycle->GetState().Phase;

	if (Phase == ECyclePhase::Over || (Phase == ECyclePhase::Morning && Cycle->GetState().Day > DaysToPlay))
	{
		Finish();
		return;
	}

	if (Phase == ECyclePhase::Morning)
	{
		PlayMorning(*Cycle);
	}
	else
	{
		PlayPreparation(*Cycle, Mode);
	}

	Cycle->Travel();
}

void UCycleBotSubsystem::PlayMorning(UCycleSubsystem& Cycle)
{
	const FCycleState& State = Cycle.GetState();

	const int32 Day = State.Day;

	const bool bGoes = Report.Plan == TEXT("Story") ? Day != 2 : State.Group.Num() > 1 || State.Stock.Get(CycleItems::Food) == 0;

	// The strongest of those who are well.
	int32 Leaver = 0;
	int32 Best = -1;

	for (const FCycleSurvivor& Each : State.Group)
	{
		const int32 Worth = Each.bInfected ? 0 : Each.Strength + 1;

		if (bGoes && Worth > Best)
		{
			Best = Worth;
			Leaver = Each.Id;
		}
	}

	float Weakest = 1.0f;

	for (const FCycleBarrier& Barrier : State.Barriers)
	{
		Weakest = FMath::Min(Weakest, Barrier.Integrity);
	}

	const bool bIllAny = State.Group.ContainsByPredicate([](const FCycleSurvivor& Each) { return Each.bInfected; });
	const bool bIll = bIllAny && State.Stock.Get(CycleItems::Medicine) > 0;

	bool bHealing = false;

	TArray<int32> Ids;

	for (const FCycleSurvivor& Each : State.Group)
	{
		Ids.Add(Each.Id);
	}

	// To the place with most of what is missing, and one more by themselves
	// where it is quiet.
	// The first of these that is still there to go to.
	const auto Choose = [&State](std::initializer_list<const TCHAR*> Places) -> FName
	{
		for (const TCHAR* Each : Places)
		{
			if (!CycleRules::IsVisited(State, Each) && !State.FindAt(Each))
			{
				return Each;
			}
		}

		return NAME_None;
	};

	if (Leaver != 0)
	{
		const TCHAR* Wanted = State.Stock.Get(CycleItems::Food) < State.Group.Num() * 2 ? TEXT("Market") : State.Stock.Get(CycleItems::Shells) < 25
			? TEXT("PoliceStation") : bIllAny && State.Stock.Get(CycleItems::Medicine) == 0 ? TEXT("Pharmacy") : TEXT("Workshop");

		Cycle.Send(Leaver, Choose({ Wanted, TEXT("PoliceStation"), TEXT("Workshop"), TEXT("Market"), TEXT("Pharmacy"), TEXT("Houses"), TEXT("School") }));
	}

	int32 Alone = 0;

	for (const FCycleSurvivor& Each : State.Group)
	{
		if (Each.Id != Leaver && !Each.bInfected && State.Group.Num() > 1 && (Alone == 0 || Each.Dexterity > State.Find(Alone)->Dexterity))
		{
			Alone = Each.Id;
		}
	}

	const FName Quiet = Choose({ TEXT("School"), TEXT("Houses"), TEXT("Workshop"), TEXT("Market"), TEXT("Pharmacy"), TEXT("PoliceStation") });

	if (Quiet.IsNone())
	{
		// Every place left has somebody going.
		Alone = 0;
	}

	if (Alone != 0)
	{
		Cycle.Send(Alone, Quiet);

		// On the day the story stays in, the player does too.
		if (State.Controlled == Alone)
		{
			Cycle.Control(Alone);
		}
	}

	for (const int32 Id : Ids)
	{
		if (Id == Leaver || Id == Alone)
		{
			continue;
		}

		const ECycleTask Task = bIll && !bHealing ? ECycleTask::Heal
			: Weakest < 0.8f && State.Stock.Get(CycleItems::Material) > 0 ? ECycleTask::Repair : ECycleTask::Research;

		bHealing |= Task == ECycleTask::Heal;

		Cycle.SetTask(Id, Task);
	}

	if (Leaver != 0)
	{
		Cycle.Pack(CycleItems::Safeguard);
	}

	// Whoever goes alone takes one too, when there is one left.
	if (Alone != 0 && !State.Find(Alone)->bSafeguard && State.Stock.Get(CycleItems::Safeguard) > 0)
	{
		Cycle.ToggleSafeguard(Alone);
	}

	Cycle.StartDay();
	CheckSave();

	Note(TEXT("Morning"), Day).Alone = Alone != 0 ? 1 : 0;

	if (State.Phase == ECyclePhase::Excursion)
	{
		Cycle.FinishExcursion(Imagine(State));
		CheckSave();

		Note(TEXT("Excursion"), Day);
	}
}

FCycleExcursionResult UCycleBotSubsystem::Imagine(const FCycleState& State)
{
	const UCycleConfig* Config = UCycleConfig::Get();

	const bool bStory = Report.Plan == TEXT("Story");

	FCycleExcursionResult Result;

	Result.Brought = State.Backpack;

	// Caught: the safeguard goes first, as it does out there.
	const bool bCaught = bStory ? State.Day == 1 || State.Day == 3 : Random.FRand() < 0.35f;

	const bool bSaved = bCaught && !bStory && Result.Brought.Take(CycleItems::Safeguard, 1).Count > 0;

	if (bCaught && !bSaved)
	{
		Result.bDied = bStory ? State.Day == 3 : Random.FRand() < 0.2f;
		Result.bBitten = !Result.bDied;
	}

	// Most of what is in the crates this person can open, and what else they have.
	const FCycleSurvivor& Who = *State.FindLeaver();
	const FCycleNumbers& Numbers = Config->Numbers;
	const ULootTable* Loot = Config->Loot.LoadSynchronous();

	if (const FCyclePlace* Place = CycleRules::FindPlace(Who.Place, Numbers))
	{
		const TArray<FCycleStock> Shares = CycleRules::ShareOut(CycleRules::FindIn(*Place, Who.Intelligence, Numbers, Random), Numbers.Crates, Random);

		for (int32 Index = 0; Index < Shares.Num(); ++Index)
		{
			if (Who.Skill < Numbers.Crates[Index].Skill)
			{
				continue;
			}

			for (const FCycleItem& Item : Shares[Index].Items)
			{
				Result.Brought.Add(Item.Id, FMath::RoundToInt32(Item.Count * Random.FRandRange(0.7f, 1.0f)));
			}

			for (const FRolledLoot& Each : Loot ? Loot->Roll(CycleRules::GetFindScale(Who.Intelligence, true, Numbers) * Numbers.Crates[Index].Rare) : TArray<FRolledLoot>())
			{
				Result.Brought.Add(Config->GetItemId(Each.ItemDef), Each.Quantity);
			}
		}
	}

	if (bStory ? State.Day == 1 : Random.FRand() < 0.3f)
	{
		Result.Rescued = CycleRules::MakeRescued(State, { FString() });
	}

	return Result;
}

void UCycleBotSubsystem::PlayPreparation(UCycleSubsystem& Cycle, ACycleShelterGameMode& Mode)
{
	const FCycleState& State = Cycle.GetState();

	const auto Mount = [&](AActor* Point)
	{
		// Something is kept for the repairs of the night.
		if (!State.FindMounted(Point->GetFName()) && State.Stock.Get(CycleItems::Material) >= 7)
		{
			FCycleUse Use;
			Use.Kind = ECycleUse::Mount;
			Use.Actor = Point;

			Mode.Work(Use);
		}
	};

	for (ANightTrap* Trap : Mode.GetTraps())
	{
		Mount(Trap);
	}

	for (ANightExplosive* Charge : Mode.GetExplosives())
	{
		Mount(Charge);
	}

	for (const FCycleSurvivor& Each : TArray<FCycleSurvivor>(State.Group))
	{
		if (!Each.bShotgun && CycleRules::CountFreeShotguns(State) > 0)
		{
			Cycle.ToggleShotgun(Each.Id);
		}

		if (!Each.bSafeguard)
		{
			Cycle.ToggleSafeguard(Each.Id);
		}
	}

	Cycle.StartNight();
	CheckSave();

	Note(TEXT("Preparation"), State.Day);
}

// ---------------------------------------------------------------------------
// The night
// ---------------------------------------------------------------------------

void UCycleBotSubsystem::NoteNight(const ANightGameMode& Mode)
{
	Night = FCycleBotEntry();
	Night.Seconds = Mode.GetReport().Seconds;
	Night.bWon = Mode.GetReport().Outcome == ENightOutcome::Victory;
	Night.People = Mode.GetSetup().People.Num();
}

void UCycleBotSubsystem::NoteDawn()
{
	const FCycleState& State = GetGameInstance()->GetSubsystem<UCycleSubsystem>()->GetState();

	FCycleBotEntry& Entry = Note(TEXT("Night"), State.Day - 1);

	Entry.Seconds = Night.Seconds;
	Entry.bWon = Night.bWon;
	Entry.People = Night.People;

	++Report.Days;

	if (State.Phase != ECyclePhase::Over)
	{
		CheckSave();
	}
}

// ---------------------------------------------------------------------------
// The report
// ---------------------------------------------------------------------------

FCycleBotEntry& UCycleBotSubsystem::Note(const TCHAR* Played, int32 Day)
{
	const FCycleState& State = GetGameInstance()->GetSubsystem<UCycleSubsystem>()->GetState();

	FCycleBotEntry& Entry = Report.Entries.AddDefaulted_GetRef();

	Entry.Day = Day;
	Entry.Played = Played;
	Entry.Group = State.Group.Num();
	Entry.Infected = State.Group.FilterByPredicate([](const FCycleSurvivor& Each) { return Each.bInfected; }).Num();
	Entry.Food = State.Stock.Get(CycleItems::Food);
	Entry.Shells = State.Stock.Get(CycleItems::Shells);
	Entry.Material = State.Stock.Get(CycleItems::Material);
	Entry.Medicine = State.Stock.Get(CycleItems::Medicine);
	Entry.Safeguards = State.Stock.Get(CycleItems::Safeguard);
	Entry.Mounted = State.Mounted.Num();

	float Sum = 0.0f;

	for (const FCycleBarrier& Barrier : State.Barriers)
	{
		Sum += Barrier.Integrity;
	}

	Entry.Barriers = State.Barriers.IsEmpty() ? 1.0f : Sum / State.Barriers.Num();

	for (const FCycleLine& Line : State.Lines)
	{
		Entry.Notes.Add(StaticEnum<ECycleNote>()->GetNameStringByValue(static_cast<int64>(Line.Note)));
	}

	return Entry;
}

void UCycleBotSubsystem::CheckSave()
{
	UCycleSubsystem* Cycle = GetGameInstance()->GetSubsystem<UCycleSubsystem>();

	if (Cycle->GetState().Phase == ECyclePhase::Over)
	{
		return;
	}

	// As if the game had been closed and opened again.
	const FCycleState Before = Cycle->GetState();

	Cycle->Leave();

	++Report.SavesChecked;

	if (!Cycle->Continue() || !(Cycle->GetState() == Before))
	{
		++Report.SavesWrong;

		UE_LOG(LogNevergone, Error, TEXT("[CycleBotSubsystem] The save of day %d, %s, came back different"), Before.Day, *UEnum::GetValueAsString(Before.Phase));
	}
}

void UCycleBotSubsystem::Finish()
{
	UCycleSubsystem* Cycle = GetGameInstance()->GetSubsystem<UCycleSubsystem>();

	Report.bOver = Cycle->GetState().Phase == ECyclePhase::Over;

	FString Text;

	if (!ReportPath.IsEmpty() && (!FJsonObjectConverter::UStructToJsonObjectString(Report, Text) || !FFileHelper::SaveStringToFile(Text, *ReportPath)))
	{
		UE_LOG(LogNevergone, Error, TEXT("[CycleBotSubsystem] Could not write %s"), *ReportPath);
	}

	FPlatformMisc::RequestExit(false);
}
