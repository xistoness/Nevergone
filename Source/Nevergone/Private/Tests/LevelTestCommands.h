// Copyright Xyzto Works

#pragma once

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"

#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace NevergoneLevelTest
{
	// The level any building stands in. Opened by itself it raises the same one
	// every time, with somebody of average attributes at the way in.
	inline const TCHAR* const Excursion = TEXT("/Game/Cycle/BuildingKit/Maps/L_Building");

	// A yard of the kit's things, placed and always the same, for what a building
	// does not have: Scripts/building/build_test_map.py.
	inline const TCHAR* const Yard = TEXT("/Game/Cycle/BuildingKit/Maps/L_KitTest");

	inline bool Open(FAutomationTestBase& Test, const TCHAR* Map)
	{
		if (!AutomationOpenMap(Map, true))
		{
			Test.AddError(FString::Printf(TEXT("Could not open %s"), Map));

			return false;
		}

		return true;
	}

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
