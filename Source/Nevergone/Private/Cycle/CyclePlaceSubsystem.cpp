// Copyright Xyzto Works

#include "Cycle/CyclePlaceSubsystem.h"

#include "Actors/ContainerActor.h"
#include "Building/BuildingBody.h"
#include "Building/BuildingConfig.h"
#include "Building/BuildingLeft.h"
#include "Building/BuildingPlanner.h"
#include "Building/BuildingHordeSubsystem.h"
#include "Building/BuildingReturnSubsystem.h"
#include "Building/BuildingSubsystem.h"
#include "Cycle/CycleConfig.h"
#include "Cycle/CycleExcursionLink.h"
#include "Cycle/CycleSubsystem.h"
#include "Data/ItemDefinition.h"
#include "Data/LootTable.h"
#include "Nevergone.h"
#include "World/InventorySubsystem.h"

#include "Algo/StableSort.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
	// How much of what a place is known for is in its main container.
	constexpr float MainPart = 0.5f;

	constexpr int32 SeedAlone = 7;
}

bool UCyclePlaceSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UCyclePlaceSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	const UCycleConfig* Config = UCycleConfig::Get();

	if (!InWorld.GetOutermost()->GetName().EndsWith(TEXT("/") + Config->ExcursionLevel.GetAssetName()))
	{
		return;
	}

	FBuildingPlan Plan;
	FBuildingOrder Order;
	FBuildingSurpriseOrder Surprises;

	UBuildingSubsystem* Building = InWorld.GetSubsystem<UBuildingSubsystem>();

	if (!Building || !Decide(Plan, Order, Surprises))
	{
		UE_LOG(LogNevergone, Error, TEXT("[CyclePlaceSubsystem] Somebody is out, but nowhere"));
		return;
	}

	// The world has the last word. One that fails is a fault of the planner, told
	// as an Error, and whoever is playing gets a building all the same.
	if (!Building->Build(Plan))
	{
		Plan = BuildingPlanner::Reserve(*UBuildingConfig::Get(), Order);

		// Where somebody has been, nothing new waits.
		if (!Kept.Left.IsEmpty())
		{
			Surprises.Return = EBuildingReturn::Nothing;
			Surprises.Lying = false;
		}

		BuildingPlanner::Surprise(*UBuildingConfig::Get(), Plan, Surprises);

		if (!Building->Build(Plan))
		{
			return;
		}

		// Another building: nothing is where it was, and whoever died is still in it.
		Kept.Left.Reset();

		// The crates are full again of what was already carried away.
		Kept.Due = Kept.Taken;

		for (FCycleBody& Each : Kept.Bodies)
		{
			Each.bPlaced = false;
		}
	}

	Fill();
	PutBodies();

	FBuildingLeft::Unpack(Kept.Left).PutBack(InWorld);

	Building->PutPeople();

	InWorld.GetSubsystem<UBuildingReturnSubsystem>()->Begin();

	bool bHorde = false;

	// Without a campaign only. They come for the main thing.
	if (const FBuildingContainer* Main = Building->GetPlan().FindMain(); Main && !CycleExcursionLink::IsOut(&InWorld) && FParse::Bool(FCommandLine::Get(), TEXT("BuildingHorde="), bHorde) && bHorde)
	{
		InWorld.GetSubsystem<UBuildingHordeSubsystem>()->Call(FVector(Main->Stand) + FVector(0.0, 0.0, 90.0));
	}

	// Already there, when the level was opened on its own.
	if (const APlayerController* Player = InWorld.GetFirstPlayerController(); Player && Player->GetPawn())
	{
		Building->Welcome(*Player->GetPawn());
	}

	bReady = true;
}

