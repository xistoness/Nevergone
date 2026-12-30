// Copyright Xyzto Works

#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Tests/LevelTestCommands.h"

#include "Characters/PlayerControllers/MenuController.h"
#include "Cycle/CycleConfig.h"
#include "Cycle/CycleMenu.h"
#include "Cycle/CycleNightGameMode.h"
#include "Cycle/CyclePlayerController.h"
#include "Cycle/CycleProps.h"
#include "Cycle/CycleShelterGameMode.h"
#include "Cycle/CycleSubsystem.h"
#include "Interface/MenuHostComponent.h"
#include "Localization/NevergoneGameUserSettings.h"

#include "Framework/Application/SlateApplication.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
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
				Test->TestEqual(TEXT("On the row it was left from"), Menu->GetCursor(), 3);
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
				return Next({ Hands.Use });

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

	constexpr int32 Many = 8;

	for (int32 Slot = 0; Slot < Many; ++Slot)
	{
		Cycle->StartNew();

		TestEqual(TEXT("One more"), Cycle->GetByLatest().Num(), Slot + 1);
		TestEqual(TEXT("The last one is the latest"), Cycle->GetLatest(), Slot);
	}

	// The one running cannot be deleted from under itself.
	TestFalse(TEXT("Not the one being played"), Cycle->DeleteCampaign(Many - 1));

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
	// The date of a file counts whole seconds, and all of these began in one.
	UGameplayStatics::DeleteGameInSlot(Name + TEXT("_Index"), 0);
	IFileManager::Get().SetTimeStamp(*(FPaths::ProjectSavedDir() / TEXT("SaveGames") / Name + TEXT("_3.sav")), FDateTime::UtcNow() + FTimespan::FromSeconds(30.0));
	Cycle->SetSlots(Name);
	TestTrue(TEXT("The list is made again"), Cycle->GetByLatest().Num() == Many && Cycle->GetSlots()[2].Day == 2 && Cycle->GetSlots()[2].Names.Num() == Group.Num());

	TestTrue(TEXT("Each with the number it had"), Cycle->GetSlots()[0].Number == 1 && Cycle->GetSlots()[2].Number == 3 && Cycle->GetSlots()[Many - 1].Number == Many);

	TestTrue(TEXT("With the date of each file"), Cycle->GetSlots()[2].SavedAt > FDateTime::Now() - FTimespan::FromMinutes(5.0)
		&& Cycle->GetSlots()[2].SavedAt < FDateTime::Now() + FTimespan::FromMinutes(1.0) && Cycle->GetLatest() == 2);

	TestTrue(TEXT("Deletes one"), Cycle->DeleteCampaign(1));
	TestTrue(TEXT("Gone from the disk"), !UGameplayStatics::DoesSaveGameExist(Name + TEXT("_2"), 0) && Cycle->GetByLatest().Num() == Many - 1);
	TestFalse(TEXT("And cannot continue"), Cycle->GetSlots()[1].Day != 0);

	Cycle->StartNew();
	TestTrue(TEXT("Its place is taken by the next"), Cycle->GetSlots()[1].Day == 1 && Cycle->GetByLatest().Num() == Many && Cycle->GetLatest() == 1);
	TestEqual(TEXT("But not its number"), Cycle->GetSlots()[1].Number, Many + 1);

	// The last one there was is not given again either.
	Cycle->Leave();
	Cycle->DeleteCampaign(1);
	Cycle->SetSlots(Name);
	Cycle->StartNew();
	TestEqual(TEXT("Nor the last number, read from the disk"), Cycle->GetSlots()[1].Number, Many + 2);

	// Campaigns from before there were numbers, in the order their files began.
	Cycle->DeleteAll();

	for (const int32 Slot : { 3, 1, 2 })
	{
		UCycleSaveGame* Old = NewObject<UCycleSaveGame>();
		Old->State.Group.AddDefaulted();
		UGameplayStatics::SaveGameToSlot(Old, Name + FString::Printf(TEXT("_%d"), Slot + 1), 0);
		FPlatformProcess::Sleep(1.1f);
	}

	TestTrue(TEXT("The oldest is the first"), Cycle->GetSlots()[3].Number == 1 && Cycle->GetSlots()[1].Number == 2 && Cycle->GetSlots()[2].Number == 3);
	Cycle->DeleteAll();
	Cycle->StartNew();

	// A campaign the list does not know of is not written over either.
	Cycle->Leave();
	UGameplayStatics::SaveGameToSlot(NewObject<UCycleSaveGame>(), Name + TEXT("_2"), 0);
	Cycle->StartNew();
	TestEqual(TEXT("Past the one that appeared"), Cycle->GetLatest(), 2);

	Cycle->DeleteAll();
	TestFalse(TEXT("Nothing is left on the disk"), UGameplayStatics::DoesSaveGameExist(Name, 0) || UGameplayStatics::DoesSaveGameExist(Name + TEXT("_2"), 0));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNevergoneManyCampaignsTest, "Nevergone.Cycle.Menu.ManyCampaigns",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FNevergoneManyCampaignsTest::RunTest(const FString&)
{
	UCycleSubsystem* Cycle = UCycleSubsystem::Get(AutomationCommon::GetAnyGameWorld());

	if (!TestNotNull(TEXT("A game running"), Cycle))
	{
		return false;
	}

	Cycle->SetSlots(TEXT("Automation_Cycle_Many"));
	Cycle->DeleteAll();

	int32 Travels = 0;

	UCycleMenu* Menu = NewObject<UCycleMenu>(Cycle);
	Menu->Setup(Cycle, UCycleConfig::Get());
	Menu->OnTravel.BindLambda([&Travels]() { ++Travels; });

	const auto Choose = [Menu](int32 Row) { Menu->Open(ECycleScreen::Title); Menu->Hover(Row); Menu->Use(); };

	constexpr int32 Many = 9;

	for (int32 Index = 0; Index < Many; ++Index)
	{
		Choose(1);

		TestTrue(TEXT("New campaign always begins one"), Travels == Index + 1 && Cycle->IsActive() && Cycle->GetByLatest().Num() == Index + 1);
		Cycle->Leave();
	}

	Choose(2);
	TestTrue(TEXT("The list, on the one played last"), Menu->GetScreen() == ECycleScreen::Campaigns && Menu->GetRows().Num() == Many && Menu->GetCursor() == 0);

	const auto InSight = [Menu]() { return Menu->GetCursor() >= Menu->GetFirst() && Menu->GetCursor() < Menu->GetFirst() + UCycleMenu::CampaignsInSight; };

	for (int32 Step = 0; Step < Many; ++Step)
	{
		Menu->Move(1);
		TestTrue(TEXT("Down the list, and round"), InSight() && Menu->GetCursor() == (Step + 1) % Many);
	}

	Menu->Scroll(-1);
	TestEqual(TEXT("The wheel stops at the top"), Menu->GetCursor(), 0);
	Menu->Move(-1);
	TestTrue(TEXT("Up from the top is the end"), InSight() && Menu->GetCursor() == Many - 1 && Menu->GetFirst() == Many - UCycleMenu::CampaignsInSight);
	Menu->Scroll(1);
	TestEqual(TEXT("And at the end"), Menu->GetCursor(), Many - 1);

	// The fifth from the top is the fifth that began.
	const TArray<int32> Before = Cycle->GetByLatest();
	const int32 Gone = Before[4];
	const int32 Next = Before[5];

	Menu->Hover(4);
	Menu->Press(ECycleButton::First);
	TestTrue(TEXT("Asks first"), Menu->GetRows()[4].bAlarm && Cycle->GetByLatest().Num() == Many);
	Menu->Back();
	TestTrue(TEXT("Kept"), !Menu->GetRows()[4].bAlarm && Cycle->GetByLatest().Num() == Many);

	Menu->Press(ECycleButton::First);
	Menu->Use();
	TestTrue(TEXT("Deleted, and still on the list"), Menu->GetScreen() == ECycleScreen::Campaigns && Menu->GetRows().Num() == Many - 1 && Cycle->GetSlots()[Gone].IsFree());

	Menu->Hover(4);
	Menu->Use();
	TestTrue(TEXT("Into the one that took its row"), Travels == Many + 1 && Cycle->IsActive());

	// What is saved next tells which one it is.
	Cycle->StartDay();
	Cycle->Leave();
	TestEqual(TEXT("The right one"), Cycle->GetLatest(), Next);

	Choose(0);
	Cycle->StartNight();
	Cycle->Leave();
	TestTrue(TEXT("Continue follows the last one played"), Travels == Many + 2 && Cycle->GetLatest() == Next);

	// To the last of them.
	Choose(2);

	while (Cycle->HasSavedCampaign())
	{
		Menu->Press(ECycleButton::First);
		Menu->Use();
	}

	TestTrue(TEXT("With none left, the main menu"), Menu->GetScreen() == ECycleScreen::Title && !Menu->GetRows()[0].bEnabled && !Menu->GetRows()[2].bEnabled);

	Cycle->DeleteAll();

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
