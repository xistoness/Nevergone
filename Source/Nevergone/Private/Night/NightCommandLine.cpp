// Copyright Xyzto Works

#include "Night/NightCommandLine.h"

#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

FNightCommandLine FNightCommandLine::Read()
{
	FNightCommandLine Out;

	const TCHAR* Line = FCommandLine::Get();

	FParse::Value(Line, TEXT("NightScenario="), Out.Scenario);
	FParse::Value(Line, TEXT("NightSeed="), Out.Seed);
	FParse::Value(Line, TEXT("NightNumber="), Out.Night);
	FParse::Value(Line, TEXT("NightHorde="), Out.Horde);

	FString Prep;
	Out.bGoodPrep = FParse::Value(Line, TEXT("NightPrep="), Prep) && Prep == TEXT("Good");

	FString Weapons;

	// Without the comma ending the value.
	if (FParse::Value(Line, TEXT("NightWeapons="), Weapons, false))
	{
		TArray<FString> Each;

		Weapons.ParseIntoArray(Each, TEXT(","));

		Out.Weapons.Append(Each);
	}

	FParse::Value(Line, TEXT("NightReport="), Out.ReportPath);
	FParse::Value(Line, TEXT("NightShots="), Out.ShotFolder);
	FParse::Value(Line, TEXT("NightShotSet="), Out.ShotSet);
	FParse::Value(Line, TEXT("NightShotSeconds="), Out.ShotSeconds);

	return Out;
}
