// Copyright Xyzto Works

#pragma once

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"

#include "Characters/CharacterBase.h"
#include "Engine/Engine.h"
#include "GameFramework/WorldSettings.h"
#include "NavigationSystem.h"
#include "Night/NightAlly.h"
#include "Night/NightBarrier.h"
#include "Night/NightConfig.h"
#include "Night/NightDefences.h"
#include "Night/NightGameMode.h"
#include "Night/NightPlayerController.h"
#include "Night/NightShelter.h"
#include "Night/NightSurvivorComponent.h"
#include "Night/NightZombie.h"

#if WITH_DEV_AUTOMATION_TESTS

// ---------------------------------------------------------------------------
// FNightStage
//
// L_Night as a stage for a test: opens it with no waves of its own, waits for
// the navmesh, then runs the steps in order. A step with a condition waits for
// it and fails the test when its time runs out.
// ---------------------------------------------------------------------------
class FNightStage : public TSharedFromThis<FNightStage>
{
public:

	static TSharedRef<FNightStage> Open(FAutomationTestBase& Test, bool bWaves = false)
	{
		TSharedRef<FNightStage> Stage = MakeShareable(new FNightStage(Test));

		// Anew every time: without it a test would go on in the last one's night.
		AutomationOpenMap(TEXT("/Game/Night/Maps/L_Night"), true);

		Stage->Until(TEXT("the level and its navmesh are ready"), 40.0, [Stage, bWaves]()
		{
			ANightGameMode* Mode = Stage->FindMode();

			if (!Mode || Mode->GetSurvivors().Num() != 3 || !Stage->Player().GetControlled())
			{
				return false;
			}

			Mode->SetWavesEnabled(bWaves);

			// Every Common alike, unless the test wants the ones that insist.
			Mode->SetInsistShare(bWaves ? Mode->GetConfig()->InsistShare : 0.0f);

			const UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(Stage->World());

			return Mode->GetGameTimeSinceCreation() > 1.0f && Navigation && Navigation->GetNumRemainingBuildTasks() == 0;
		});

		return Stage;
	}

	void Do(TFunction<void()> Step)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Self = AsShared(), Step = MoveTemp(Step)]()
		{
			if (!Self->bBroken)
			{
				Step();
			}

			return true;
		}));
	}

	void Wait(double Seconds)
	{
		Until(FString(), Seconds, []() { return false; });
	}

	// Seconds are the game's. With no name, running out of them is fine.
	void Until(const FString& What, double Seconds, TFunction<bool()> Condition)
	{
		TSharedRef<double> Start = MakeShared<double>(-1.0);
		TSharedRef<double> RealStart = MakeShared<double>(-1.0);

		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Self = AsShared(), What, Seconds, Start, RealStart, Condition = MoveTemp(Condition)]()
		{
			if (Self->bBroken)
			{
				return true;
			}

			// The level may still be opening: then only the real clock runs.
			const double Now = Self->FindMode() ? Self->World()->GetTimeSeconds() : 0.0;

			if (*RealStart < 0.0)
			{
				*RealStart = FPlatformTime::Seconds();
				*Start = Now;
			}

			if (Condition())
			{
				return true;
			}

			if (Now - *Start < Seconds && FPlatformTime::Seconds() - *RealStart < Seconds + 60.0)
			{
				return false;
			}

			if (!What.IsEmpty())
			{
				Self->bBroken = true;

				Self->Test.AddError(FString::Printf(TEXT("Waited %.0f s in vain until %s"), Seconds, *What));
			}

			return true;
		}));
	}

	void Speed(float Scale)
	{
		Do([Self = AsShared(), Scale]() { Self->World()->GetWorldSettings()->SetTimeDilation(Scale); });
	}

	UWorld* World() const { return AutomationCommon::GetAnyGameWorld(); }

	ANightGameMode* FindMode() const { return World() ? ANightGameMode::Get(World()) : nullptr; }

	ANightGameMode& Mode() const { return *FindMode(); }

	ANightPlayerController& Player() const { return *CastChecked<ANightPlayerController>(World()->GetFirstPlayerController()); }

	UNightSurvivorComponent& Person(int32 Index) const { return *Mode().GetSurvivors()[Index]; }

	ANightPost& Post(int32 Index) const { return *Mode().GetPosts()[Index]; }

	// Metres out of a post and to its right.
	FVector Before(const ANightPost& Where, float Out, float Right = 0.0f) const
	{
		return Where.GetActorLocation() + Where.GetActorForwardVector() * Out * 100.0f + Where.GetActorRightVector() * Right * 100.0f;
	}

	void LookAt(const FVector& Point) const
	{
		FVector Origin;
		FVector Direction;

		// Twice: turning also moves the lens.
		for (int32 Pass = 0; Pass < 2; ++Pass)
		{
			Player().GetAimRay(Origin, Direction);
			Player().SetControlRotation((Point - Origin).Rotation());
		}
	}

	FAutomationTestBase& Test;

	// What a test keeps between its steps.
	TWeakObjectPtr<ANightZombie> Zombie;

	TWeakObjectPtr<ANightBarrier> Barrier;

	float Number = 0.0f;

	int32 Count = 0;

private:

	explicit FNightStage(FAutomationTestBase& InTest) : Test(InTest) {}

	bool bBroken = false;
};

#endif
