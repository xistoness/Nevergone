// Copyright Xyzto Works

#include "GameMode/ExcursionGameMode.h"

#include "Audio/AudioSubsystem.h"
#include "Party/PartyManagerSubsystem.h"
#include "Widgets/ExplorationHUD.h"

#include "Engine/GameInstance.h"

AExcursionGameMode::AExcursionGameMode()
{
	HUDClass = AExplorationHUD::StaticClass();
}

void AExcursionGameMode::BeginPlay()
{
	Super::BeginPlay();

	GetGameInstance()->GetSubsystem<UAudioSubsystem>()->PlayMusic(Music, EMusicState::Exploration);

	// The quick slots still belong to a member of the party.
	UPartyManagerSubsystem* Party = GetGameInstance()->GetSubsystem<UPartyManagerSubsystem>();

	if (Party->GetPartyData().Members.IsEmpty())
	{
		FPartyMemberData Member;
		Member.CharacterClass = DefaultPawnClass.Get();
		Member.CharacterID = FGuid::NewGuid();

		Party->AddPartyMember(Member);
	}
}