bool UCyclePlaceSubsystem::Decide(FBuildingPlan& OutPlan, FBuildingOrder& OutOrder, FBuildingSurpriseOrder& OutSurprises)
{
	const UBuildingConfig* Buildings = UBuildingConfig::Get();
	const UCycleConfig* Config = UCycleConfig::Get();

	if (!Buildings)
	{
		return false;
	}

	const FCyclePlace* Found = nullptr;

	if (CycleExcursionLink::IsOut(GetWorld()))
	{
		const FCycleState& State = UCycleSubsystem::Get(GetWorld())->GetState();

		if (const FCycleSurvivor* Leaver = State.FindLeaver())
		{
			Who = *Leaver;
			Found = CycleRules::FindPlace(Who.Place, Config->Numbers);

			if (const FCycleBuilding* Saved = State.FindBuilding(Who.Place))
			{
				Kept = *Saved;
				OutPlan = FBuildingPlan::Unpack(Saved->Plan);
			}

			OutOrder.Seed = CycleRules::GetBuildingSeed(State, Who.Place);
		}
	}
	else
	{
		FName Id = TEXT("School");
		FString Named;

		OutOrder.Seed = SeedAlone;

		if (FParse::Value(FCommandLine::Get(), TEXT("BuildingPlace="), Named))
		{
			Id = *Named;
		}
		else if (FParse::Value(FCommandLine::Get(), TEXT("BuildingVersion="), Named))
		{
			const FName* Has = Buildings->Places.FindKey(*Named);
			Id = Has ? *Has : NAME_None;
		}

		FParse::Value(FCommandLine::Get(), TEXT("BuildingSeed="), OutOrder.Seed);

		Found = CycleRules::FindPlace(Id, Config->Numbers);

		UE_CLOG(!Found, LogNevergone, Error, TEXT("[CyclePlaceSubsystem] No such building: %s"), *Named);
	}

	if (!Found)
	{
		return false;
	}

	Place = *Found;

	if (!CycleExcursionLink::IsOut(GetWorld()))
	{
		// As many as were asked for, and none is none.
		OutOrder.bExact = FParse::Value(FCommandLine::Get(), TEXT("BuildingZombies="), Place.Zombies);
	}

	OutOrder.Version = Buildings->Places.FindRef(Place.Id);
	OutOrder.Zombies = Place.Zombies;
	OutOrder.Crates = Config->Numbers.Crates.Num();

	if (!OutPlan.IsValid())
	{
		OutPlan = BuildingPlanner::Plan(*Buildings, OutOrder);
	}

	if (!CycleExcursionLink::IsOut(GetWorld()))
	{
		FString Named;
		bool bLying = false;

		// With none asked for, none comes later either.
		if (OutOrder.bExact && Place.Zombies <= 0)
		{
			OutSurprises.Return = EBuildingReturn::Nothing;
			OutSurprises.Lying = false;
		}

		if (FParse::Value(FCommandLine::Get(), TEXT("BuildingReturn="), Named))
		{
			const int64 Value = StaticEnum<EBuildingReturn>()->GetValueByNameString(Named);

			UE_CLOG(Value == INDEX_NONE, LogNevergone, Error, TEXT("[CyclePlaceSubsystem] No such way back: %s"), *Named);

			OutSurprises.Return = Value == INDEX_NONE ? EBuildingReturn::Nothing : static_cast<EBuildingReturn>(Value);
		}

		if (FParse::Bool(FCommandLine::Get(), TEXT("BuildingLying="), bLying))
		{
			OutSurprises.Lying = bLying;
		}
	}

	BuildingPlanner::Surprise(*Buildings, OutPlan, OutSurprises);

	return OutPlan.IsValid();
}

void UCyclePlaceSubsystem::Fill()
{
	const UCycleConfig* Config = UCycleConfig::Get();
	const UBuildingSubsystem* Building = GetWorld()->GetSubsystem<UBuildingSubsystem>();
	const FBuildingPlan& Plan = Building->GetPlan();

	// Its own draw, of what the building was drawn from.
	FRandomStream Random(HashCombineFast(GetTypeHash(Plan.DrawnSeed), FCrc::StrCrc32(*Place.Id.ToString())));

	const TArray<FCycleCrate>& Crates = Config->Numbers.Crates;

	TArray<FCycleStock> Shares = CycleRules::ShareOut(CycleRules::FindIn(Place, Who.Intelligence, Config->Numbers, Random), Crates, Random);

	const FBuildingContainer* Main = Plan.FindMain();

	CycleRules::Gather(Shares, Main ? Main->Crate : INDEX_NONE, Place.Likely, MainPart);

	const FBuildingLeft Left = FBuildingLeft::Unpack(Kept.Left);

	const ULootTable* Extras = Config->Loot.LoadSynchronous();

	for (const FBuildingContainer& Each : Plan.Containers)
	{
		AContainerActor* Container = Building->Find<AContainerActor>(Each.Name);

		if (!Container)
		{
			continue;
		}

		// One more than the place has is worth a look for what is rare, and no more.
		const FCycleCrate Crate = Crates.IsValidIndex(Each.Crate) ? Crates[Each.Crate] : FCycleCrate();

		TArray<FRolledLoot> Contents;

		const auto Put = [&Contents](UItemDefinition* Item, int32 Count)
		{
			if (Item && Count > 0)
			{
				FRolledLoot& Row = Contents.AddDefaulted_GetRef();
				Row.ItemDef = Item;
				Row.Quantity = Count;
			}
		};

		for (const FCycleItem& Item : Shares.IsValidIndex(Each.Crate) ? Shares[Each.Crate].Items : TArray<FCycleItem>())
		{
			Put(Config->FindItem(Item.Id), Item.Count);
		}

		for (const FLootEntry& Row : Extras ? Extras->Entries : TArray<FLootEntry>())
		{
			if (Random.FRand() < Row.DropChance * CycleRules::GetFindScale(Who.Intelligence, true, Config->Numbers) * Crate.Rare)
			{
				Put(Row.ItemDef.LoadSynchronous(), Random.RandRange(Row.MinQuantity, Row.MaxQuantity));
			}
		}

		const FBuildingLeftContainer* Before = Left.FindContainer(Each.Name);

		if (Before)
		{
			// Of a building from when containers held what is thrown.
			TArray<FInventoryEntry> Items = Before->Items;

			Items.RemoveAll([](const FInventoryEntry& Entry)
			{
				const UItemDefinition* Definition = Entry.Definition.LoadSynchronous();

				return Definition && Definition->IsThrowable();
			});

			Container->Restore(Items, Before->bSearched);
		}
		else
		{
			Container->Put(Contents);
		}

		if (Crate.Skill > 0 && (!Before || Before->bLocked))
		{
			// One strap more for each kind of lock below it: how hard it is,
			// at a glance.
			TSet<int32> Easier;

			for (const FCycleCrate& Other : Crates)
			{
				if (Other.Skill > 0 && Other.Skill <= Crate.Skill)
				{
					Easier.Add(Other.Skill);
				}
			}

			Container->Lock(Crate.Skill, Easier.Num(), Config->Mesh(TEXT("LockBar")), Config->Sound(TEXT("CrateLocked")), Config->Sound(TEXT("CrateUnlock")));
		}
	}

	if (!Left.bVisited)
	{
		PutLoose();
	}

	TakeOut(Kept.Due);

	UE_LOG(LogNevergone, Log, TEXT("[CyclePlaceSubsystem] %s: %d containers, %d zombies%s"), *Place.Id.ToString(), Plan.Containers.Num(), Plan.Zombies.Num(), Left.bVisited ? TEXT(", as it was left") : TEXT(""));
}

