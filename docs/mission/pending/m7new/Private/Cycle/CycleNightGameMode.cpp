// Copyright Xyzto Works

#include "Cycle/CycleNightGameMode.h"

#include "Cycle/CycleBotSubsystem.h"
#include "Cycle/CycleConfig.h"
#include "Cycle/CycleNightLink.h"
#include "Cycle/CycleProps.h"
#include "Cycle/CycleSubsystem.h"

namespace
{
	// The campaign whose night this is, or null.
	UCycleSubsystem* FindCampaign(const UObject* Context)
	{
		UCycleSubsystem* Cycle = UCycleSubsystem::Get(Context);

		return Cycle && Cycle->IsActive() && Cycle->GetState().Phase == ECyclePhase::Night ? Cycle : nullptr;
	}
}

FNightSetup ACycleNightGameMode::MakeSetup() const
{
	const UCycleSubsystem* Cycle = FindCampaign(this);

	return Cycle ? CycleNightLink::MakeSetup(Cycle->GetState(), *UCycleConfig::Get(), *GetConfig()) : Super::MakeSetup();
}

void ACycleNightGameMode::DressLevel()
{
	if (const UCycleSubsystem* Cycle = FindCampaign(this))
	{
		ACycleProps::Spawn(*GetWorld(), *UCycleConfig::Get())->Show(Cycle->GetState(), Cycle->GetNumbers());
	}
}

void ACycleNightGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (IsOver() && UCycleBotSubsystem::Get(this))
	{
		RestartNight();
	}
}

void ACycleNightGameMode::RestartNight()
{
	UCycleSubsystem* Cycle = FindCampaign(this);

	if (bHandedBack)
	{
		return;
	}

	if (!Cycle)
	{
		Super::RestartNight();
		return;
	}

	bHandedBack = true;

	UCycleBotSubsystem* Bot = UCycleBotSubsystem::Get(this);

	if (Bot)
	{
		Bot->NoteNight(*this);
	}

	Cycle->FinishNight(CycleNightLink::ReadResult(*this));

	if (Bot)
	{
		Bot->NoteDawn();
	}

	Cycle->Travel();
}

FText ACycleNightGameMode::GetConfirmText() const
{
	return FindCampaign(this) ? NSLOCTEXT("Cycle", "ToTheDawn", "to go on to the dawn") : Super::GetConfirmText();
}
