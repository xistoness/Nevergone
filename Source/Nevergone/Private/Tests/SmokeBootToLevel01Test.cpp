// Copyright Xyzto Works

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"

#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Misc/OutputDevice.h"
#include "Misc/OutputDeviceRedirector.h"
#include "Misc/ScopeLock.h"
#include "GameFramework/PlayerController.h"
#include "Cycle/CycleMenu.h"
#include "Cycle/CycleSubsystem.h"
#include "Interface/MenuHostComponent.h"

#include "Tests/SmokeSaveSlot.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace NevergoneSmokeBoot
{
	// The automation framework only fails a test for Errors logged while it runs,
	// and the boot (engine startup, main menu load) happens before any test starts.
	// This device is created when the module loads, so it also sees the boot.
	// The controller's own relay of the run's log lines is not a game error and is
	// skipped. The rest of the LogAutomation* family is not: an Error there counts.
	class FErrorCapture : public FOutputDevice
	{
	public:
		FErrorCapture()
		{
			if (GLog)
			{
				GLog->AddOutputDevice(this);
			}
		}

		virtual ~FErrorCapture() override
		{
			if (GLog)
			{
				GLog->RemoveOutputDevice(this);
			}
		}

		virtual void Serialize(const TCHAR* Message, ELogVerbosity::Type Verbosity, const FName& Category) override
		{
			if (Verbosity > ELogVerbosity::Error || Category == TEXT("LogAutomationController"))
			{
				return;
			}

			FScopeLock Lock(&Mutex);
			Lines.Add(FString::Printf(TEXT("%s: %s"), *Category.ToString(), Message));
		}

		TArray<FString> GetLines() const
		{
			FScopeLock Lock(&Mutex);
			return Lines;
		}

	private:
		mutable FCriticalSection Mutex;
		TArray<FString> Lines;
	};

	FErrorCapture GErrorCapture;

	void ReportError(const FString& Message)
	{
		if (FAutomationTestBase* Test = FAutomationTestFramework::Get().GetCurrentTest())
		{
			Test->AddError(Message);
		}
	}

	static const TCHAR* const Campaigns = TEXT("Automation_Cycle_Smoke");

	// Waits until a screen of the menu is on, in the game mode's own level.
	class FWaitForScreenCommand : public IAutomationLatentCommand
	{
	public:
		explicit FWaitForScreenCommand(ECycleScreen InScreen) : Screen(InScreen) {}

		virtual bool Update() override
		{
			if (UCycleMenu* Menu = FindMenu(); Menu && Menu->GetScreen() == Screen)
			{
				return true;
			}
			if (FPlatformTime::Seconds() - StartTime > TimeoutSeconds)
			{
				ReportError(FString::Printf(TEXT("Screen %d never opened."), int32(Screen)));
				return true;
			}
			return false;
		}

		static UCycleMenu* FindMenu()
		{
			const UWorld* World = AutomationCommon::GetAnyGameWorld();
			const APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
			UMenuHostComponent* Host = Player ? Player->FindComponentByClass<UMenuHostComponent>() : nullptr;
			return Host ? Host->GetMenu() : nullptr;
		}

	private:
		static constexpr double TimeoutSeconds = 30.0;
		ECycleScreen Screen;
		double StartTime = FPlatformTime::Seconds();
	};

	// New campaign, the same call the button makes.
	class FConfirmNewGameCommand : public IAutomationLatentCommand
	{
	public:
		virtual bool Update() override
		{
			UCycleMenu* Menu = FWaitForScreenCommand::FindMenu();
			UCycleSubsystem* Cycle = UCycleSubsystem::Get(AutomationCommon::GetAnyGameWorld());

			if (!Menu || !Cycle || Menu->GetScreen() != ECycleScreen::Title)
			{
				ReportError(TEXT("The main menu is not there."));
				return true;
			}

			Menu->Click(1);
			return true;
		}
	};

	// Somebody goes out, from the shelter's morning.
	class FGoOutCommand : public IAutomationLatentCommand
	{
	public:
		virtual bool Update() override
		{
			UCycleSubsystem* Cycle = UCycleSubsystem::Get(AutomationCommon::GetAnyGameWorld());

			if (!Cycle || !Cycle->IsActive() || !Cycle->SetTask(Cycle->GetState().Group[0].Id, ECycleTask::Leave) || !Cycle->StartDay())
			{
				ReportError(TEXT("Nobody could go out."));
				return true;
			}

			Cycle->Travel();
			return true;
		}
	};

	class FDeleteCampaignsCommand : public IAutomationLatentCommand
	{
	public:
		virtual bool Update() override
		{
			if (UCycleSubsystem* Cycle = UCycleSubsystem::Get(AutomationCommon::GetAnyGameWorld()))
			{
				Cycle->DeleteAll();
			}
			return true;
		}
	};

	// Waits until the given map is the running game world.
	class FWaitForMapCommand : public IAutomationLatentCommand
	{
	public:
		explicit FWaitForMapCommand(const FString& InMapShortName) : MapShortName(InMapShortName) {}

		virtual bool Update() override
		{
			const UWorld* World = AutomationCommon::GetAnyGameWorld();
			if (World && World->GetName() == MapShortName)
			{
				return true;
			}
			if (FPlatformTime::Seconds() - StartTime > TimeoutSeconds)
			{
				ReportError(FString::Printf(TEXT("Did not reach %s (current world: %s)."),
					*MapShortName, World ? *World->GetName() : TEXT("none")));
				return true;
			}
			return false;
		}

	private:
		static constexpr double TimeoutSeconds = 90.0;
		FString MapShortName;
		double StartTime = FPlatformTime::Seconds();
	};

	// Fails the test with every Error captured since the module loaded.
	class FAssertNoBootErrorsCommand : public IAutomationLatentCommand
	{
	public:
		virtual bool Update() override
		{
			for (const FString& Line : GErrorCapture.GetLines())
			{
				ReportError(FString::Printf(TEXT("Error logged since boot: %s"), *Line));
			}
			return true;
		}
	};
}

