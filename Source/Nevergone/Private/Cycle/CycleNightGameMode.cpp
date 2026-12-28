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
	UCycleSubsystem* FindTonight(const UObject* Context)
	{
		UCycleSubsystem* Cycle = UCycleSubsystem::Get(Context);

		return Cycle && Cycle->IsActive() && Cycle->GetState().Phase == ECyclePhase::Night ? Cycle : nullptr;
	}
}

FNightSetup ACycleNightGameMode::MakeSetup() const
{
	const UCycleSubsystem* Cycle = FindTonight(this);

	return Cycle ? CycleNightLink::MakeSetup(Cycle->GetState(), *UCycleConfig::Get(), *GetConfig()) : Super::MakeSetup();
}

void ACycleNightGameMode::DressLevel()
{
	if (const UCycleSubsystem* Cycle = FindTonight(this))
	{
		ACycleProps::Spawn(*GetWorld(), *UCycleConfig::Get())->Show(Cycle->GetState(), Cycle->GetNumbers());
	}
}

void ACycleNightGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (IsOver() && !bHandedBack)
	{
		HandBack();
	}
}

void ACycleNightGameMode::HandBack()
{
	UCycleSubsystem* Cycle = FindTonight(this);

	if (!Cycle)
	{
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

		RestartNight();
	}
}

void ACycleNightGameMode::RestartNight()
{
	if (bHandedBack)
	{
		UCycleSubsystem::Get(this)->Travel();
	}
	else
	{
		Super::RestartNight();
	}
}

FText ACycleNightGameMode::GetConfirmText() const
{
	return bHandedBack ? NSLOCTEXT("Cycle", "ToTheDawn", "to go on to the dawn") : Super::GetConfirmText();
}
