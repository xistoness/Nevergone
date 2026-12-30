// Copyright Xyzto Works

#include "Cycle/CyclePlaceSubsystem.h"

#include "Actors/ContainerActor.h"
#include "Building/BuildingConfig.h"
#include "Building/BuildingPlanner.h"
#include "Building/BuildingSubsystem.h"
#include "Cycle/CycleConfig.h"
#include "Cycle/CycleExcursionLink.h"
#include "Cycle/CycleSubsystem.h"
#include "Data/ItemDefinition.h"
#include "Data/LootTable.h"
#include "Nevergone.h"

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

	UBuildingSubsystem* Building = InWorld.GetSubsystem<UBuildingSubsystem>();

	if (!Building || !Decide(Plan, Order))
	{
		UE_LOG(LogNevergone, Error, TEXT("[CyclePlaceSubsystem] Somebody is out, but nowhere"));
		return;
	}

	// The world has the last word. One that fails is a fault of the planner, told
	// as an Error, and whoever is playing gets a building all the same.
	if (!Building->Build(Plan) && !Building->Build(BuildingPlanner::Reserve(*UBuildingConfig::Get(), Order)))
	{
		return;
	}

	Fill();

	Building->PutPeople();

	// Already there, when the level was opened on its own.
	if (const APlayerController* Player = InWorld.GetFirstPlayerController(); Player && Player->GetPawn())
	{
		Building->Welcome(*Player->GetPawn());
	}

	bReady = true;
}

bool UCyclePlaceSubsystem::Decide(FBuildingPlan& OutPlan, FBuildingOrder& OutOrder)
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
		FParse::Value(FCommandLine::Get(), TEXT("BuildingZombies="), Place.Zombies);
	}

	OutOrder.Version = Buildings->Places.FindRef(Place.Id);
	OutOrder.Zombies = Place.Zombies;
	OutOrder.Crates = Config->Numbers.Crates.Num();

	if (!OutPlan.IsValid())
	{
		OutPlan = BuildingPlanner::Plan(*Buildings, OutOrder);
	}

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

		Container->Put(Contents);

		if (Crate.Skill > 0)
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

	UE_LOG(LogNevergone, Log, TEXT("[CyclePlaceSubsystem] %s: %d containers, %d zombies"), *Place.Id.ToString(), Plan.Containers.Num(), Plan.Zombies.Num());
}