// Boot -> main menu -> new campaign -> shelter -> Level_01. The campaign and the
// excursion save to slots of the tests, which are deleted at the end, pass or fail.
// Meant to run with -game: in the editor the maps would load without playing.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneSmokeBootToLevel01Test, "Nevergone.Smoke.BootToLevel01",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneSmokeBootToLevel01Test::RunTest(const FString& Parameters)
{
	static const TCHAR* MainMenuMap = TEXT("/Game/Blueprints/Level/MainMenu/Level_MainMenu");

	using namespace NevergoneSmokeBoot;

	UCycleSubsystem* Cycle = UCycleSubsystem::Get(AutomationCommon::GetAnyGameWorld());

	if (!TestNotNull(TEXT("A game running"), Cycle))
	{
		return false;
	}

	// Before the menu reads them: never the player's.
	Cycle->SetSlots(Campaigns);
	Cycle->DeleteAll();

	if (!AutomationOpenMap(MainMenuMap))
	{
		AddError(FString::Printf(TEXT("Could not open %s"), MainMenuMap));
		return false;
	}

	ADD_LATENT_AUTOMATION_COMMAND(FWaitForScreenCommand(ECycleScreen::Title));
	ADD_LATENT_AUTOMATION_COMMAND(NevergoneSmokeSave::FUseTestSlotCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FConfirmNewGameCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForMapCommand(TEXT("L_Night")));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FGoOutCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForMapCommand(TEXT("Level_01")));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(10.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FAssertNoBootErrorsCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FDeleteCampaignsCommand());
	ADD_LATENT_AUTOMATION_COMMAND(NevergoneSmokeSave::FCleanTestSlotCommand());

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