void UCyclePlaceSubsystem::PutLoose()
{
	const FBuildingPlan& Plan = GetWorld()->GetSubsystem<UBuildingSubsystem>()->GetPlan();

	UInventorySubsystem* Inventory = GetWorld()->GetGameInstance()->GetSubsystem<UInventorySubsystem>();

	for (const FBuildingMark& Mark : Plan.Marks)
	{
		const FBuildingLoose* Loose = Mark.Kind == TEXT("Item") ? UBuildingConfig::Get()->Loose.Find(Mark.What) : nullptr;

		if (UItemDefinition* Item = Loose && Inventory ? Loose->Item.LoadSynchronous() : nullptr)
		{
			Inventory->SpawnWorldItem(Item, FVector(Mark.At), FRotator(0.0, Mark.Yaw, 0.0), 0);
		}
	}
}

void UCyclePlaceSubsystem::TakeOut(const FCycleStock& Due)
{
	const UBuildingSubsystem* Building = GetWorld()->GetSubsystem<UBuildingSubsystem>();

	TArray<AContainerActor*> Crates;

	for (const FBuildingContainer& Each : Building->GetPlan().Containers)
	{
		if (AContainerActor* Container = Building->Find<AContainerActor>(Each.Name))
		{
			Crates.Add(Container);
		}
	}

	Algo::StableSortBy(Crates, [](const AContainerActor* Each) { return Each->GetLock(); });

	for (const FCycleItem& Item : Due.Items)
	{
		UItemDefinition* Definition = UCycleConfig::Get()->FindItem(Item.Id);

		int32 Missing = Item.Count;

		for (AContainerActor* Crate : Crates)
		{
			int32 There = 0;

			for (const FInventoryEntry& Entry : Crate->GetItemEntries())
			{
				There += Entry.Definition == Definition ? Entry.Quantity : 0;
			}

			TArray<int32> Wear;

			if (const int32 Count = FMath::Min(There, Missing); Definition && Count > 0 && Crate->ProvideTransfer(Definition, Count, Wear) == EInventoryResult::Success)
			{
				Missing -= Count;
			}
		}
	}
}

// ---------------------------------------------------------------------------
// Whoever died there
// ---------------------------------------------------------------------------

FName UCyclePlaceSubsystem::GetBodyName(const FCycleBody& Body)
{
	return *FString::Printf(TEXT("Fallen_%d"), Body.Survivor);
}

