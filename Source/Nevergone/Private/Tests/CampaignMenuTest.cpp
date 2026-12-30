// Copyright Xyzto Works

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Tests/LevelTestCommands.h"

#include "Characters/PlayerControllers/MenuController.h"
#include "Cycle/CycleMenu.h"
#include "Cycle/CycleNightGameMode.h"
#include "Cycle/CyclePlayerController.h"
#include "Cycle/CycleProps.h"
#include "Cycle/CycleShelterGameMode.h"
#include "Cycle/CycleSubsystem.h"
#include "Interface/MenuHostComponent.h"
#include "Localization/NevergoneGameUserSettings.h"

#include "Framework/Application/SlateApplication.h"
#include "Widgets/SViewport.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace NevergoneCampaignMenu
{
	static const TCHAR* const JourneySlots = TEXT("Automation_Cycle_Journey");

	// What somebody has in their hands.
	struct FHands
	{
		FKey Up, Down, Right, Use, Back, Interact, Pause, First, Second;
	};

	// From the main menu: a new campaign, its first day, quit in the middle of the
	// night, and back to it. Everything by keys, from the viewport on, so that a
	// screen that does not have the focus is a screen that does not answer.
	class FJourneyCommand : public IAutomationLatentCommand
	{
	public:

		explicit FJourneyCommand(const FHands& InHands) : Hands(InHands) {}

		virtual bool Update() override
		{
			Test = FAutomationTestFramework::Get().GetCurrentTest();
			World = AutomationCommon::GetAnyGameWorld();

			UCycleSubsystem* Cycle = UCycleSubsystem::Get(World);
			APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
			UMenuHostComponent* Host = Player ? Player->FindComponentByClass<UMenuHostComponent>() : nullptr;

			const double Now = FPlatformTime::Seconds();

			if (Now - Start > 60.0)
			{
				Test->AddError(FString::Printf(TEXT("Stuck at step %d"), Step));
				Cycle->DeleteAll();
				return true;
			}

			// A key at a time, with time for the game to answer.
			if (Now < NextAt || !Host || World->GetRealTimeSeconds() < 2.0)
			{
				return false;
			}

			NextAt = Now + 0.12;

			// Down, and up some frames later, as a finger does.
			if (!Keys.IsEmpty())
			{
				bDown = !bDown;
				Send(Keys[0], bDown);

				if (!bDown)
				{
					Keys.RemoveAt(0);
				}

				return false;
			}

			UCycleMenu* Menu = Host->GetMenu();

			const ECycleScreen Screen = Menu->GetScreen();
			const ECyclePhase Phase = Cycle->GetState().Phase;

			const bool bMenu = Player->IsA<AMenuController>();
			const bool bShelter = World->GetAuthGameMode<ACycleShelterGameMode>() != nullptr;
			const bool bNight = World->GetAuthGameMode<ACycleNightGameMode>() != nullptr;

			UNevergoneGameUserSettings* Settings = UNevergoneGameUserSettings::GetNevergoneGameUserSettings();

			switch (Step)
			{
			case 0:
				if (!bMenu || Screen != ECycleScreen::Title)
				{
					return false;
				}

				Test->TestFalse(TEXT("Nothing to continue yet"), Menu->GetRows()[0].bEnabled);
				Test->TestEqual(TEXT("On the new campaign"), Menu->GetCursor(), 1);
				bToggle = Settings->IsCrouchToggle();

				MouseBefore = Settings->GetLookSensitivity(ELookSensitivity::Mouse);
				Settings->SetLookSensitivity(ELookSensitivity::Mouse, 1.0f);

				// The settings, by the way: the mouse is the fifth row, and how to
				// crouch the eighth.
				return Next({ Hands.Down, Hands.Use, Hands.Down, Hands.Down, Hands.Down, Hands.Down, Hands.Right,
					Hands.Down, Hands.Down, Hands.Down, Hands.Right });

			case 1:
				Test->TestTrue(TEXT("The settings"), Screen == ECycleScreen::Settings);
				Test->TestTrue(TEXT("Crouching changed"), Settings->IsCrouchToggle() != bToggle);
				Test->TestEqual(TEXT("A faster mouse"), Settings->GetLookSensitivity(ELookSensitivity::Mouse), 1.1f, 0.01f);
				Settings->SetLookSensitivity(ELookSensitivity::Mouse, MouseBefore);
				return Next({ Hands.Right, Hands.Back });

			case 2:
				Test->TestTrue(TEXT("Back to the menu"), Screen == ECycleScreen::Title);
				Test->TestTrue(TEXT("Crouching as it was"), Settings->IsCrouchToggle() == bToggle);
				Settings->SetCrouchToggle(bToggle);
				Test->TestEqual(TEXT("On the row it was left from"), Menu->GetCursor(), 2);
				return Next({ Hands.Up, Hands.Use });

			case 3:
				if (!bShelter)
				{
					return false;
				}

				Test->TestTrue(TEXT("A morning"), Phase == ECyclePhase::Morning && Cycle->GetState().Day == 1);
				Test->TestFalse(TEXT("On foot"), Host->IsOpen());
				return Next({ Hands.Interact, Hands.Use });

			case 4:
				Test->TestTrue(TEXT("The map"), Screen == ECycleScreen::Map);

				// To another place than the one it opens on, alone; and the next person
				// of the board with the player.
				return Next({ Hands.Right, Hands.Use, Hands.Second, Hands.Back, Hands.Down, Hands.Use, Hands.Use, Hands.Second });

			case 5:
				Test->TestTrue(TEXT("Two go out"), Cycle->GetState().Group[0].Task == ECycleTask::Leave && Cycle->GetState().Group[1].Task == ECycleTask::Leave);
				Test->TestTrue(TEXT("The player as the second"), Cycle->GetState().FindLeaver() == &Cycle->GetState().Group[1]);

				// The second stays after all, and the day begins with the player at home.
				return Next({ Hands.First, Hands.Back, Hands.Up, Hands.Up, Hands.Use });

			case 6:
				if (!bShelter || Phase != ECyclePhase::Preparation || Screen != ECycleScreen::Summary)
				{
					return false;
				}

				return Next({ Hands.Use });

			case 7:
				Test->TestFalse(TEXT("Read"), Host->IsOpen());
				Player->GetPawn()->SetActorLocation(World->GetAuthGameMode<ACycleShelterGameMode>()->GetProps()->GetBoardFront() + FVector(0.0, 0.0, 98.0), false, nullptr, ETeleportType::ResetPhysics);
				return Next({ Hands.Interact });

			case 8:
				Test->TestTrue(TEXT("The last look"), Screen == ECycleScreen::StartNight);
				return Next({ Hands.Up, Hands.Use });

			case 9:
				if (!bNight)
				{
					return false;
				}

				Test->TestTrue(TEXT("The night"), Phase == ECyclePhase::Night);
				return Next({ Hands.Pause });

			case 10:
				Test->TestTrue(TEXT("Paused"), Screen == ECycleScreen::Pause && World->IsPaused());
				return Next({ Hands.Back });

			case 11:
				Test->TestTrue(TEXT("Resumed"), !Host->IsOpen() && !World->IsPaused());
				return Next({ Hands.Pause, Hands.Down, Hands.Down, Hands.Use });

			case 12:
				if (!bMenu || Screen != ECycleScreen::Title)
				{
					return false;
				}

				Test->TestFalse(TEXT("No campaign is running"), Cycle->IsActive());
				Test->TestTrue(TEXT("On the campaign to continue"), Menu->GetCursor() == 0 && Menu->GetRows()[0].bEnabled);
				return Next({ Hands.Use, Hands.Use });

			case 13:
				if (!bNight)
				{
					return false;
				}

				Test->TestTrue(TEXT("Where it was left"), Phase == ECyclePhase::Night && Cycle->GetState().Day == 1);
				Cycle->DeleteAll();
				return true;

			default:
				return true;
			}
		}

	private:

		bool Next(std::initializer_list<FKey> InKeys)
		{
			++Step;
			Keys = InKeys;
			Start = FPlatformTime::Seconds();
			return false;
		}

		// As the window would, and only if it would: without a renderer Slate drops
		// the keys on the last step, for a viewport of no size.
		void Send(const FKey& Key, bool bPress) const
		{
			UGameViewportClient* Viewport = World->GetGameViewport();

			FSlateApplication& Slate = FSlateApplication::Get();

			if (!Test->TestTrue(TEXT("The game has the focus"), Viewport && Slate.GetUserFocusedWidget(Slate.GetUserIndexForKeyboard()) == Viewport->GetGameViewportWidget()))
			{
				return;
			}

			Viewport->InputKey(FInputKeyEventArgs(Viewport->Viewport, FInputDeviceId::CreateFromInternalId(0), Key, bPress ? IE_Pressed : IE_Released,
				bPress ? 1.0f : 0.0f, false, FPlatformTime::Cycles64()));
		}

		FHands Hands;
		TArray<FKey> Keys;

		FAutomationTestBase* Test = nullptr;
		UWorld* World = nullptr;

		int32 Step = 0;
		bool bToggle = false;
		float MouseBefore = 1.0f;
		bool bDown = false;
		double NextAt = 0.0;
		double Start = FPlatformTime::Seconds();
	};

	bool Journey(FAutomationTestBase& Test, const FHands& Hands)
	{
		UCycleSubsystem* Cycle = UCycleSubsystem::Get(AutomationCommon::GetAnyGameWorld());

		if (!Test.TestNotNull(TEXT("A game running"), Cycle))
		{
			return false;
		}

		// Never the player's campaigns.
		Cycle->SetSlots(JourneySlots);
		Cycle->DeleteAll();

		AutomationOpenMap(TEXT("/Game/Blueprints/Level/MainMenu/Level_MainMenu"), true);

		ADD_LATENT_AUTOMATION_COMMAND(FJourneyCommand(Hands));
		ADD_LATENT_AUTOMATION_COMMAND(NevergoneLevelTest::FLeaveLevelCommand());
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));

		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneJourneyKeyboardTest, "Nevergone.Cycle.Menu.JourneyKeyboard",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneJourneyKeyboardTest::RunTest(const FString&)
{
	return NevergoneCampaignMenu::Journey(*this, { EKeys::Up, EKeys::Down, EKeys::Right, EKeys::Enter, EKeys::Escape, EKeys::E, EKeys::Escape, EKeys::Q, EKeys::F });
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneJourneyGamepadTest, "Nevergone.Cycle.Menu.JourneyGamepad",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneJourneyGamepadTest::RunTest(const FString&)
{
	return NevergoneCampaignMenu::Journey(*this, { EKeys::Gamepad_DPad_Up, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_DPad_Right,
		EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_FaceButton_Right, EKeys::Gamepad_FaceButton_Left, EKeys::Gamepad_Special_Right, EKeys::Gamepad_FaceButton_Left, EKeys::Gamepad_FaceButton_Top });
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneSlotsTest, "Nevergone.Cycle.Menu.Slots",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneSlotsTest::RunTest(const FString&)
{
	const FString Name = TEXT("Automation_Cycle_Slots");

	UCycleSubsystem* Cycle = UCycleSubsystem::Get(AutomationCommon::GetAnyGameWorld());

	if (!TestNotNull(TEXT("A game running"), Cycle))
	{
		return false;
	}

	Cycle->SetSlots(Name);
	Cycle->DeleteAll();

	TestFalse(TEXT("Nothing to continue"), Cycle->HasSavedCampaign());
	TestFalse(TEXT("And nothing continues"), Cycle->GetSlots().ContainsByPredicate([](const FCycleSlot& Each) { return !Each.IsFree(); }));

	for (int32 Slot = 0; Slot < UCycleSubsystem::SlotCount; ++Slot)
	{
		TestTrue(TEXT("Room for one more"), !Cycle->IsFull() && Cycle->StartNew());
	}

	TestTrue(TEXT("Full"), Cycle->IsFull());
	TestFalse(TEXT("No room for a sixth"), Cycle->StartNew());
	TestEqual(TEXT("The last one is the latest"), Cycle->GetLatest(), UCycleSubsystem::SlotCount - 1);

	// The one running cannot be deleted from under itself.
	TestFalse(TEXT("Not the one being played"), Cycle->DeleteCampaign(UCycleSubsystem::SlotCount - 1));

	// Another day in the third.
	TestTrue(TEXT("Continues the third"), Cycle->Continue(2));
	Cycle->StartDay();
	Cycle->StartNight();
	Cycle->FinishNight(FCycleNightResult());

	const TArray<FCycleSurvivor> Group = Cycle->GetState().Group;

	Cycle->Leave();

	TestTrue(TEXT("The list knows its day and its people"), Cycle->GetSlots()[2].Day == 2 && Cycle->GetSlots()[2].Names.Num() == Group.Num()
		&& Cycle->GetSlots()[2].Names[0] == Group[0].Name);
	TestEqual(TEXT("The others are where they were"), Cycle->GetSlots()[1].Day, 1);
	TestEqual(TEXT("And it is the latest"), Cycle->GetLatest(), 2);

	// Without its list, the campaigns are still there.
	UGameplayStatics::DeleteGameInSlot(Name + TEXT("_Index"), 0);
	Cycle->SetSlots(Name);
	TestTrue(TEXT("The list is made again"), Cycle->IsFull() && Cycle->GetSlots()[2].Day == 2 && Cycle->GetSlots()[2].Names.Num() == Group.Num());

	TestTrue(TEXT("Deletes one"), Cycle->DeleteCampaign(1));
	TestTrue(TEXT("Gone from the disk"), !UGameplayStatics::DoesSaveGameExist(Name + TEXT("_2"), 0) && !Cycle->IsFull());
	TestFalse(TEXT("And cannot continue"), Cycle->GetSlots()[1].Day != 0);
	TestTrue(TEXT("Its place is taken by the next"), Cycle->StartNew() && Cycle->GetSlots()[1].Day == 1 && Cycle->IsFull());

	Cycle->DeleteAll();

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
