// Copyright Xyzto Works

#pragma once

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"

#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace NevergoneLevelTest
{
	// For a test that ends in a level whose game mode logs an Error on the way
	// out: the level ends inside this test, which expects it, and not in the
	// next one to open a map. Follow it with a second of wait.
	class FLeaveLevelCommand : public IAutomationLatentCommand
	{
	public:
		virtual bool Update() override
		{
			UGameplayStatics::OpenLevel(AutomationCommon::GetAnyGameWorld(), TEXT("/Engine/Maps/Entry"), true,
				TEXT("game=/Script/Engine.GameModeBase"));
			return true;
		}
	};
}

#endif // WITH_DEV_AUTOMATION_TESTS