void UCyclePlaceSubsystem::PutBodies()
{
	const UCycleConfig* Config = UCycleConfig::Get();
	UBuildingSubsystem* Building = GetWorld()->GetSubsystem<UBuildingSubsystem>();
	const FBuildingPlan& Plan = Building->GetPlan();

	for (FCycleBody& Each : Kept.Bodies)
	{
		// Nobody saw where: one of the places where the floor tells of somebody who
		// died, and there are none left, by something they came to search.
		if (!Each.bPlaced)
		{
			TArray<FBuildingMark> Places = Plan.Marks.FilterByPredicate([&](const FBuildingMark& Mark)
			{
				// Nor on one that only looks dead.
				if (Plan.Zombies.ContainsByPredicate([&](const FBuildingZombie& Zombie)
				{
					const FVector Lies = FVector(Zombie.At) + FRotator(0.0, Zombie.Yaw, 0.0).Vector() * UBuildingConfig::Get()->Surprises.Lying.Ahead;

					return (Zombie.Duty == EBuildingDuty::Lying || Zombie.bDead) && FVector::Dist(Lies, FVector(Mark.At)) < 250.0;
				}))
				{
					return false;
				}

				return Mark.Kind == TEXT("Body") && !Kept.Bodies.ContainsByPredicate([&](const FCycleBody& Other) { return Other.bPlaced && FVector::Dist(Other.At, FVector(Mark.At)) < 250.0; });
			});

			if (Places.IsEmpty())
			{
				for (const FBuildingContainer& Container : Plan.Containers)
				{
					FBuildingMark& New = Places.AddDefaulted_GetRef();
					New.At = Container.Stand;
				}
			}

			if (Places.IsEmpty())
			{
				continue;
			}

			// Always the same one, for whoever loads the campaign again.
			const FBuildingMark& Mark = Places[HashCombineFast(GetTypeHash(Plan.DrawnSeed), GetTypeHash(Each.Survivor)) % Places.Num()];

			Each.bPlaced = true;
			Each.At = FVector(Mark.At);
			Each.Yaw = Mark.Yaw;
		}

		ABuildingBody* Body = Building->AddBody(GetBodyName(Each), Each.Look, FText::AsCultureInvariant(Each.Name), Each.At, Each.Yaw);

		if (!Body)
		{
			continue;
		}

		TArray<FInventoryEntry> Items;

		for (const FCycleItem& Item : Each.Items.Items)
		{
			UItemDefinition* Definition = Config->FindItem(Item.Id);

			if (!Definition)
			{
				UE_LOG(LogNevergone, Error, TEXT("[CyclePlaceSubsystem] No item for %s, on %s"), *Item.Id.ToString(), *Each.Name);
				continue;
			}

			// In stacks, the most worn first.
			for (int32 Given = 0; Given < Item.Count;)
			{
				FInventoryEntry& Entry = Items.AddDefaulted_GetRef();
				Entry.Definition = Definition;
				Entry.Quantity = FMath::Min(FMath::Max(1, Definition->MaxStackSize), Item.Count - Given);

				for (int32 Unit = Given; Unit < Given + Entry.Quantity && Item.Wear.IsValidIndex(Unit); ++Unit)
				{
					Entry.Wear.Add(Item.Wear[Unit]);
				}

				Given += Entry.Quantity;
			}
		}

		// Nothing left on it is nothing to look for.
		Body->Restore(Items, Items.IsEmpty());

		UE_LOG(LogNevergone, Log, TEXT("[CyclePlaceSubsystem] %s lies at %s with %d kinds of things"), *Each.Name, *Each.At.ToCompactString(), Each.Items.Items.Num());
	}
}

void UCyclePlaceSubsystem::Keep(const APawn& Dead, FCycleExcursionResult& Result) const
{
	if (!bReady)
	{
		return;
	}

	const UCycleConfig* Config = UCycleConfig::Get();
	const UBuildingSubsystem* Building = GetWorld()->GetSubsystem<UBuildingSubsystem>();

	Result.At = Dead.GetNavAgentLocation();
	Result.Yaw = Dead.GetActorRotation().Yaw;

	FBuildingPlan Plan;
	const FBuildingLeft Left = FBuildingLeft::Read(*GetWorld(), Plan);

	// The floor tells of this one too.
	FBuildingMark& Mark = Plan.Marks.AddDefaulted_GetRef();
	Mark.Kind = TEXT("Body");
	Mark.At = FVector3f(Result.At);
	Mark.Yaw = Result.Yaw;
	Mark.Room = Plan.FindRoom(FVector2f(Mark.At.X, Mark.At.Y));

	Result.Building.Place = Place.Id;
	Result.Building.Plan = Plan.Pack();
	Result.Building.Left = Left.Pack();
	Result.Building.Bodies = Kept.Bodies;

	for (FCycleBody& Each : Result.Building.Bodies)
	{
		if (const ABuildingBody* Body = Building->Find<ABuildingBody>(GetBodyName(Each)))
		{
			Each.Items = FCycleStock();

			for (const FInventoryEntry& Entry : Body->GetItemEntries())
			{
				const UItemDefinition* Definition = Entry.Definition.LoadSynchronous();

				// Whoever finds the body without the player takes all of it home.
				if (Definition && !Definition->IsThrowable())
				{
					Each.Items.Add(Config->GetItemId(Definition), Entry.Quantity, Entry.Wear);
				}
			}
		}
	}
}
