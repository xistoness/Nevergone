// Copyright Xyzto Works

#include "Cycle/CycleSubsystem.h"

#include "Cycle/CycleConfig.h"
#include "Cycle/CycleExcursionLink.h"
#include "Cycle/CycleSaveGame.h"
#include "GameInstance/MyGameInstance.h"
#include "Nevergone.h"
#include "World/InventorySubsystem.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

UCycleSubsystem* UCycleSubsystem::Get(const UObject* Context)
{
	const UWorld* World = Context ? Context->GetWorld() : nullptr;

	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;

	return GameInstance ? GameInstance->GetSubsystem<UCycleSubsystem>() : nullptr;
}

const FCycleNumbers& UCycleSubsystem::GetNumbers() const
{
	return UCycleConfig::Get()->Numbers;
}

// ---------------------------------------------------------------------------
// Campaign
// ---------------------------------------------------------------------------

bool UCycleSubsystem::HasSavedCampaign() const
{
	return UGameplayStatics::DoesSaveGameExist(SlotName, 0);
}

void UCycleSubsystem::StartNew()
{
	State = CycleRules::NewCampaign(GetNumbers(), FMath::Rand());
	bActive = true;

	UE_LOG(LogNevergone, Log, TEXT("[CycleSubsystem] New campaign: %d survivors"), State.Group.Num());

	Save();
	OnChanged.Broadcast();
}

bool UCycleSubsystem::Continue()
{
	const UCycleSaveGame* Saved = HasSavedCampaign()
		? Cast<UCycleSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, 0)) : nullptr;

	if (!Saved || Saved->Version != UCycleSaveGame::CurrentVersion || Saved->State.Group.IsEmpty())
	{
		UE_LOG(LogNevergone, Warning, TEXT("[CycleSubsystem] No campaign to continue in %s"), *SlotName);

		return false;
	}

	State = Saved->State;
	bActive = true;

	UE_LOG(LogNevergone, Log, TEXT("[CycleSubsystem] Campaign continues: day %d, %s"), State.Day, *UEnum::GetValueAsString(State.Phase));

	OnChanged.Broadcast();

	return true;
}

void UCycleSubsystem::Leave()
{
	bActive = false;
	State = FCycleState();

	OnChanged.Broadcast();
}

void UCycleSubsystem::Travel()
{
	if (!bActive)
	{
		return;
	}

	const UCycleConfig* Config = UCycleConfig::Get();

	const bool bOut = State.Phase == ECyclePhase::Excursion;

	if (bOut)
	{
		// That level saves into the player's slot when it closes, if one is open.
		if (UMyGameInstance* Game = Cast<UMyGameInstance>(GetGameInstance()))
		{
			Game->CloseSave();
		}

		// Before the level opens: the excursion counts what it starts with.
		CycleExcursionLink::FillInventory(*GetGameInstance()->GetSubsystem<UInventorySubsystem>(), State.Backpack);
	}

	// The shelter is one level with two games in it.
	const FString Options = bOut ? FString() : State.Phase == ECyclePhase::Night
		? TEXT("game=/Script/Nevergone.CycleNightGameMode") : TEXT("game=/Script/Nevergone.CycleShelterGameMode");

	const FString Level = (bOut ? Config->ExcursionLevel : Config->ShelterLevel).GetLongPackageName();

	UE_LOG(LogNevergone, Log, TEXT("[CycleSubsystem] Day %d, %s: opening %s"), State.Day, *UEnum::GetValueAsString(State.Phase), *Level);

	UGameplayStatics::OpenLevel(this, FName(*Level), true, Options);
}

bool UCycleSubsystem::Report(bool bChanged)
{
	if (bChanged)
	{
		OnChanged.Broadcast();
	}

	return bChanged;
}

void UCycleSubsystem::Save()
{
	if (State.Phase == ECyclePhase::Over)
	{
		if (HasSavedCampaign())
		{
			UGameplayStatics::DeleteGameInSlot(SlotName, 0);
		}

		UE_LOG(LogNevergone, Log, TEXT("[CycleSubsystem] Everybody is dead: the campaign ended on day %d"), State.Day);

		return;
	}

	UCycleSaveGame* Saved = NewObject<UCycleSaveGame>();
	Saved->State = State;

	if (!UGameplayStatics::SaveGameToSlot(Saved, SlotName, 0))
	{
		UE_LOG(LogNevergone, Error, TEXT("[CycleSubsystem] Could not save the campaign to %s"), *SlotName);
	}
}

// ---------------------------------------------------------------------------
// Changes
// ---------------------------------------------------------------------------

bool UCycleSubsystem::SetTask(int32 Survivor, ECycleTask Task)
{
	return Report(bActive && CycleRules::SetTask(State, Survivor, Task, GetNumbers()));
}

bool UCycleSubsystem::Pack(FName Item)
{
	return Report(bActive && CycleRules::Pack(State, Item, GetNumbers()));
}

bool UCycleSubsystem::Unpack(FName Item)
{
	return Report(bActive && CycleRules::Unpack(State, Item));
}

bool UCycleSubsystem::Mount(FName Point, ECycleMount Kind, int32 Uses)
{
	return Report(bActive && CycleRules::Mount(State, Point, Kind, Uses, GetNumbers()));
}

bool UCycleSubsystem::Unmount(FName Point, int32 FullUses)
{
	return Report(bActive && CycleRules::Unmount(State, Point, FullUses, GetNumbers()));
}

bool UCycleSubsystem::ToggleShotgun(int32 Survivor)
{
	return Report(bActive && CycleRules::ToggleShotgun(State, Survivor));
}

bool UCycleSubsystem::ToggleSafeguard(int32 Survivor)
{
	return Report(bActive && CycleRules::ToggleSafeguard(State, Survivor, GetNumbers()));
}

bool UCycleSubsystem::SetPost(int32 Survivor, FName Post)
{
	return Report(bActive && CycleRules::SetPost(State, Survivor, Post));
}

bool UCycleSubsystem::StartDay()
{
	if (!bActive || !CycleRules::StartDay(State, GetNumbers()))
	{
		return false;
	}

	Save();

	return Report(true);
}

bool UCycleSubsystem::StartNight()
{
	if (!bActive || !CycleRules::StartNight(State))
	{
		return false;
	}

	Save();

	return Report(true);
}

bool UCycleSubsystem::FinishExcursion(const FCycleExcursionResult& Result)
{
	if (!bActive || !CycleRules::ApplyExcursion(State, Result, GetNumbers()))
	{
		return false;
	}

	Save();

	return Report(true);
}

bool UCycleSubsystem::FinishNight(const FCycleNightResult& Result)
{
	if (!bActive || !CycleRules::ApplyNight(State, Result, GetNumbers()))
	{
		return false;
	}

	Save();

	return Report(true);
}
